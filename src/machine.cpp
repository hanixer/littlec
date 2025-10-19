#include "machine.h"
#include "hashmap.h"
#include "ir.h"
#include "memory.h"
#include "strings.h"


MachineOperand convertOperand(Operand operand) {
	MachineOperand result;
	if (operand.kind == Operand_IntLiteral) {
		result.kind = MachineOperand_IntLiteral;
		result.literal = operand.intValue;
	} else if (operand.kind == Operand_Variable) {
		result.kind = MachineOperand_Var;
		result.var = operand.varName;
	}
	return result;
}

void addInstruction(MachineFunction* function, Instruction* instr) {
	doubleListPush(&function->instructions, instr);
}

MachineFunction* convertIRFunctionToMachineFunction(Arena* arena, FuncDef* funcDef) {
	MachineFunction* function = arenaPushStruct(arena, MachineFunction);
	function->name = funcDef->signature.name;
	function->varTypeMap = funcDef->varTypeMap; // TODO: Is it safe to just copy it?
	function->declaredVars = funcDef->declearedVars;
	for (Stmt* stmt = funcDef->body.stmts.first; stmt != 0; stmt = stmt->next) {
		if (stmt->kind == Stmt_Assignment) {
			if (stmt->assign.op == Operator_Assignment) {
				Instruction* movInstr = arenaPushStruct(arena, Instruction);
				movInstr->opcode = Opcode_Mov;
				movInstr->operands[0] = convertOperand(stmt->assign.dest);
				movInstr->operands[1] = convertOperand(stmt->assign.operands[0]);
				movInstr->operandCount = 2;
				addInstruction(function, movInstr);
			} else if (stmt->assign.op == Operator_Plus) {
				if (equal(stmt->assign.dest, stmt->assign.operands[0])) {
					// Only one is enough.
					MachineOperand dest = convertOperand(stmt->assign.dest);
					MachineOperand other = convertOperand(stmt->assign.operands[1]);
					Instruction* addInstr = arenaPushStruct(arena, Instruction);
					addInstr->opcode = Opcode_Add;
					addInstr->operands[0] = dest;
					addInstr->operands[1] = other;
					addInstr->operandCount = 2;
					addInstruction(function, addInstr);
				} else {
					Instruction* movInstr = arenaPushStruct(arena, Instruction);
					movInstr->opcode = Opcode_Mov;
					movInstr->operands[0] = convertOperand(stmt->assign.dest);
					movInstr->operands[1] = convertOperand(stmt->assign.operands[0]);
					movInstr->operandCount = 2;
					addInstruction(function, movInstr);
					Instruction* addInstr = arenaPushStruct(arena, Instruction);
					addInstr->opcode = Opcode_Add;
					addInstr->operands[0] = movInstr->operands[0];
					addInstr->operands[1] = convertOperand(stmt->assign.operands[1]);
					addInstr->operandCount= 2;
					addInstruction(function, addInstr);
				}
			}
		} else if (stmt->kind == Stmt_Return) {
			//funcDef->returnType
			u32 returnTypeSize = getSizeFromType(funcDef->returnType);
			Instruction* movInstr = arenaPushStruct(arena, Instruction);
			movInstr->opcode = Opcode_Mov;
			movInstr->operands[0].kind = MachineOperand_Reg;
			movInstr->operands[0].reg = lowerRegSizeIfNeeded(returnTypeSize, Reg_Rax);
			movInstr->operands[1] = convertOperand(stmt->ret.operand);
			movInstr->operandCount = 2;
			addInstruction(function, movInstr);
		}
	}
	return function;
}

//////////////////////////////////////////////////////
// Variables, parameters, stack

struct SizeAlignmentNNN {
	u32 size;
	u32 alignment;
};

SizeAlignmentNNN getSizeAndAlignmentForTypeNNN(Type* type) {
	SizeAlignmentNNN sizeAlign;
	if (type->kind == Type_Char) {
		sizeAlign.size = 1;
		sizeAlign.alignment = 1;
	} else if (type->kind == Type_Int) {
		sizeAlign.size = 4;
		sizeAlign.alignment = 4;
	} else if (type->kind == Type_Int64) {
		sizeAlign.size = 8;
		sizeAlign.alignment = 8;
	} else if (type->kind == Type_Array) {
		SizeAlignmentNNN elementSizeAlign = getSizeAndAlignmentForTypeNNN(type->array.element);
		sizeAlign.size = elementSizeAlign.size * type->array.size;
		sizeAlign.alignment = elementSizeAlign.alignment;
	} else {
		assert(type->kind == Type_Pointer);
		sizeAlign.size = 8;
		sizeAlign.alignment = 8;
	}
	return sizeAlign;
}

void addSlotNNN(Arena* arena, MachineFunction* func, Operand var, VarSlotKind kind) {
	assert(var.kind == Operand_Variable || var.kind == Operand_TemporaryVar);
	VarSlots* slots = &func->varSlots;
	VarSlot* slot = arenaPushStruct(arena, VarSlot);
	slot->kind = kind;
	slot->var = var;
	KeyValuePair* pair = hashmapSearch(&func->varTypeMap, var.varName);
	if (pair != 0) {
		Type* type = (Type*)pair->value;
		assert(type != 0);
		SizeAlignmentNNN sizeAlign = getSizeAndAlignmentForTypeNNN(type);
		u32 size = sizeAlign.size;
		u32 alignment = sizeAlign.alignment;
		if (kind == VarSlot_StackParam) {
			slot->index = slots->stackParamCount;
			slots->stackParamCount++;
		} else {
			slots->lastOffset = align(slots->lastOffset, alignment);
			slots->lastOffset += size;
			slot->offset = slots->lastOffset;
		}
		slot->type = type;
		slot->size = size;
	} else {
		TemproraryMemory temp = beginTemporaryMemory(arena);
		String varName = stringCopy(temp.arena, var.varName);
		fprintf(stderr, "Cannot find type of var: %s", varName.data);
		assert(false);
		endTemporaryMemory(temp);
	}
	hashmapAdd(arena, &slots->varsMap, var.varName, slot);
}

void assignVarsToSlotsNNN(Arena* arena, MachineFunction* func) {
	VarSlots result = {};
	func->varSlots.varsMap = hashmapCreate(arena, 4096);
	u32 index = 0;
	u32 paramsCount = 0;
	// We add only the first four parameters to the stack, others should be already there.
	for (Param* param = func->params.first; param != NULL; param = param->next) {
		Operand operand = {
			.kind = Operand_Variable,
			.varName = param->name,
		};
		VarSlotKind kind = (paramsCount < 4) ? VarSlot_RegParam : VarSlot_StackParam;
		addSlotNNN(arena, func, operand, kind);
		paramsCount++;
	}
	for (DeclaredVar* var = func->declaredVars.first; var != NULL; var = var->next) {
		Operand operand = {
			.kind = Operand_Variable,
			.varName = var->name
		};
		addSlotNNN(arena, func, operand, VarSlot_Local);
	}
	for (Instruction* instr = func->instructions.first; instr != NULL; instr = instr->next) {
		//Operand* dest = tryGetAssignedOperand(stmt);
		//if (dest != 0 && isVarOperand(*dest)) {
			//addSlot(arena, func, &result, *dest, VarSlot_Local);
		//}
	}
}

u32 getRspOffsetForVarNNN(VarSlots varSlots, VarSlot* slot) {
	u32 result;
	if (slot->kind == VarSlot_StackParam) {
		// byteInFrame gives the offset to the return address.
		// 5 = (1 for return address) + (4 for register parameter slots)
		result = varSlots.bytesInFrame + (slot->index + 5) * 8;
	} else {
		result = varSlots.bytesInFrame - slot->offset;
	}
	return result;
}

VarSlot* getVarSlotNNN(VarSlots varSlots, MachineOperand var) {
	assert(var.kind == MachineOperand_Var);
	KeyValuePair* pair = hashmapSearch(&varSlots.varsMap, var.var);
	VarSlot* result = 0;
	if (pair != 0) {
		result = (VarSlot*)pair->value;
	}
	return result;
}

inline MachineOperand createMemoryAddressBD(Reg base, u32 displacement) {
	return {
		.kind = MachineOperand_Memory,
		.mem = {
			.mode = AddressMode_BaseDisp,
			.base = base,
			.displacement = displacement,
		}
	};
}

void exposeStackLocations(Arena* arena, MachineFunction* function) {
	assignVarsToSlotsNNN(arena, function);
	function->varSlots.bytesInFrame += align(function->varSlots.lastOffset, 8);
	{
		// allocate stack space
		Instruction* instr = arenaPushStruct(arena, Instruction);
		instr->opcode = Opcode_Sub;
		instr->operandCount = 2;
		instr->operands[0].kind = MachineOperand_Reg;
		instr->operands[0].reg = Reg_Rsp;
		instr->operands[1].kind = MachineOperand_IntLiteral;
		instr->operands[1].literal = function->varSlots.bytesInFrame;
		doubleListAddFirst(&function->instructions, instr);
	}

	for (Instruction* instr = function->instructions.first; instr != NULL; instr = instr->next) {
		for (u32 operandIndex = 0; operandIndex < instr->operandCount; operandIndex++) {
			if (instr->operands[operandIndex].kind == MachineOperand_Var) {
				VarSlot* slot = getVarSlotNNN(function->varSlots, instr->operands[operandIndex]);
				if (slot != NULL) {
					u32 offset = getRspOffsetForVarNNN(function->varSlots, slot);
					instr->operands[operandIndex] = createMemoryAddressBD(Reg_Rsp, offset);
				} else {
					fprintf(stderr, "Cannot find a slot for var");
					assert(false);
				}
			}
		}
	}

	{
		// deallocate stack space
		Instruction* instr = arenaPushStruct(arena, Instruction);
		instr->opcode = Opcode_Add;
		instr->operandCount = 2;
		instr->operands[0].kind = MachineOperand_Reg;
		instr->operands[0].reg = Reg_Rsp;
		instr->operands[1].kind = MachineOperand_IntLiteral;
		instr->operands[1].literal = function->varSlots.bytesInFrame;
		addInstruction(function, instr);
	}
}

void addMachineFunction(MachineProgram* program, MachineFunction* function) {
	push(&program->functions, function);
}

char* getOpcodeString(Opcode opcode) {
	switch (opcode) {
	case Opcode_Mov:
		return "mov";
	case Opcode_Call:
		return "call";
	case Opcode_Add:
		return "add";
	case Opcode_Sub:
		return "sub";
	case Opcode_Imul:
		return "imul";
	case Opcode_Idiv:
		return "idiv";
	case Opcode_Lea:
		return "lea";
	case Opcode_Push:
		return "push";
	case Opcode_Pop:
		return "pop";
	case Opcode_Jump:
		return "jump";
	case Opcode_JumpEq:
		return "jumpEq";
	case Opcode_JumpNotEq:
		return "jumpNotEq";
	case Opcode_JumpLess:
		return "jumpLess";
	case Opcode_JumpLessEq:
		return "jumpLessEq";
	case Opcode_JumpGreater:
		return "jumpGreater";
	case Opcode_JumpGreaterEq:
		return "jumpGreaterEq";
	case Opcode_Label:
		fprintf(stderr, "Trying to get opcode for label - impossible\n");
		assert(false);
		break;
	}
	fprintf(stderr, "Undefined opcode: %d\n", opcode);
	assert(false);
	return "N/A";
}

void writeOperand(FILE* out, MachineOperand operand) {
	if (operand.kind == MachineOperand_IntLiteral) {
		fprintf(out, "%d", operand.literal);
	} else if (operand.kind == MachineOperand_Var) {
		TemproraryMemory temp = beginScratchArena();
		char* var = stringToCString(temp.arena, operand.var);
		fprintf(out, "%s", var);
		endScratchArena(temp);
	} else if (operand.kind == MachineOperand_Reg) {
		fprintf(out, "%s", getRegString(operand.reg));
	} else if (operand.kind == MachineOperand_Memory) {
		if (operand.mem.mode == AddressMode_BaseDisp) {
			fprintf(out, "dword ptr [%s + %u]", getRegString(operand.mem.base), operand.mem.displacement);
		}
	}
}

void writeMachineInstruction(FILE* out, Instruction* instr) {
	Opcode opcode = instr->opcode;
	if (opcode == Opcode_Label) {
		fprintf(out, "%d:\n", instr->labelNum);
	} else if (opcode == Opcode_Call) {
		TemproraryMemory temp = beginScratchArena();
		char* funcName = stringToCString(temp.arena, instr->funcName);
		fprintf(out, "\tcall\t%s\n", funcName);
		endScratchArena(temp);
	} else {
		char* opcodeStr = getOpcodeString(instr->opcode);
		fprintf(out, "\t%s\t", opcodeStr);
		for (u32 i = 0; i < instr->operandCount; i++) {
			writeOperand(out, instr->operands[i]);
			if (i < instr->operandCount - 1) {
				fprintf(out, ", ");
			}
		}
		fprintf(out, "\n");
	}
}

void writeMachineFunction(FILE* out, MachineFunction* function) {
	TemproraryMemory temp = beginScratchArena();
	char* funcName = stringToCString(temp.arena, function->name);
	fprintf(out, "\t.globl\t%s\n", funcName);
	fprintf(out, "%s:\n", funcName);
	for (Instruction* instr = function->instructions.first; instr != 0; instr = instr->next) {
		writeMachineInstruction(out, instr);
	}
	fprintf(out, "\tret\n\n");
	endScratchArena(temp);
}

