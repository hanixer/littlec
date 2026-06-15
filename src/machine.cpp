#include "machine.h"
#include "hashmap.h"
#include "ir.h"
#include "memory.h"
#include "strings.h"
#include <cstdio>


u64 machineOperandHashcode(MachineOperand operand) {
	u64 result = (u64)operand.kind * 31;
	if (operand.kind == MachineOperand_Var) {
		result += stringHashcode(operand.var);
	} else if (operand.kind == MachineOperand_Reg) {
		result += operand.reg * 31;
	} else {
		assert(false);
	}
	return result;
}

bool memoryAddressEqual(MemoryAddress mem1, MemoryAddress mem2) {
	bool result = (mem1.mode == mem2.mode) && (mem1.base == mem2.base)
		&& (mem1.index == mem2.index) && (mem1.scale == mem2.scale)
		&& (mem1.displacement == mem2.displacement);
	return result;
}

bool machineOperandEqual(MachineOperand operand1, MachineOperand operand2) {
	bool result = false;
	if (operand1.kind == operand2.kind) {
		switch (operand1.kind) {
			case MachineOperand_Reg:
				result = (operand1.reg == operand2.reg);
			break;
			case MachineOperand_IntLiteral:
				result = (operand1.literal == operand2.literal);
			break;
			case MachineOperand_Var:
				result = stringEqual(operand1.var, operand2.var);
			break;
			case MachineOperand_Memory:
				result = memoryAddressEqual(operand1.mem, operand2.mem);
			break;
		}
	}
	return result;
}

struct MachineOperandNode {
	MachineOperand operand;
	MachineOperandNode* next;
};

typedef SingleList<MachineOperandNode> MachineOperandList;

MachineOperandList getWrittenOperands(Arena* arena, Instruction* instr);

struct LivenessPiece {
	u64 bits;
};

struct Liveness {
	LivenessPiece* pieces;
	LivenessPiece* liveBefore;
	LivenessPiece* liveAfter;
	String* vars;
	u32 varCount;
	Hashmap varToNum;
};

struct LivenessIterator {
    u64 bit;
    u64 bits;
    MachineFunction* func;
	String* vars;
};

Liveness computeLiveness(Arena* arena, MachineFunction* func);
LivenessIterator livenessIteratorCreate(MachineFunction* func, Liveness* liveness, LivenessPiece piece);
bool livenessOperandAvailable(LivenessIterator* iter);
MachineOperand livenessNextOperand(LivenessIterator* iter);

struct InterferenceGraphNode;

struct InterferenceGraphLink {
	InterferenceGraphNode* node;
	InterferenceGraphLink* next;
};

struct InterferenceGraphNode {
	MachineOperand operand;
	SingleList<InterferenceGraphLink> links;
	InterferenceGraphNode* next;
};

struct InterferenceGraphBucket {
};

struct InterferenceGraph {
	SingleList<InterferenceGraphNode>* buckets;
	u64 cap;
};

void interferenceAddEdge(Arena* arena, InterferenceGraph* graph, MachineOperand operand1, MachineOperand operand2);
bool interferenceIsConnected(InterferenceGraph* graph, MachineOperand operand1, MachineOperand operand2);
InterferenceGraph* buildInterferenceGraph(Arena* arena, MachineFunction* func, Liveness* liveness);

template <typename V>
struct MachineOperandMapNode {
	MachineOperand operand;
	V value;
	MachineOperandMapNode<V>* next;
};

template <typename V>
using MachineOperandMapBucket = SingleList<MachineOperandMapNode<V>>;

template <typename V>
struct MachineOperandMap {
	MachineOperandMapBucket<V>* buckets;
	u64 cap;
};

template <typename V>
MachineOperandMap<V> operandMapCreate(Arena* arena, u64 cap) {
	MachineOperandMap<V> result;
	result.cap = cap;
	result.buckets = arenaPushArray(arena, MachineOperandMapBucket<V>, cap);
	return result;
}

template <typename V>
MachineOperandMapNode<V>* operandMapAdd(Arena* arena, MachineOperandMap<V>* map, MachineOperand operand, V value) {
	u64 hash = machineOperandHashcode(operand);
	u64 index = hash % map->cap;
	for (MachineOperandMapNode<V>* node = map->buckets[index].first; node != NULL; node = node->next) {
		assert(machineOperandEqual(node->operand, operand));
	}
	MachineOperandMapNode<V>* node = arenaPushStruct(arena, MachineOperandMapNode<V>);
	node->operand = operand;
	node->value = value;
	push(&map->buckets[index], node);
	return node;
}

template <typename V>
MachineOperandMapNode<V>* operandMapSearch(MachineOperandMap<V>* map, MachineOperand operand) {
	u64 hash = machineOperandHashcode(operand);
	u64 index = hash % map->cap;
	MachineOperandMapNode<V>* result = NULL;
	for (MachineOperandMapNode<V>* node = map->buckets[index].first; node != NULL; node = node->next) {
		if (machineOperandEqual(node->operand, operand)) {
			result = node;
			break;
		}
	}
	return result;
}

typedef i32 Color;

struct RegOrSlot {
	bool isReg;
	union {
		Reg reg;
		u32 slot;
	};
};

struct GraphColoringEntry {
	Color color;
	bool assigned;
	RegOrSlot regOrSlot;
	MachineOperand replacement;
};

struct GraphColoring {
	MachineOperandMap<GraphColoringEntry> map;
	Reg colorToReg[Reg_MAX];
	RegOrSlot* colorToRegOrLoc;
	Color maxColorInclusive;
	u32 maxSlotInclusive;
};

GraphColoring* regallocColorGraph(Arena* arena, InterferenceGraph* graph);

GraphColoring* regallocAllocate(Arena* arena, MachineFunction* func);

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
		Type* type = (Type*)pair->ptrValue;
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
	printf("Converting func %s\n", funcDef->signature.name.data);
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

	#if 0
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
	#endif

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
		Type* type = (Type*)pair->ptrValue;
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
		result = (VarSlot*)pair->ptrValue;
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

void allocateRegistersAndSlots(Arena* arena, MachineFunction* func) {
	GraphColoring* regGraph = regallocAllocate(arena, func);
	u32 lastOffset = 0;
	u32 bytesForSlots = (regGraph->maxSlotInclusive + 1) * 4; // Every slot is 4 bytes for now.
	u32 bytesInFrame = bytesForSlots; // Set this to be the same for now. Need to modify for calls in future.
	for (u64 index = 0; index < regGraph->map.cap; index++) {
		for (MachineOperandMapNode<GraphColoringEntry>* node = regGraph->map.buckets[index].first;
			 node != NULL;
			 node = node->next) {
			if (node->value.color < 0) {
				continue;
			}
			if (node->operand.kind != MachineOperand_Var) {
				continue;
			}
			Type* type = getTypeForVar(func, node->operand.var);
			assert(type != NULL);
			u32 size = getSizeFromType(type);
			if (node->value.regOrSlot.isReg) {
				node->value.replacement = createRegOperand(lowerRegSizeIfNeeded(size, node->value.regOrSlot.reg));
			} else {
				// Example: 3 slots, rsp - 12 in the beggining. to address slot 1: (1 + 1) * 4 = 8. 12 - 8 = 4. finally: rsp + 4.
				u32 offset = bytesForSlots - (node->value.regOrSlot.slot + 1) * 4;
				node->value.replacement = createMemoryAddressBD(Reg_Rsp, offset);
			}
		}
	}

	{
		// allocate stack space
		Instruction* instr = arenaPushStruct(arena, Instruction);
		instr->opcode = Opcode_Sub;
		instr->operandCount = 2;
		instr->operands[0].kind = MachineOperand_Reg;
		instr->operands[0].reg = Reg_Rsp;
		instr->operands[1].kind = MachineOperand_IntLiteral;
		instr->operands[1].literal = bytesInFrame;
		doubleListAddFirst(&func->instructions, instr);
	}

	for (Instruction* instr = func->instructions.first; instr != NULL; instr = instr->next) {
		for (u32 operandIndex = 0; operandIndex < instr->operandCount; operandIndex++) {
			if (instr->operands[operandIndex].kind == MachineOperand_Var) {
				MachineOperandMapNode<GraphColoringEntry>* node = operandMapSearch(&regGraph->map, instr->operands[operandIndex]);
				assert(node != NULL);
				instr->operands[operandIndex] = node->value.replacement;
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
		instr->operands[1].literal = bytesInFrame;

		// find the last instruction (should be ret) and insert before it.
		Instruction* ret = func->instructions.last;
		assert(ret != NULL && ret->opcode == Opcode_Ret);
		doubleListInsertBefore(&func->instructions, ret, instr);
	}
}

void exposeStackLocations(Arena* arena, MachineFunction* function) {
	// compute liveness
	// compute interference graph
	// color graph
	GraphColoring* regGraph = regallocAllocate(arena, function);
	// previously cases for vars: reg param, stack param, local var.
	// now: reg param, stack param, local stack var, local reg var.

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
		} else if (instr->opcode == Opcode_Mov
			 && machineOperandEqual(instr->operands[0], instr->operands[1])) {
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

MachineOperandList getWrittenOperands(Arena* arena, Instruction* instr) {
	MachineOperandList result = {};
	switch (instr->opcode) {
		case Opcode_Add:
		case Opcode_Sub: {
			MachineOperandNode* node = arenaPushStruct(arena, MachineOperandNode);
			node->operand = instr->operands[0];
			push(&result, node);
			break;
		}
		default:
			break;
	}
	return result;
}

/////////////////////////////////////////
// Liveness
u64 livenessVarToBit(Liveness* liveness, String name) {
	KeyValuePair* pair = hashmapSearch(&liveness->varToNum, name);
	assert(pair != NULL);
	u64 result = 1 << pair->u64Value;
	return result;
}

void livenessNot(LivenessPiece* piece, u64 bits) {
	piece->bits = piece->bits & (~bits);
}

void livenessNot(Liveness* liveness, LivenessPiece* piece, MachineOperand operand) {
	if (operand.kind == MachineOperand_Var) {
		u64 bit = livenessVarToBit(liveness, operand.var);
		livenessNot(piece, bit);
	}
}

void livenessOr(LivenessPiece* piece, u64 bits) {
	piece->bits = piece->bits | bits;
}

void livenessAddIfVar(Liveness* liveness, LivenessPiece* piece, MachineOperand operand) {
	if (operand.kind == MachineOperand_Var) {
		u64 bit = livenessVarToBit(liveness, operand.var);
		livenessOr(piece, bit);
	}
}

void livenessAddAllReadVars(Liveness* liveness, LivenessPiece* piece, Instruction* instr) {
	switch (instr->opcode) {
		case Opcode_Mov:
			livenessAddIfVar(liveness, piece, instr->operands[1]);
			break;
		case Opcode_Add:
		case Opcode_Sub:
			livenessAddIfVar(liveness, piece, instr->operands[1]);
			break;
		default:
			break;
	}
}

Liveness computeLiveness(Arena* arena, MachineFunction* func) {
	Liveness result = {};
	result.varToNum = hashmapCreate(arena, 1024);
	result.varCount = 0;
	u32 instructionCount = 0;

	// Initialize mapping from variables to its sequence number.
	for (Param* param = func->params.first; param != NULL; param = param->next) {
		KeyValuePair* pair = hashmapSearch(&result.varToNum, param->name);
		if (pair == NULL) {
			hashmapAdd(arena, &result.varToNum, param->name, result.varCount);
			result.varCount++;
		}
	}
	for (Instruction* instr = func->instructions.first; instr != NULL; instr = instr->next) {
		instr->index = instructionCount;
		instructionCount++;
		for (u32 operandIdx = 0; operandIdx < instr->operandCount; operandIdx++) {
			if (instr->operands[operandIdx].kind == MachineOperand_Var) {
				KeyValuePair* pair = hashmapSearch(&result.varToNum, instr->operands[operandIdx].var);
				if (pair == NULL) {
					hashmapAdd(arena, &result.varToNum, instr->operands[operandIdx].var, result.varCount);
					result.varCount++;
				}
			}
		}
	}

	result.vars = arenaPushArray(arena, String, result.varCount);
	for (u32 bucketIdx = 0; bucketIdx < result.varToNum.cap; bucketIdx++) {
		for (HashmapNode* node = result.varToNum.buckets[bucketIdx].first; node != NULL; node = node->next) {
			result.vars[node->pair.u64Value] = node->pair.key;
		}
	}

	#if 1
	printf("Func %s\n", func->name.data);
	for (u32 bucketIdx = 0; bucketIdx < result.varToNum.cap; bucketIdx++) {
		for (HashmapNode* node = result.varToNum.buckets[bucketIdx].first; node != NULL; node = node->next) {
			printf("  [%s] = %llu\n", node->pair.key.data, node->pair.u64Value);
		}
	}
	#endif

	result.pieces = arenaPushArray(arena, LivenessPiece, instructionCount);
	result.liveBefore = arenaPushArray(arena, LivenessPiece, instructionCount);
	result.liveAfter = arenaPushArray(arena, LivenessPiece, instructionCount);

	// The algorithm starts from the last instruction.
	// Let's try to compute the liveBefore set.
	for (Instruction* instr = func->instructions.last; instr != NULL; instr = instr->prev) {
		LivenessPiece piece = {};
		if (instr != func->instructions.last) {
			piece = result.liveBefore[instr->index + 1];
		}
		MachineOperand written[3];
		u32 numWritten = 0;
		MachineOperand readden[3];
		u32 numReadden = 0;
		// TODO: add all affected opcodes.
		if (instr->opcode == Opcode_Mov) {
			written[0] = instr->operands[0];
			numWritten = 1;
			readden[0] = instr->operands[1];
			numReadden = 1;

			#if 0
			if (instr->operands[0].kind == MachineOperand_Var) {
				u64 bit = livenessVarToBit(&result, instr->operands[0].var);
				livenessNot(&piece, bit);
			}
			#endif
		} else if (instr->opcode == Opcode_Add || instr->opcode == Opcode_Sub) {
			written[0] = instr->operands[0];
			numWritten = 1;
			readden[0] = instr->operands[0];
			readden[1] = instr->operands[1];
			numReadden = 2;
		}
		for (u32 i = 0; i < numWritten; i++) {
			livenessNot(&result, &piece, written[i]);
		}
		for (u32 i = 0; i < numReadden; i++) {
			livenessAddIfVar(&result, &piece, readden[i]);
		}
		result.liveBefore[instr->index] = piece;
	}

	// Fill live-after from live-before.
	for (Instruction* instr = func->instructions.first; instr != NULL && instr != func->instructions.last; instr = instr->next) {
		result.liveAfter[instr->index] = result.liveBefore[instr->index + 1];
	}

	#if 1
	printf("== Live-After set ==\n");
	for (Instruction* instr = func->instructions.first; instr != NULL; instr = instr->next) {
		if (instr->opcode == Opcode_Label) {
			printf("(label)\n");
		} else {
			printf("%d]", instr->index);
			writeMachineInstruction(stdout, instr);
			printf("{");
			LivenessPiece piece = result.liveAfter[instr->index];
			for (u64 bit = 0; bit < 64; bit++) {
				if (piece.bits & (1ULL << bit)) {
					printf("%s ", result.vars[bit].data);
				}
			}
			printf("}\n");
		}
	}
	#endif

        InterferenceGraph* ifgraph = buildInterferenceGraph(arena, func, &result);
		regallocColorGraph(arena, ifgraph);

	return result;
}

LivenessIterator livenessIteratorCreate(MachineFunction* func, Liveness* liveness, LivenessPiece piece) {
	LivenessIterator result = {
		.bit = 0,
		.bits = piece.bits,
		.func = func,
		.vars = liveness->vars,
	};
	return result;
}

bool livenessOperandAvailable(LivenessIterator* iter) {
	bool result = false;
	if (iter->bit >= 64) {
		result = false;
	} else {
		if (iter->bits & (1ULL << iter->bit)) {
			result = true;
		} else {
			while (iter->bit < 64) {
				if (iter->bits & (1ULL << iter->bit)) {
					result = true;
					break;
				}
				iter->bit++;
			}
		}
	}
	return result;
}

MachineOperand livenessNextOperand(LivenessIterator* iter) {
	MachineOperand result;
	if (iter->bit >= 64) {
		assert(false);
	}
	if (iter->bits & (1ULL << iter->bit)) {
		result.kind = MachineOperand_Var; // TODO: cover registers, too.
		result.var = iter->vars[iter->bit];
		iter->bit++;
	} else {
		assert(false);
	}
	return result;
}

////////////////////////////////////////////////////////////////////////////////////////////////////
// Interference graph

/** Search a node for a given operand, or create a new if arena is not null and the node does not exist. */
InterferenceGraphNode* interferenceSearchOrCreate(Arena* arena, InterferenceGraph* graph, MachineOperand operand) {
	InterferenceGraphNode* result = NULL;
	u64 hash = machineOperandHashcode(operand);
	u64 slotIndex = hash % graph->cap;
	SingleList<InterferenceGraphNode>* bucket = graph->buckets + slotIndex;
	for (InterferenceGraphNode* node = bucket->first; node != NULL; node = node->next) {
		if (machineOperandEqual(node->operand, operand)) {
			result = node;
			break;
		}
	}
	if (arena != NULL && result == NULL) {
		result = arenaPushStruct(arena, InterferenceGraphNode);
		result->operand = operand;
		push(bucket, result);
	}
	return result;
}

bool interferenceLinkExists(InterferenceGraphNode* node1, InterferenceGraphNode* node2) {
	bool result = false;
	for (InterferenceGraphLink* link = node1->links.first; link != NULL; link = link->next) {
		if (machineOperandEqual(link->node->operand, node2->operand)) {
			result = true;
			break;
		}
	}
	return result;
}

void interferenceAddEdge(Arena* arena, InterferenceGraph* graph, MachineOperand operand1, MachineOperand operand2) {
	InterferenceGraphNode* node1 = interferenceSearchOrCreate(arena, graph, operand1);
	assert(node1 != NULL);
	InterferenceGraphNode* node2 = interferenceSearchOrCreate(arena, graph, operand2);
	assert(node2 != NULL);
	if (!interferenceLinkExists(node1, node2)) {
		#if 1
		printf("add link ");
		writeOperand(stdout, node1->operand);
		printf(" ");
		writeOperand(stdout, node2->operand);
		printf("\n");
		#endif
		InterferenceGraphLink* link1 = arenaPushStruct(arena, InterferenceGraphLink);
		link1->node = node2;
		push(&node1->links, link1);
		InterferenceGraphLink* link2 = arenaPushStruct(arena, InterferenceGraphLink);
		link2->node = node1;
		push(&node2->links, link2);
		arena = 0;
	}
}

bool interferenceIsConnected(InterferenceGraph* graph, MachineOperand operand1, MachineOperand operand2) {
    InterferenceGraphNode* node1 = interferenceSearchOrCreate(NULL, graph, operand1);
    assert(node1 != NULL);
    bool result = false;
    for (InterferenceGraphLink* link = node1->links.first; link != NULL; link = link->next) {
        if (machineOperandEqual(link->node->operand, operand2)) {
            result = true;
            break;
        }
    }
    return result;
}

MachineOperandList interferenceGetConnected(Arena* arena, InterferenceGraph* graph, MachineOperand operand) {
	MachineOperandList result = {};
	InterferenceGraphNode* node = interferenceSearchOrCreate(NULL, graph, operand);
	if (node != NULL) {
		for (InterferenceGraphLink* link = node->links.first; link != NULL; link = link->next) {
			MachineOperandNode* mnode = arenaPushStruct(arena, MachineOperandNode);
			mnode->operand = link->node->operand;
			push(&result, mnode);
		}
	}
	return result;
}

InterferenceGraph* buildInterferenceGraph(Arena* arena, MachineFunction* func, Liveness* liveness) {
	InterferenceGraph* graph = arenaPushStruct(arena, InterferenceGraph);
	graph->cap = 1024;
	graph->buckets = arenaPushArray(arena, SingleList<InterferenceGraphNode>, graph->cap);

	#if 0
	MachineOperand operand1 = {
	.kind = MachineOperand_Var,
	.var = stringLit("a")
	};
	MachineOperand operand2 = {
	.kind = MachineOperand_Var,
	.var = stringLit("b")
	};
	interferenceAddEdge(arena, graph, operand1, operand2);
	bool result = interferenceIsConnected(graph, operand1, operand2);
	#endif

	// Next we need to build the interference graph from the liveness information.
	for (Instruction* instr = func->instructions.first; instr != NULL; instr = instr->next) {
		#if 1
		writeMachineInstruction(stdout, instr);
		#endif
	    if (instr->opcode == Opcode_Mov) {
			LivenessIterator iter = livenessIteratorCreate(func, liveness, liveness->liveAfter[instr->index]);
			while (livenessOperandAvailable(&iter)) {
			    MachineOperand operand = livenessNextOperand(&iter);
				if (!machineOperandEqual(operand, instr->operands[0]) && !machineOperandEqual(operand, instr->operands[1])) {
					interferenceAddEdge(arena, graph, operand, instr->operands[0]);
				}
			}
		} else {
			TemproraryMemory scratch = beginScratchArena();
			MachineOperandList written = getWrittenOperands(scratch.arena, instr);
			LivenessIterator iter = livenessIteratorCreate(func, liveness, liveness->liveAfter[instr->index]);
			while (livenessOperandAvailable(&iter)) {
			    MachineOperand operand = livenessNextOperand(&iter);
				for (MachineOperandNode* node = written.first; node != NULL; node = node->next) {
					if (!machineOperandEqual(operand, node->operand)) {
						interferenceAddEdge(arena, graph, operand, node->operand);
					}
				}
			}
			endScratchArena(scratch);
		}
	}

	// How to check that it produces correct graph?
	// It should produce it right. Right?


	return graph;
}

////////////////////////////////////////////////////////////////////////////////////////////////////
// Regiter allocation

struct GraphColoringData {
};

struct ColorNode {
	Color value;
	ColorNode* next;
};

struct ColorList {
	SingleList<ColorNode> list;
	u64 count;
};

void regallocAssignColor(Arena* arena, GraphColoring* coloring, MachineOperand operand, Color color) {
	GraphColoringEntry entry = {
		.color = color,
		.assigned = true,
	};
	operandMapAdd(arena, &coloring->map, operand, entry);
}

bool regallocIsColorAssigned(GraphColoring* coloring, MachineOperand operand) {
	MachineOperandMapNode<GraphColoringEntry>* node = operandMapSearch(&coloring->map, operand);
	bool result = node != NULL;
	return result;
}

u64 regallocColorsCount(MachineOperandMap<ColorList>* colors, MachineOperand operand) {
	MachineOperandMapNode<ColorList>* node = operandMapSearch(colors, operand);
	assert(node != NULL);
	return node->value.count;
}

const Color COLORED_REGS_COUNT_LIMITER = 10;

GraphColoring* regallocColorGraph(Arena* arena, InterferenceGraph* graph) {
	// What data do we need?
	// Mapping from location (var or reg) -> its color and list of excluded (saturated) values
	MachineOperandMap<ColorList> colors = operandMapCreate<ColorList>(arena, 1024);
	// First, we need to assign numbers to registers.
	GraphColoring* result = arenaPushStruct(arena, GraphColoring);
	result->map = operandMapCreate<GraphColoringEntry>(arena, 1024);

	// Assignable registers.
	result->colorToReg[0] = Reg_Rdi;
	result->colorToReg[1] = Reg_Rsi;
	result->colorToReg[2] = Reg_R8;
	result->colorToReg[3] = Reg_R9;
	result->colorToReg[4] = Reg_Rdx;
	result->colorToReg[5] = Reg_Rcx;
	result->colorToReg[6] = Reg_R10;
	result->colorToReg[7] = Reg_Rbx;
	result->colorToReg[8] = Reg_R12;
	result->colorToReg[9] = Reg_R13;
	Color coloredRegsCount = COLORED_REGS_COUNT_LIMITER;
	for (Color color = 0; color < coloredRegsCount; color++) {
		regallocAssignColor(arena, result, createRegOperand(result->colorToReg[color]), color);
	}

	// Banned registers.
	regallocAssignColor(arena, result, createRegOperand(Reg_Rax), -1);
	regallocAssignColor(arena, result, createRegOperand(Reg_Rsp), -2);
	regallocAssignColor(arena, result, createRegOperand(Reg_Rbp), -3);
	regallocAssignColor(arena, result, createRegOperand(Reg_R11), -4);
	regallocAssignColor(arena, result, createRegOperand(Reg_R15), -5);

	Color maxAssignedColor = coloredRegsCount - 1;
	while (true) {
		MachineOperandMapNode<ColorList>* cnode = NULL;
		u64 maxColorsCount = 0;

		// Find first unassigned color with max banned colors.
		for (u64 index = 0; index < graph->cap; index++) {
			for (InterferenceGraphNode* inode = graph->buckets[index].first; inode != NULL; inode = inode->next) {
				if (!regallocIsColorAssigned(result, inode->operand)) {
					MachineOperandMapNode<ColorList>* cnode2 = operandMapSearch(&colors, inode->operand);
					if (cnode2 != NULL) {
						u64 colorsCount = cnode2->value.count;
						if (maxColorsCount < colorsCount) {
							maxColorsCount = colorsCount;
							cnode = cnode2;
						}
					} else {
						ColorList list = {};
						MachineOperandMapNode<ColorList>* cnode2 = operandMapAdd(arena, &colors, inode->operand, list);
						if (maxColorsCount == 0) {
							cnode = cnode2;
						}
					}
				}
			}
		}

		if (cnode == NULL) {
			// We are done with coloring.
			break;
		}

		// Find appropriate color, assign it to the current node, and propagate it to the neighbours.
		const Color MAX_COLOR = 2048;
		for (Color color = 0; color < MAX_COLOR; color++) {
			bool exist = false;
			for (ColorNode* colorNode = cnode->value.list.first; colorNode != NULL; colorNode = colorNode->next) {
				if (color == colorNode->value) {
					exist = true;
					break;
				}
			}
			if (!exist) {
				regallocAssignColor(arena, result, cnode->operand, color);
				if (color >= maxAssignedColor) {
					maxAssignedColor = color;
				}
				TemproraryMemory scratch = beginScratchArena();
				MachineOperandList connected = interferenceGetConnected(scratch.arena, graph, cnode->operand);
				for (MachineOperandNode* opNode = connected.first; opNode != NULL; opNode = opNode->next) {
					MachineOperandMapNode<ColorList>* mopNode = operandMapSearch(&colors, opNode->operand);
					assert(mopNode != NULL);
					ColorNode* colorNode = arenaPushStruct(arena, ColorNode);
					colorNode->value = color;
					push(&mopNode->value.list, colorNode);
					mopNode->value.count++;
				}
				endScratchArena(scratch);
				break;
			}
		}
	}

	assert(maxAssignedColor >= 0);

	// Create mapping color -> reg or location;
	result->colorToRegOrLoc = arenaPushArray(arena, RegOrSlot, maxAssignedColor);
	result->maxColorInclusive = maxAssignedColor;
	u64 nextSlot = 0;
	result->maxSlotInclusive = nextSlot;
	for (Color color = 0; color <= result->maxColorInclusive; color++) {
		if (color < coloredRegsCount) {
			result->colorToRegOrLoc[color].isReg = true;
			result->colorToRegOrLoc[color].reg = result->colorToReg[color];
		} else {
			result->colorToRegOrLoc[color].isReg = false;
			result->colorToRegOrLoc[color].slot = nextSlot;
			result->maxSlotInclusive = nextSlot;
			nextSlot++;
		}
	}

	for (u64 index = 0; index < result->map.cap; index++) {
		for (MachineOperandMapNode<GraphColoringEntry>* node = result->map.buckets[index].first; node != NULL; node = node->next) {
			if (node->value.color >= 0) {
				node->value.regOrSlot = result->colorToRegOrLoc[node->value.color];
			}
		}
	}

	for (u64 index = 0; index < result->map.cap; index++) {
		for (MachineOperandMapNode<GraphColoringEntry>* node = result->map.buckets[index].first; node != NULL; node = node->next) {
			if (node->operand.kind == MachineOperand_Reg) {
				continue;
			}
			printf("--\n");
			writeOperand(stdout, node->operand);
			//printf(": %d\n", node->value.color);
			printf(": %d ", node->value.color);
			if (node->value.regOrSlot.isReg) {
				printf("reg %s\n", getRegString(node->value.regOrSlot.reg));
			} else {
				printf("slot %d\n", node->value.regOrSlot.slot);
			}
		}
	}

	return result;
}

GraphColoring* regallocAllocate(Arena* arena, MachineFunction* func) {
	Liveness liveness = computeLiveness(arena, func);
	InterferenceGraph* graph = buildInterferenceGraph(arena, func, &liveness);
	GraphColoring* result = regallocColorGraph(arena, graph);
	return result;
}

