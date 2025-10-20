#ifndef MACHINE_H
#define MACHINE_H

#include "typedefs.h"
#include "strings.h"
#include "ir.h"
#include "memory.h"

enum MachineOperandKind {
	MachineOperand_Reg,
	MachineOperand_IntLiteral,
	MachineOperand_Memory,
	MachineOperand_Var,
};

enum AddressMode {
	AddressMode_Base,
	AddressMode_Disp,
	AddressMode_BaseDisp,
	AddressMode_BaseIndex,
	AddressMode_BaseIndexDisp,
	AddressMode_IndexDisp,
};

struct MemoryAddress {
	AddressMode mode;
	Reg base;
	Reg index;
	u8 scale;
	u32 displacement;
};

struct MachineOperand {
	MachineOperandKind kind;
	union {
		Reg reg;
		i32 literal;
		String var;
		MemoryAddress mem;
	};
};

enum Opcode {
	Opcode_Label,
	Opcode_Mov,
	Opcode_Call,
	Opcode_Add,
	Opcode_Sub,
	Opcode_Imul,
	Opcode_Idiv,
	Opcode_Lea,
	Opcode_Push,
	Opcode_Pop,
	Opcode_Jump,
	Opcode_JumpEq,
	Opcode_JumpNotEq,
	Opcode_JumpLess,
	Opcode_JumpLessEq,
	Opcode_JumpGreater,
	Opcode_JumpGreaterEq,
	Opcode_Cdq,
};

struct Instruction {
	Opcode opcode;
    MachineOperand operands[3];
	u32 operandCount;
    u32 labelNum;
    String funcName;
	u32 size;
    Instruction* next;
    Instruction* prev;
};

struct InstructionList {
    Instruction* first;
    Instruction* last;
};

enum VarSlotKind {
	VarSlot_RegParam,
	VarSlot_StackParam,
	VarSlot_Local,
};

struct VarSlot {
	VarSlot* next;
	Type* type;
	Operand var; // TODO: remove this field.
	String varName;
	u32 index;
	VarSlotKind kind;
	u32 offset;
	u32 size;
};

struct VarSlots {
	Hashmap varsMap;
	u32 stackParamCount;
	u32 bytesInFrame;
	u32 lastOffset;
};

struct MachineFunction {
	DoubleList<Instruction> instructions;
    ParamList params;
    MachineFunction* next;
	String name;
	VarSlots varSlots;
	Hashmap varTypeMap;
	SingleList<DeclaredVar> declaredVars;
};

struct MachineFunctionList {
    MachineFunction* first;
    MachineFunction* last;
};

struct MachineProgram {
    SingleList<MachineFunction> functions;
};

MachineFunction* convertIRFunctionToMachineFunction(Arena* arena, FuncDef* funcDef);

void addMachineFunction(Arena* arena, MachineProgram* program, MachineFunction* function);

void writeMachineFunction(FILE* out, MachineFunction* function);

void exposeStackLocations(Arena* arena, MachineFunction* function);

void fixupInstructions(Arena* arena, MachineFunction* function);

#endif
