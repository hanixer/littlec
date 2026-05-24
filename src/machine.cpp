#include "machine.h"
#include "hashmap.h"
#include "ir.h"
#include "memory.h"
#include "strings.h"

struct SizeAlignmentNNN {
	u32 size;
	u32 alignment;
};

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

inline MachineOperand createMemoryAddressBase(Reg base) {
	return {
		.kind = MachineOperand_Memory,
		.mem = {
			.mode = AddressMode_Base,
			.base = base,
		}
	};
}

inline MachineOperand createRegOperand(Reg reg) {
	return {
		.kind = MachineOperand_Reg,
		.reg = reg
	};
}

inline MachineOperand createRegOperand(u32 size, Reg reg) {
	return {
		.kind = MachineOperand_Reg,
		.reg = lowerRegSizeIfNeeded(size, reg)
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

inline Instruction* createMove(Arena* arena, MachineOperand operand1, MachineOperand operand2) {
	Instruction* result = arenaPushStruct(arena, Instruction);
	result->operandCount = 2;
	result->opcode = Opcode_Mov;
	result->operands[0] = operand1;
	result->operands[1] = operand2;
	return result;
}

Type* getTypeForVar(MachineFunction* func, String varName) {
	KeyValuePair* pair = hashmapSearch(&func->varTypeMap, varName);
	if (pair != NULL) {
		Type* type = (Type*)pair->value;
		return type;
	}
	return NULL;
}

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

void addInstruction(MachineFunction* func, Instruction* instr) {
	doubleListPush(&func->instructions, instr);
}

//inline Instruction* createMove(Arena* arena, MachineOperand operand1, MachineOperand operand2) {
// Move operand2 to operand1, while also doing cast for the operand1 size.
void addMoveWithCast(Arena* arena, MachineFunction* func, MachineOperand operand1, MachineOperand operand2, u32 desiredDestSize) {
	if (operand1.kind == MachineOperand_Reg) {
		operand1.reg = lowerRegSizeIfNeeded(desiredDestSize, operand1.reg);
	}
	Instruction* mov = arenaPushStruct(arena, Instruction);
	addInstruction(func, mov);
				#if 0
				assert(isVarOperand(stmt->storePtr.value));
				SizeAndOffsetNNN valueSizeOff = {};
				valueSizeOff = getRspOffsetAndSizeForVar(varSlots, stmt->storePtr.value, true);
				u32 valueSize = valueSizeOff.size;
				if (valueSize == 1 && destSize == 4) {
					fprintf(out, "\tmovsx\tecx, byte ptr [rsp + %u]\n", valueSizeOff.offset);
					fprintf(out, "\tmov\tdword ptr [rax], ecx\n");
				} else if (valueSize == 4 && destSize == 1) {
					fprintf(out, "\tmov\tecx, dword ptr [rsp + %u]\n", valueSizeOff.offset);
					fprintf(out, "\tmov\tbyte ptr [rax], cl\n");
				} else {
					assert(valueSize == destSize);
					regStr1 = getRegString(lowerRegSizeIfNeeded(destSize, Reg_Rcx));
					wordStr1 = getWordStringFromSize(destSize);
					fprintf(out, "\tmov\t%s, %s ptr [rsp + %u]\n", regStr1, wordStr1, valueSizeOff.offset);
					fprintf(out, "\tmov\t%s ptr [rax], %s\n", wordStr1, regStr1);
				}
			  #endif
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

void passStackArgumentNNN(Arena* arena, MachineFunction* func, MachineOperand arg, u32 argIndex) {
	MachineOperand stackOperand = createMemoryAddressBD(Reg_Rsp, argIndex * 8);
	if (arg.kind == MachineOperand_Var) {
		Type* type = getTypeForVar(func, arg.var);
		assert(type != NULL);
		if (type->kind == Type_Array) {
			fprintf(stderr, "Array types are not supported yet for call argument passing");
			assert(false);
		} else {
			SizeAlignmentNNN sizeAlignment = getSizeAndAlignmentForTypeNNN(type);
			u32 argSize = sizeAlignment.size;
			MachineOperand raxOperand = createRegOperand(argSize, Reg_Rax);
			// We don't need an intermediate move here.
			Instruction* instr = createMove(arena, stackOperand, arg);
			instr->size = argSize;
			addInstruction(func, instr);
		}
	} else {
		Instruction* instr = createMove(arena, stackOperand, arg);
		addInstruction(func, instr);
	}
}

void convertIRProgramToMachineProgram(Arena* arena, SingleList<FuncDef>* funcDefs, MachineProgram* machineProgram) {
	for (FuncDef* func = funcDefs->first; func != NULL; func = func->next) {
		MachineFunction* machineFunction = convertIRFunctionToMachineFunction(arena, machineProgram, func);
		push(&machineProgram->functions, machineFunction);
	}
}

MachineFunction* convertIRFunctionToMachineFunction(Arena* arena, MachineProgram* machineProgram, FuncDef* funcDef) {
	static int KUKU = 1;
	MachineFunction* function = arenaPushStruct(arena, MachineFunction);
	function->name = funcDef->signature.name;
	function->varTypeMap = funcDef->varTypeMap; // TODO: Is it safe to just copy it?
	function->declaredVars = funcDef->declearedVars;
	function->params = funcDef->signature.params;
	function->paramCount = funcDef->signature.paramCount;
	function->callsAnyFunc = false;
	function->maxPassedArgs = 0;
	function->endLabelNum = machineProgram->labelCount;
	machineProgram->labelCount++;

	//if (stringEqual(funcDef->signature.name, stringLit("main"))) {
		for (int i = 0; i < 5; i++) {
			Instruction* in1 = arenaPushStruct(arena, Instruction);
			in1->opcode = Opcode_Add;
			in1->operandCount = 2;
			in1->operands[0] = createRegOperand(Reg_Eax);
			in1->operands[1] = createIntLiteralOperand(KUKU);
			addInstruction(function, in1);
			Instruction* in2 = arenaPushStruct(arena, Instruction);
			in2->opcode = Opcode_Sub;
			in2->operandCount = 2;
			in2->operands[0] = createRegOperand(Reg_Eax);
			in2->operands[1] = createIntLiteralOperand(KUKU);
			addInstruction(function, in2);
		}
	KUKU++;
	//}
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
			Instruction* mov = arenaPushStruct(arena, Instruction);
			mov->size = stmt->size;
			mov->opcode = Opcode_Mov;
			mov->operandCount = 2;
			mov->operands[0].kind = MachineOperand_Reg;
			mov->operands[0].reg = lowerRegSizeIfNeeded(returnTypeSize, Reg_Rax);
			mov->operands[1] = convertOperand(stmt->ret.operand);
			addInstruction(function, mov);
			Instruction* jmp = arenaPushStruct(arena, Instruction);
			jmp->opcode = Opcode_Jmp;
			jmp->labelNum = function->endLabelNum;
			addInstruction(function, jmp);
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
		} else if (stmt->kind == Stmt_Call) {
			function->callsAnyFunc = true;
			function->maxPassedArgs = max(function->maxPassedArgs, stmt->call.argCount);
			//		5th+ 	4th 	3rd 	2nd 	1st
			//		stack 	R9		R8		RDX 	RCX
			u32 argIndex = 0;
			u32 argSize = 4;
			Reg regs[] = {Reg_Rcx, Reg_Rdx, Reg_R8, Reg_R9};
			for (CallArg* arg = stmt->call.args.first; arg != NULL; arg = arg->next, argIndex++) {
				MachineOperand argOperand = convertOperand(arg->arg);
				if (argIndex < 4) {
					MachineOperand regOperand = createRegOperand(lowerRegSizeIfNeeded(argSize, regs[argIndex]));
					Instruction* instr = createMove(arena, regOperand, argOperand);
					addInstruction(function, instr);
				} else {
					// Move to correct stack location...
					passStackArgumentNNN(arena, function, argOperand, argIndex);
				}
			}
			Instruction* call = arenaPushStruct(arena, Instruction);
			call->size = stmt->size;
			call->opcode = Opcode_Call;
			call->funcName = stmt->call.funcName;
			addInstruction(function, call);
			Instruction* mov = arenaPushStruct(arena, Instruction);
			mov->size = stmt->size; // TODO: use correct size here. Maybe conversion is needed.
			mov->opcode = Opcode_Mov;
			mov->operandCount = 2;
			mov->operands[0] = convertOperand(stmt->call.dest);
			mov->operands[1] = createRegOperand(lowerRegSizeIfNeeded(mov->size, Reg_Rax));
			addInstruction(function, mov);
		} else if (stmt->kind == Stmt_AddressOfVariable) {
			Instruction* lea = arenaPushStruct(arena, Instruction);
			lea->opcode = Opcode_Lea;
			lea->operands[0] = createRegOperand(Reg_Rax);
			lea->operands[1] = convertOperand(stmt->addrVar.var);
			addInstruction(function, lea);
			Instruction* mov = createMove(arena, convertOperand(stmt->addrVar.dest), lea->operands[1]);
			addInstruction(function, mov);
		} else if (stmt->kind == Stmt_StorePointer) {
			fprintf(stderr, "StorePointer is not implemented\n");
			assert(false);
			#if 0
			// mov rax, destination address
			// mov rcx, value
			// mov [rax], rcx
			// This is bad to use rax for this purpose.
			// We can't use anything else.
			// What is the simplest thing we can do? Simplest general thing?
			// New form:
			// mov rcx, destination address
			// mov rdx, value
			// mov [rcx], rdx (or other size if needed)
			Instruction* mov1 = createMove(arena, createRegOperand(Reg_Rax), convertOperand(stmt->storePtr.dest));
			addInstruction(function, mov1);
			assert(isVarOperand(stmt->storePtr.dest));
			Type* destType = getTypeForVar(function, stmt->storePtr.dest.varName);
			assert(destType->kind == Type_Pointer);
			u32 destSize = getSizeFromType(destType->pointer.pointee);
			if (stmt->storePtr.value.kind == Operand_IntLiteral) {
				// TODO: can we do this kind of conversions in a separate pass?
				Instruction* mov2 = createMove(arena, createMemoryAddressBase(Reg_Rax), convertOperand(stmt->storePtr.value));
				mov2->size = destSize;
				addInstruction(function, mov2);
			} else {
				Instruction* mov2 = createMove(arena, createMemoryAddressBase(Reg_Rcx), convertOperand(stmt->storePtr.value));
				mov2->size = destSize;
				addInstruction(function, mov2);
				addMoveWithCast(func, Reg_Rdx, stmt->storePtr.value, destSize);
				assert(isVarOperand(stmt->storePtr.value));
				SizeAndOffsetNNN valueSizeOff = {};
				valueSizeOff = getRspOffsetAndSizeForVar(varSlots, stmt->storePtr.value, true);
				u32 valueSize = valueSizeOff.size;
				if (valueSize == 1 && destSize == 4) {
					fprintf(out, "\tmovsx\tecx, byte ptr [rsp + %u]\n", valueSizeOff.offset);
					fprintf(out, "\tmov\tdword ptr [rax], ecx\n");
				} else if (valueSize == 4 && destSize == 1) {
					fprintf(out, "\tmov\tecx, dword ptr [rsp + %u]\n", valueSizeOff.offset);
					fprintf(out, "\tmov\tbyte ptr [rax], cl\n");
				} else {
					assert(valueSize == destSize);
					regStr1 = getRegString(lowerRegSizeIfNeeded(destSize, Reg_Rcx));
					wordStr1 = getWordStringFromSize(destSize);
					fprintf(out, "\tmov\t%s, %s ptr [rsp + %u]\n", regStr1, wordStr1, valueSizeOff.offset);
					fprintf(out, "\tmov\t%s ptr [rax], %s\n", wordStr1, regStr1);
				}
			}
			#endif
		} else {
			fprintf(stderr, "Unrecognized statement kind = %d\n", stmt->kind);
			assert(false);
			break;
		}
	}

	Instruction* endLabel = arenaPushStruct(arena, Instruction);
	endLabel->opcode = Opcode_Label;
	endLabel->labelNum = function->endLabelNum;
	addInstruction(function, endLabel);
	Instruction* ret = arenaPushStruct(arena, Instruction);
	ret->opcode = Opcode_Ret;
	addInstruction(function, ret);
	return function;
}

//////////////////////////////////////////////////////
// Variables, parameters, stack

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
		if (instr->opcode == Opcode_Call) {
			if (instr->operands[0].kind == MachineOperand_Var) {
				addSlotNNN(arena, func, instr->operands[0], VarSlot_Local);
			}
		}
	}
	
	// Calculate bytesInFrame.
	if (func->callsAnyFunc) {
		func->varSlots.bytesInFrame = 4 * 8;
	} else {
		func->varSlots.bytesInFrame = 0;
	}
	if (func->maxPassedArgs > 4) {
		func->varSlots.bytesInFrame += (func->maxPassedArgs - 4) * 8;
	}
	func->varSlots.bytesInFrame += align(func->varSlots.lastOffset, 8);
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

Instruction* moveParamToSlotNNN(Arena* arena, MachineFunction* func, Param* param, Reg reg) {
	Type* type = getTypeForVar(func, param->name);
	assert(type != NULL);
	SizeAlignmentNNN size = getSizeAndAlignmentForTypeNNN(type);
	MachineOperand regOperand = createRegOperand(lowerRegSizeIfNeeded(size.size, reg));
	MachineOperand var = {
		.kind = MachineOperand_Var,
		.var = param->name
	};
	Instruction* instr = createMove(arena, var, regOperand);
	return instr;
}

void exposeStackLocations(Arena* arena, MachineFunction* function) {
	assignVarsToSlotsNNN(arena, function);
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

		// move register parameters to stack locations.
		//		5th+ 	4th 	3rd 	2nd 	1st
		//		stack 	R9		R8		RDX 	RCX
		// TODO: clean up this. Looks ugly.
		Param* param = function->params.first;
		if (param != NULL) {
			Instruction* instr2;
			instr2 = moveParamToSlotNNN(arena, function, param, Reg_Rcx);
			doubleListInsertAfter(&function->instructions, instr, instr2);
			instr = instr2;
			param = param->next;
			if (param != NULL) {
				instr2 = moveParamToSlotNNN(arena, function, param, Reg_Rdx);
				doubleListInsertAfter(&function->instructions, instr, instr2);
				instr = instr2;
				param = param->next;
				if (param != NULL) {
					instr2 = moveParamToSlotNNN(arena, function, param, Reg_R8);
					doubleListInsertAfter(&function->instructions, instr, instr2);
					instr = instr2;
					param = param->next;
					if (param != NULL) {
						instr2 = moveParamToSlotNNN(arena, function, param, Reg_R9);
						doubleListInsertAfter(&function->instructions, instr, instr2);
					}
				}
			}
		}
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
		
		// find the last instruction (should be ret) and insert before it.
		Instruction* ret = function->instructions.last;
		assert(ret != NULL && ret->opcode == Opcode_Ret);
		doubleListInsertBefore(&function->instructions, ret, instr);
	}
}

void fixupInstructions(Arena *arena, MachineFunction *function) {
	for (Instruction* instr = function->instructions.first; instr != NULL; instr = instr->next) {
		if (instr->opcode == Opcode_Imul) {
			// imul opr1, opr2
			// -->
			// mov eax, opr1
			// imul eax, opr2
			// mov opr1, eax
			assert(instr->operandCount == 2);
			MachineOperand operand1 = instr->operands[0];
			MachineOperand operand2 = instr->operands[1];
			MachineOperand reg = createRegOperand(lowerRegSizeIfNeeded(instr->size, Reg_Rax));
			Instruction* mov1 = createMove(arena, reg, operand1);
			doubleListInsertBefore(&function->instructions, instr, mov1);
			instr->operands[0] = reg;
			Instruction* mov2 = createMove(arena, operand1, reg);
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
	case Opcode_Ret:
		return "ret";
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

void writeMachineProgram(FILE* out, MachineProgram* program) {
	for (MachineFunction* func = program->functions.first; func != NULL; func = func->next) {
		writeMachineFunction(out, func);
	}
}

void writeMachineProgram(String fileName, MachineProgram* program) {
	FILE* out = fopen(fileName.data, "w");
	writeMachineProgram(out, program);
	fclose(out);
}

void writeMachineFunction(FILE* out, MachineFunction* function) {
	TemproraryMemory temp = beginScratchArena();
	char* funcName = stringToCString(temp.arena, function->name);
	fprintf(out, "\t.globl\t%s\n", funcName);
	fprintf(out, "%s:\n", funcName);
	for (Instruction* instr = function->instructions.first; instr != 0; instr = instr->next) {
		writeMachineInstruction(out, instr);
	}
	endScratchArena(temp);
}
