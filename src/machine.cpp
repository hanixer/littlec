#include "machine.h"
#include "hashmap.h"
#include "ir.h"
#include "memory.h"
#include "strings.h"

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

inline MachineOperand createRegOperand(Reg reg) {
	return {
		.kind = MachineOperand_Reg,
		.reg = reg
	};
}

inline MachineOperand createIntLiteralOperand(i32 literal) {
	return {
		.kind = MachineOperand_IntLiteral,
		.literal = literal
	};
}

MachineOperand convertOperand(Operand operand) {
	MachineOperand result;
	if (operand.kind == Operand_IntLiteral) {
		result.kind = MachineOperand_IntLiteral;
		result.literal = operand.intValue;
	} else if (operand.kind == Operand_Variable || operand.kind == Operand_TemporaryVar) {
		result.kind = MachineOperand_Var;
		result.var = operand.varName;
	} else if (operand.kind == Operand_Reg) {
		result.kind = MachineOperand_Reg;
		result.reg = operand.reg;
	} else {
		fprintf(stderr, "convertOperand(): invalid operand kind %d\n", operand.kind);
		assert(false);
	}
	return result;
}

void addInstruction(MachineFunction* function, Instruction* instr) {
	doubleListPush(&function->instructions, instr);
}

bool isJump(StmtKind kind) {
	switch (kind) {
		case Stmt_Jump:
		case Stmt_JumpEq:
		case Stmt_JumpNotEq:
		case Stmt_JumpLess:
		case Stmt_JumpLessEq:
		case Stmt_JumpGreater:
		case Stmt_JumpGreaterEq:
			return true;
		default:
			return false;
	}
}

bool isJump(Opcode opcode) {
	switch (opcode) {
		case Opcode_Jmp:
		case Opcode_Je:
		case Opcode_Jne:
		case Opcode_Jl:
		case Opcode_Jle:
		case Opcode_Jg:
		case Opcode_Jge:
			return true;
		default:
			return false;
	}
}

Opcode convertJumpOpcode(StmtKind kind) {
	switch (kind) {
		case Stmt_Jump:
			return Opcode_Jmp;
		case Stmt_JumpEq:
			return Opcode_Je;
		case Stmt_JumpNotEq:
			return Opcode_Jne;
		case Stmt_JumpLess:
			return Opcode_Jl;
		case Stmt_JumpLessEq:
			return Opcode_Jle;
		case Stmt_JumpGreater:
			return Opcode_Jg;
		case Stmt_JumpGreaterEq:
			return Opcode_Jge;
		default:
			fprintf(stderr, "Unrecognized jump kind\n");
			assert(false);
			return Opcode_Label;
	}
}

bool isCompareOp(Operator op) {
	switch (op) {
		case Operator_Equal:
		case Operator_NotEqual:
		case Operator_Less:
		case Operator_LessEqual:
		case Operator_Greater:
		case Operator_GreaterEqual:
			return true;
		default:
			return false;
	}
}

Opcode convertCompareOp(Operator op) {
	switch (op) {
		case Operator_Equal:
			return Opcode_Sete;
		case Operator_NotEqual:
			return Opcode_Setne;
		case Operator_Less:
			return Opcode_Setl;
		case Operator_LessEqual:
			return Opcode_Setle;
		case Operator_Greater:
			return Opcode_Setg;
		case Operator_GreaterEqual:
			return Opcode_Setge;
		default:
			fprintf(stderr, "Unrecognized compare operator %d\n", op);
			assert(false);
			return Opcode_Setl;
	}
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
				movInstr->size = stmt->size;
				movInstr->opcode = Opcode_Mov;
				movInstr->operandCount = 2;
				movInstr->operands[0] = convertOperand(stmt->assign.dest);
				movInstr->operands[1] = convertOperand(stmt->assign.operands[0]);
				addInstruction(function, movInstr);
			} else if ((stmt->assign.op == Operator_Plus)
				|| (stmt->assign.op == Operator_Minus)
				|| (stmt->assign.op == Operator_Div)
				|| (stmt->assign.op == Operator_Mult)) {
				Opcode opcode;
				switch (stmt->assign.op) {
					case Operator_Plus:
						opcode = Opcode_Add;
						break;
					case Operator_Minus:
						opcode = Opcode_Sub;
						break;
					case Operator_Mult:
						opcode = Opcode_Imul;
						break;
					case Operator_Div:
						opcode = Opcode_Idiv;
						break;
					default:
						fprintf(stderr, "Unrecognized arithmetic opcode\n");
						assert(false);
				}
				if (equal(stmt->assign.dest, stmt->assign.operands[0])) {
					// Only one is enough.
					MachineOperand dest = convertOperand(stmt->assign.dest);
					MachineOperand other = convertOperand(stmt->assign.operands[1]);
					Instruction* addInstr = arenaPushStruct(arena, Instruction);
					addInstr->size = stmt->size;
					addInstr->opcode = opcode;
					addInstr->operandCount = 2;
					addInstr->operands[0] = dest;
					addInstr->operands[1] = other;
					addInstruction(function, addInstr);
				} else {
					Instruction* movInstr = arenaPushStruct(arena, Instruction);
					movInstr->size = stmt->size;
					movInstr->opcode = Opcode_Mov;
					movInstr->operandCount = 2;
					movInstr->operands[0] = convertOperand(stmt->assign.dest);
					movInstr->operands[1] = convertOperand(stmt->assign.operands[0]);
					addInstruction(function, movInstr);
					Instruction* addInstr = arenaPushStruct(arena, Instruction);
					addInstr->size = stmt->size;
					addInstr->opcode = opcode;
					addInstr->operandCount = 2;
					addInstr->operands[0] = movInstr->operands[0];
					addInstr->operands[1] = convertOperand(stmt->assign.operands[1]);
					addInstruction(function, addInstr);
				}
			} else if (isCompareOp(stmt->assign.op) || (stmt->assign.op == Operator_LogicalNot)) {
				// Here we handle both comparison operaations and logical not.
			    // mov eax, operand1
				// cmp eax, operand2
				// setl al
				// movzx eax, al
				// mov dest, eax
				//Instruction* mov234 = createInstructionSize2op(arena, Opcode_Mov, stmt->size, convertOperand(stmt->assign.dest), convertOperand(stmt->assign.operands[0]));
				// TODO: Can we use a generic register RAX and then correct the size?
				MachineOperand operand1 = convertOperand(stmt->assign.operands[0]);
				MachineOperand operand2;
				Opcode setOpcode;
				if (stmt->assign.op == Operator_LogicalNot) {
					operand2 = createIntLiteralOperand(0);
					setOpcode = Opcode_Sete;
				} else {
					operand2 = convertOperand(stmt->assign.operands[1]);
					setOpcode = convertCompareOp(stmt->assign.op);
				}
				Instruction* mov = arenaPushStruct(arena, Instruction);
				mov->size = stmt->size;
				mov->opcode = Opcode_Mov;
				mov->operandCount = 2;
				mov->operands[0] = createRegOperand(lowerRegSizeIfNeeded(stmt->size, Reg_Rax));
				mov->operands[1] = operand1;
				addInstruction(function, mov);
				Instruction* cmp = arenaPushStruct(arena, Instruction);
				cmp->size = stmt->size;
				cmp->opcode = Opcode_Cmp;
				cmp->operandCount = 2;
				cmp->operands[0] = mov->operands[0];
				cmp->operands[1] = operand2;
				addInstruction(function, cmp);
				Instruction* set = arenaPushStruct(arena, Instruction);
				set->size = stmt->size;
				set->opcode = setOpcode;
				set->operandCount = 1;
				set->operands[0] = createRegOperand(Reg_Al);
				addInstruction(function, set);
				Instruction* movzx = arenaPushStruct(arena, Instruction);
				movzx->size = stmt->size;
				movzx->opcode = Opcode_Movzx;
				movzx->operandCount = 2;
				movzx->operands[0] = mov->operands[0];
				movzx->operands[1] = set->operands[0];
				addInstruction(function, movzx);
				Instruction* lastMov = arenaPushStruct(arena, Instruction);
				lastMov->size = stmt->size;
				lastMov->opcode = Opcode_Mov;
				lastMov->operandCount = 2;
				lastMov->operands[0] = convertOperand(stmt->assign.dest);
				lastMov->operands[1] = movzx->operands[0];
				addInstruction(function, lastMov);
			} else if (stmt->assign.op == Operator_Equal) {
				assert(false); // TODO: implement this.
			} else {
				fprintf(stderr, "Unimplemented assignment operator %d\n", stmt->assign.op);
				assert(false);
			}
		} else if (stmt->kind == Stmt_Compare) {
			Instruction* cmp = arenaPushStruct(arena, Instruction);
			cmp->size = stmt->size;
			cmp->opcode = Opcode_Cmp;
			cmp->operandCount = 2;
			cmp->operands[0] = convertOperand(stmt->cmp.operands[0]);
			cmp->operands[1] = convertOperand(stmt->cmp.operands[1]);
			addInstruction(function, cmp);
		} else if (isJump(stmt->kind)) {
			Instruction* jump = arenaPushStruct(arena, Instruction);
			jump->opcode = convertJumpOpcode(stmt->kind);
			jump->operandCount = 0;
			jump->labelNum = stmt->jump.labelNum;
			addInstruction(function, jump);
		} else if (stmt->kind == Stmt_Return) {
			u32 returnTypeSize = getSizeFromType(funcDef->returnType);
			Instruction* movInstr = arenaPushStruct(arena, Instruction);
			movInstr->size = stmt->size;
			movInstr->opcode = Opcode_Mov;
			movInstr->operandCount = 2;
			movInstr->operands[0].kind = MachineOperand_Reg;
			movInstr->operands[0].reg = lowerRegSizeIfNeeded(returnTypeSize, Reg_Rax);
			movInstr->operands[1] = convertOperand(stmt->ret.operand);
			addInstruction(function, movInstr);
		} else if (stmt->kind == Stmt_Label) {
			Instruction* label = arenaPushStruct(arena, Instruction);
			label->opcode = Opcode_Label;
			label->labelNum = stmt->label.labelNum;
			addInstruction(function, label);
		} else if (stmt->kind == Stmt_MoveZeroExtend) {
			// TODO: currently, this statement is used for logical AND (maybe for OR too). This instruction should not appear in the IR, only in machine code. We would need to move logical AND generation to this file instead. Or create some cross platform operation for "move zero extend".
			Instruction* movzx = arenaPushStruct(arena, Instruction);
			movzx->size = stmt->size;
			movzx->opcode = Opcode_Movzx;
			movzx->operandCount = 2;
			movzx->operands[0] = convertOperand(stmt->assign.dest);
			movzx->operands[1] = convertOperand(stmt->assign.operands[0]);
			addInstruction(function, movzx);
		} else {
			fprintf(stderr, "Unrecognized statement kind = %d\n", stmt->kind);
			assert(false);
			break;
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

void addSlotNNN(Arena* arena, MachineFunction* func, String varName, VarSlotKind kind) {
	VarSlots* slots = &func->varSlots;
	VarSlot* slot = arenaPushStruct(arena, VarSlot);
	slot->kind = kind;
	slot->varName = varName;
	KeyValuePair* pair = hashmapSearch(&func->varTypeMap, varName);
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
		String varNameCopy = stringCopy(temp.arena, varName);
		fprintf(stderr, "Cannot find type of var: %s", varNameCopy.data);
		assert(false);
		endTemporaryMemory(temp);
	}
	hashmapAdd(arena, &slots->varsMap, varName, slot);
}

inline void addSlotNNN(Arena* arena, MachineFunction* func, MachineOperand var, VarSlotKind kind) {
	addSlotNNN(arena, func, var.var, kind);
}

inline void addSlotNNN(Arena* arena, MachineFunction* func, Operand var, VarSlotKind kind) {
	assert(var.kind == Operand_Variable || var.kind == Operand_TemporaryVar);
	addSlotNNN(arena, func, var.varName, kind);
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
		if (instr->opcode == Opcode_Mov) {
			if (instr->operands[0].kind == MachineOperand_Var) {
				addSlotNNN(arena, func, instr->operands[0], VarSlot_Local);
			}
		}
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
					fprintf(stderr, "Cannot find a slot for var %s\n", instr->operands[operandIndex].var.data);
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

inline Instruction* createMove(Arena* arena, MachineOperand operand1, MachineOperand operand2) {
	Instruction* result = arenaPushStruct(arena, Instruction);
	result->operandCount = 2;
	result->opcode = Opcode_Mov;
	result->operands[0] = operand1;
	result->operands[1] = operand2;
	return result;
}

void fixupInstructions(Arena *arena, MachineFunction *function) {
	for (Instruction* instr = function->instructions.first; instr != NULL; instr = instr->next) {
		if (instr->opcode == Opcode_Imul) {
			assert(instr->operandCount == 2);
			MachineOperand operand1 = instr->operands[0];
			MachineOperand operand2 = instr->operands[1];
			Instruction* mov = createMove(arena, createRegOperand(lowerRegSizeIfNeeded(instr->size, Reg_Rax)), operand1);
			doubleListInsertBefore(&function->instructions, instr, mov);
			instr->operandCount = 3;
			instr->operands[0] = mov->operands[0];
			instr->operands[1] = mov->operands[0];
			instr->operands[2] = operand2;
			Instruction* mov2 = createMove(arena, operand1, mov->operands[0]);
			doubleListInsertAfter(&function->instructions, instr, mov2);
		} else if (instr->opcode == Opcode_Idiv) {
			assert(instr->operandCount == 2);
			// idiv opr1, opr2
			// -->
			// mov rax, opr1
			// mov rcx, opr2
			// cdq
			// idiv rcx
			// mov opr1, rax
			MachineOperand operand1 = instr->operands[0];
			MachineOperand operand2 = instr->operands[1];
			MachineOperand rax = createRegOperand(lowerRegSizeIfNeeded(instr->size, Reg_Rax));
			MachineOperand rcx = createRegOperand(lowerRegSizeIfNeeded(instr->size, Reg_Rcx));
			Instruction* mov1 = createMove(arena, rax, operand1);
			doubleListInsertBefore(&function->instructions, instr, mov1);
			Instruction* mov2 = createMove(arena, rcx, operand2);
			doubleListInsertBefore(&function->instructions, instr, mov2);
			Instruction* cdq = arenaPushStruct(arena, Instruction);
			cdq->opcode = Opcode_Cdq;
			doubleListInsertBefore(&function->instructions, instr, cdq);
			instr->operandCount = 1;
			instr->operands[0] = rcx;
			Instruction* mov3 = createMove(arena, operand1, rax);
			doubleListInsertAfter(&function->instructions, instr, mov3);
		} else if (instr->operandCount == 2
			&& instr->operands[0].kind == MachineOperand_Memory
			&& instr->operands[1].kind == MachineOperand_Memory) {
			// mov mem1, mem2
			// -->
			// mov rax, mem2
			// mov mem1, rax
			// -------------
			// add mem1, mem2
			// -->
			// mov rax, mem2
			// add mem1, rax
			MachineOperand dest = instr->operands[0];
			MachineOperand source = instr->operands[1];
			Instruction* mov = createMove(arena, createRegOperand(lowerRegSizeIfNeeded(instr->size, Reg_Rax)), source);
			doubleListInsertBefore(&function->instructions, instr, mov);
			instr->operands[1] = mov->operands[0];
		}
	}
}

void addMachineFunction(MachineProgram* program, MachineFunction* function) {
	push(&program->functions, function);
}

char* getOpcodeString(Opcode opcode) {
	switch (opcode) {
	case Opcode_Mov:
		return "mov";
	case Opcode_Movzx:
		return "movzx";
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
	case Opcode_Jmp:
		return "jmp";
	case Opcode_Je:
		return "je";
	case Opcode_Jne:
		return "jne";
	case Opcode_Jl:
		return "jl";
	case Opcode_Jle:
		return "jle";
	case Opcode_Jg:
		return "jg";
	case Opcode_Jge:
		return "jge";
	case Opcode_Cdq:
		return "cdq";
	case Opcode_Cmp:
		return "cmp";
	case Opcode_Setl:
		return "setl";
	case Opcode_Setg:
		return "setg";
	case Opcode_Setle:
		return "setle";
	case Opcode_Setge:
		return "setge";
	case Opcode_Sete:
		return "sete";
	case Opcode_Setne:
		return "setne";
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
		fprintf(out, ".L%d:\n", instr->labelNum);
	} else if (opcode == Opcode_Call) {
		TemproraryMemory temp = beginScratchArena();
		char* funcName = stringToCString(temp.arena, instr->funcName);
		fprintf(out, "\tcall\t%s\n", funcName);
		endScratchArena(temp);
	} else if (isJump(instr->opcode)) {
		fprintf(out, "\t%s\t.L%d\n", getOpcodeString(instr->opcode), instr->labelNum);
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
