#ifndef IR_H
#define IR_H

#include "strings.h"
#include "hashmap.h"

enum OperandKind {
	Operand_Variable,
	Operand_IntLiteral,
	Operand_TemporaryVar,
	Operand_Reg,
};

enum Reg {
    Reg_Rax,
    Reg_Eax,
    Reg_Al,
    Reg_Ah,
    Reg_Ax,
    Reg_Rbx,
    Reg_Ebx,
    Reg_Bx,
    Reg_Bh,
    Reg_Bl,
    Reg_Rcx,
    Reg_Ecx,
    Reg_Cl,
    Reg_Ch,
    Reg_Cx,
    Reg_Rdx,
    Reg_Edx,
    Reg_Dl,
    Reg_Dh,
    Reg_Dx,
    Reg_R8,
    Reg_R8d,
    Reg_R8b,
    Reg_R8w,
    Reg_R9,
    Reg_R9d,
    Reg_R9b,
    Reg_R9w,
    Reg_R10,
    Reg_R10d,
    Reg_R10w,
    Reg_R10b,
    Reg_R11,
    Reg_R11d,
    Reg_R11w,
    Reg_R11b,
    Reg_R12,
    Reg_R12d,
    Reg_R12w,
    Reg_R12b,
    Reg_R13,
    Reg_R13d,
    Reg_R13w,
    Reg_R13b,
    Reg_R14,
    Reg_R14d,
    Reg_R14w,
    Reg_R14b,
    Reg_R15,
    Reg_R15d,
    Reg_R15w,
    Reg_R15b,
    Reg_Rsp,
    Reg_Esp,
    Reg_Sp,
    Reg_Spl,
    Reg_Rsi,
    Reg_Esi,
    Reg_Si,
    Reg_Sil,
    Reg_Rdi,
    Reg_Edi,
    Reg_Di,
    Reg_Dil,
    Reg_Rbp,
    Reg_Ebp,
    Reg_Bp,
    Reg_Bpl,
    Reg_MAX,
};

struct Operand {
	OperandKind kind;
	union {
		String varName;
		i32 intValue;
		Reg reg;
	};
};

enum StmtKind {
	Stmt_Assignment,
	Stmt_Return,
	Stmt_Break,
	Stmt_Continue,
	Stmt_Compare,
	Stmt_Jump,
	Stmt_JumpEq,
	Stmt_JumpNotEq,
	Stmt_JumpLess,
	Stmt_JumpLessEq,
	Stmt_JumpGreater,
	Stmt_JumpGreaterEq,
	Stmt_MoveZeroExtend,
	Stmt_Label,
	Stmt_Call,
	Stmt_StorePointer,
	Stmt_LoadArray,
	Stmt_StoreArray,
	Stmt_AddressOfVariable,
	Stmt_AddressOfArray,
	Stmt_ConvertType,
};

enum Operator {
	Operator_Plus,
	Operator_Minus,
	Operator_Mult,
	Operator_Div,
	Operator_Assignment,
	Operator_Negate,
	Operator_LogicalNot,
	Operator_LogicalAnd,
	Operator_LogicalOr,
	Operator_BitwiseNot,
	Operator_BitwiseOr,
	Operator_BitwiseAnd,
	Operator_Equal,
	Operator_NotEqual,
	Operator_Greater,
	Operator_GreaterEqual,
	Operator_Less,
	Operator_LessEqual,
	Operator_LoadPointer,
	Operator_ShiftLeft,
	Operator_ShiftRight,
};

struct CallArg {
	Operand arg;
	CallArg* next;
};

struct Type;

struct Stmt {
	StmtKind kind;
	u32 size;
	union {
		struct {
			Operand operand;
		} ret;
		struct {
			Operator op;
			Operand dest;
			Operand operands[2];
		} assign;
		struct {
			u32 labelNum;
		} jump;
		struct {
			Operand operands[2];
		} cmp;
		struct {
			u32 labelNum;
		} label;
		struct {
			Operand dest;
			String funcName;
			SingleList<CallArg> args;
			u32 argCount;
		} call;
		struct {
			Operand dest;
			Operand value;
		} storePtr;
		struct {
			Operand dest;
			Operand base;
			Operand index;
		} loadArr;
		struct {
			Operand base;
			Operand index;
			Operand value;
		} storeArr;
		struct {
			Operand dest;
			Operand var;
		} addrVar;
		struct {
			Operand dest;
			Operand base;
			Operand index;
		} addrArr;
		struct {
			Operand dest;
			Operand source;
			Type* destType;
			Type* sourceType;
		} convert;
	};
	Stmt* next;
};

struct DeclaredVar {
	String name;
	DeclaredVar* next;
};

struct Param {
	String name;
	Param* next;
};

struct ParamList {
	Param* first;
	Param* last;
};

struct FuncSignature {
	String name;
	SingleList<Param> params;
	u32 paramCount;
};

struct FuncBody {
	SingleList<Stmt> stmts;
	u32 funcEndLabelNum;
};

enum TypeKind {
	Type_Int,
	Type_Int64,
	Type_Char,
	Type_Pointer,
	Type_Array
};

struct Type {
	TypeKind kind;
	union {
		struct {
			Type* pointee;
		} pointer;
		struct {
			Type* element;
			u32 size;
			bool sizeKnown;
		} array;
	};
};

struct FuncDef {
	FuncSignature signature;
	FuncBody body;
	SingleList<DeclaredVar> declearedVars;
	Hashmap varTypeMap;
	Type* returnType;
	FuncDef* next;
};

bool equal(Operand operand1, Operand operand2);

char* getRegString(Reg reg);

u32 getSizeFromType(Type* type);

Reg lowerRegSizeIfNeeded(u32 size, Reg regq);

bool isVarOperand(Operand operand);

#endif
