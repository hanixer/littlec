#include <cstddef>
#include <cstring>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>
#include <windows.h>

#include "hashmap.h"
#include "tree_sitter/api.h"
#include "typedefs.h"
#include "parser_defs.h"
#include "memory.h"
#include "strings.h"

#include "strings.cpp"
#include "hashmap.cpp"
#include "memory.cpp"

// Move some of them to some common file common.h sometime.
#define arrayCount(a) (sizeof(a)/sizeof((a)[0]))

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
	Reg_Rcx,
	Reg_Ecx,
	Reg_Cl,
	Reg_Rdx,
	Reg_Edx,
	Reg_Dl,
	Reg_R8,
	Reg_R8d,
	Reg_R8b,
	Reg_R9,
	Reg_R9d,
	Reg_R9b,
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

struct LineTable {
	u32* linesOffsets;
	u32 count;
};

struct SourceCodeData {
	char* source;
	LineTable lineTable;
};

struct LoopLabelsNode {
	u32 beginLabelNum;
	u32 endLabelNum;
	LoopLabelsNode* next;
};

struct LabelStack {
	LoopLabelsNode* top;
	LoopLabelsNode* free;
};

struct VisitData {
	Arena* arena;
	FuncDef* currFunc;
	SingleList<FuncDef> funcDefs;
	SourceCodeData sourceCodeData;
	u32 tempCount;
	u32 labelCount;
	LabelStack loopLabels;
};

void inline addStmt(FuncBody* body, Stmt* stmt) {
	push(&body->stmts, stmt);
}

void inline addStmt(VisitData* data, Stmt* stmt) {
	addStmt(&data->currFunc->body, stmt);
}

void inline pushLoopLabels(VisitData* data, u32 beginLabelNum, u32 endLabelNum) {
	if (data->loopLabels.free != NULL) {
		LoopLabelsNode* node = data->loopLabels.free;
		data->loopLabels.free = node->next;
		node->beginLabelNum = beginLabelNum;
		node->endLabelNum = endLabelNum;
		node->next = data->loopLabels.top;
		data->loopLabels.top = node;
	} else {
		LoopLabelsNode* node = arenaPushStruct(data->arena, LoopLabelsNode);
		node->beginLabelNum = beginLabelNum;
		node->endLabelNum = endLabelNum;
		node->next = data->loopLabels.top;
		data->loopLabels.top = node;
	}
}

void inline popLoopLabels(VisitData* data) {
	LoopLabelsNode* node = data->loopLabels.top;
	data->loopLabels.top = node->next;
	node->next = data->loopLabels.free;
	data->loopLabels.free = node;
}

Type* createIntType(Arena* arena) {
	Type* result = arenaPushStruct(arena, Type);
	result->kind = Type_Int;
	return result;
}

Type* createCharType(VisitData* data) {
	Type* result = arenaPushStruct(data->arena, Type);
	result->kind = Type_Char;
	return result;
}

Type* createIntType(VisitData* data) {
	return createIntType(data->arena);
}

Type* createInt64Type(VisitData* data) {
	Type* result = arenaPushStruct(data->arena, Type);
	result->kind = Type_Int64;
	return result;
}

Type* createPointerType(VisitData* data, Type* pointee) {
	assert(pointee != 0);
	Type* result = arenaPushStruct(data->arena, Type);
	result->kind = Type_Pointer;
	result->pointer.pointee = pointee;
	return result;
}

Type* createArrayType(VisitData* data, Type* element, u32 size) {
	Type* result = arenaPushStruct(data->arena, Type);
	result->kind = Type_Array;
	result->array.element = element;
	result->array.size = size;
	return result;
}

Type* createPointerToIntType(VisitData* data) {
	Type* result = createPointerType(data, createIntType(data));
	return result;
}

void addVarType(Arena* arena, FuncDef* func, String varName, Type* type) {
	hashmapAdd(arena, &func->varTypeMap, varName, type);
}

void addVarType(VisitData* data, String varName, Type* type) {
	addVarType(data->arena, data->currFunc, varName, type);
}

Type* getOperandType(Arena* arena, FuncDef* func, Operand expr) {
	Type* result = 0;
	if (expr.kind == Operand_Variable || expr.kind == Operand_TemporaryVar) {
		KeyValuePair* pair = hashmapSearch(&func->varTypeMap, expr.varName);
		if (pair != 0) {
			result = (Type*)pair->value;
		}
	} else if (expr.kind == Operand_IntLiteral) {
		result = createIntType(arena);
	} else {
		fprintf(stderr, "Cannot get type for operand\n");
		assert(false);
	}
	return result;
}

Type* getOperandType(VisitData* data, Operand expr) {
	return getOperandType(data->arena, data->currFunc, expr);
}

u32 getSizeFromType(Type* type) {
	u32 size;
	switch (type->kind) {
	case Type_Char:
		size = 1;
		break;
	case Type_Int:
		size = 4;
		break;
	case Type_Int64:
		size = 8;
		break;
	case Type_Pointer:
		size = 8;
		break;
	default:
		size = 8;
		fprintf(stderr, "Cannot get size from type: %d\n", type->kind);
		assert(false);
		break;
	}
	return size;
}

void addDeclaredVar(VisitData* data, String name, bool isPointer, Type* type) {
	DeclaredVar* var = arenaPushStruct(data->arena, DeclaredVar);
	var->name = name;
	push(&data->currFunc->declearedVars, var);
	// TODO: looks like there is some redundancy.
	addVarType(data, name, type);
}

u32 pointToFlatIndex(LineTable lineTable, TSPoint point) {
	return lineTable.linesOffsets[point.row] + point.column;
}

bool nodeContentEqualsString(SourceCodeData data, TSNode node, String string) {
	TSPoint pointStart = ts_node_start_point(node);
	TSPoint pointEnd = ts_node_end_point(node);
	u32 start = pointToFlatIndex(data.lineTable, pointStart);
	u32 end = pointToFlatIndex(data.lineTable, pointEnd);
	String sourceString = stringFromRange(data.source, start, end);
	bool result = stringEqual(sourceString, string);
	return result;
}

bool isMain(SourceCodeData data, TSNode node) {
	if (ts_node_symbol(node) == sym_function_definition) {
		TSNode declarator1 = ts_node_child_by_field_id(node, field_declarator);
		if (!ts_node_is_null(declarator1)) {
			TSNode declarator2 = ts_node_child_by_field_id(declarator1, field_declarator);
			if (!ts_node_is_null(declarator2)) {
				TSPoint start = ts_node_start_point(declarator2);
				TSPoint end = ts_node_end_point(declarator2);
				if (nodeContentEqualsString(data, declarator2, stringLit("main"))) {
					return true;
				}
			}
		}
	}
	return false;
}

String stringFromNode(Arena* arena, SourceCodeData sourceData, TSNode node) {
	u32 start = pointToFlatIndex(sourceData.lineTable, ts_node_start_point(node));
	u32 end = pointToFlatIndex(sourceData.lineTable, ts_node_end_point(node));
	String result = stringFromRangeCopy(arena, sourceData.source, start, end);
	return result;
}

Operand nextTemporaryVar(VisitData* data) {
	u32 number = data->tempCount++;
	char buf[16]; // The maximum u32 has 10 digits.
	u32 digitsCount = 0;
	char* p = buf;
	for (u32 i = number; i != 0; i /= 10) {
		assert(digitsCount < 16);
		u32 digit = i % 10;
		char character = '0' + (char)digit;
		digitsCount++;
		*p = character;
		p++;
	}
	String varName = stringCreate(data->arena, digitsCount + 2);

	// Reverse the digits and copy to the result string.
	char* src = buf;
	char* dst = varName.data + digitsCount + 1;
	for (u32 i = 0; i < digitsCount; i++) {
		*dst = *src;
		src++;
		dst--;
	}
	varName.data[0] = '$';
	varName.data[1] = 't';
	return {
		.kind = Operand_TemporaryVar,
		.varName = varName,
	};
}

u32 nextLabelNum(VisitData* data) {
	data->labelCount++;
	return data->labelCount;
}

Operand saveToVarIfLiteral(VisitData* data, Operand literal) {
	if (literal.kind == Operand_IntLiteral) {
		Stmt* stmt = arenaPushStruct(data->arena, Stmt);
		stmt->kind = Stmt_Assignment;
		stmt->assign.op = Operator_Assignment;
		stmt->assign.dest = nextTemporaryVar(data);
		stmt->assign.operands[0] = literal;
		stmt->size = 4;
		addStmt(data, stmt);
		addVarType(data, stmt->assign.dest.varName, createIntType(data));
		return stmt->assign.dest;
	} else {
		return literal;
	}
}

Stmt* createCompareToConstant(VisitData* data, Operand operand, int constant) {
	Stmt* cmp = arenaPushStruct(data->arena, Stmt);
	cmp->kind = Stmt_Compare;
	cmp->cmp.operands[0] = operand;
	cmp->cmp.operands[1] = {
		.kind = Operand_IntLiteral,
		.intValue = constant
	};
	cmp->size = getSizeFromType(getOperandType(data, operand));
	return cmp;
}

Stmt* createAssignConstantToReg(VisitData* data, Reg reg, int constant) {
	Stmt* mov = arenaPushStruct(data->arena, Stmt);
	mov->kind = Stmt_Assignment;
	mov->assign.op = Operator_Assignment;
	mov->assign.dest.kind = Operand_Reg;
	mov->assign.dest.reg = Reg_Eax;
	mov->assign.operands[0] = {
		.kind = Operand_IntLiteral,
		.intValue = constant
	};
	mov->size = 4;
	return mov;
}

Stmt* createStoreArray(VisitData* data, Operand base, Operand index, Operand value) {
	Stmt* stmt = arenaPushStruct(data->arena, Stmt);
	stmt->kind = Stmt_StoreArray;
	stmt->storeArr.base = base;
	stmt->storeArr.index = index;
	stmt->storeArr.value = value;
	if (value.kind == Operand_IntLiteral) {
		stmt->size = 4;
	} else {
		stmt->size = getSizeFromType(getOperandType(data, value));
	}
	return stmt;
}

bool isComparisonOp(Operator op) {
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

Operand createIntLiteral(int intValue) {
	Operand result = {
		.kind = Operand_IntLiteral,
		.intValue = intValue
	};
	return result;
}

Stmt* createAssignBinOp(VisitData* data, Operator op, Operand dest, Operand left, Operand right) {
	Stmt* stmt = arenaPushStruct(data->arena, Stmt);
	stmt->kind = Stmt_Assignment;
	stmt->assign.op = op;
	stmt->assign.dest = dest;
	Type* type = getOperandType(data, dest);
	u32 size = getSizeFromType(type);
	stmt->size = size;
	if (op == Operator_Div) {
		// For divide operation, save the literal to a stack location.
		stmt->assign.operands[0] = left;
		stmt->assign.operands[1] = saveToVarIfLiteral(data, right);
	} else if (isComparisonOp(op)) {
		stmt->assign.operands[0] = saveToVarIfLiteral(data, left);
		stmt->assign.operands[1] = saveToVarIfLiteral(data, right);
	} else {
		stmt->assign.operands[0] = left;
		stmt->assign.operands[1] = right;
	}
	return stmt;
}

bool isIntOperand(VisitData* data, Operand operand) {
	Type* type = getOperandType(data, operand);
	return type != 0 && type->kind == Type_Int;
}

Stmt* createUnaryIntOp(VisitData* data, Operator op, Operand operand, Operand* resultVar) {
	Stmt* stmt = arenaPushStruct(data->arena, Stmt);
	stmt->kind = Stmt_Assignment;
	stmt->assign.op = op;
	if (resultVar != 0) {
		stmt->assign.dest = *resultVar;
	} else {
		stmt->assign.dest = nextTemporaryVar(data);
		// We assume this is not a pointer.
		addVarType(data, stmt->assign.dest.varName, createIntType(data));
	}
	assert(isIntOperand(data, stmt->assign.dest));
	stmt->size = 4; // We assume that the type is always int.
	stmt->assign.operands[0] = operand;
	return stmt;
}

Stmt* createSimpleAssign(VisitData* data, Operand left, Operand right) {
	Stmt* stmt = arenaPushStruct(data->arena, Stmt);
	stmt->kind = Stmt_Assignment;
	stmt->assign.op = Operator_Assignment;
	stmt->assign.dest = left;
	stmt->assign.operands[0] = right;
	stmt->size = getSizeFromType(getOperandType(data, left));
	return stmt;
}

Stmt* createConvertStmt(VisitData* data, Operand dest, Operand source, Type* destType, Type* sourceType) {
	Stmt* stmt = arenaPushStruct(data->arena, Stmt);
	stmt->kind = Stmt_ConvertType;
	stmt->convert.dest = dest;
	stmt->convert.source = source;
	stmt->convert.destType = destType;
	stmt->convert.sourceType = sourceType;
	return stmt;
}

Stmt* createLabel(VisitData* data, u32 labelNum) {
	Stmt* endLabel = arenaPushStruct(data->arena, Stmt);
	endLabel->kind = Stmt_Label;
	endLabel->label.labelNum = labelNum;
	return endLabel;
}

Stmt* createJump(VisitData* data, StmtKind jumpKind, u32 labelNum) {
	Stmt* jump = arenaPushStruct(data->arena, Stmt);
	jump->kind = jumpKind;
	jump->jump.labelNum = labelNum;
	return jump;
}

Operator getOperatorFromSymbol(TSSymbol symbol) {
	switch (symbol) {
		case anon_sym_PLUS:
			return Operator_Plus;
		case anon_sym_DASH:
			return Operator_Minus;
		case anon_sym_STAR:
			return Operator_Mult;
		case anon_sym_SLASH:
			return Operator_Div;
		case anon_sym_AMP:
			return Operator_BitwiseAnd;
		case anon_sym_AMP_AMP:
			return Operator_LogicalAnd;
		case anon_sym_PIPE:
			return Operator_BitwiseOr;
		case anon_sym_PIPE_PIPE:
			return Operator_LogicalOr;
		case anon_sym_TILDE:
			return Operator_BitwiseNot;
		case anon_sym_EQ_EQ:
			return Operator_Equal;
		case anon_sym_BANG_EQ:
			return Operator_NotEqual;
		case anon_sym_GT:
			return Operator_Greater;
		case anon_sym_GT_EQ:
			return Operator_GreaterEqual;
		case anon_sym_LT:
			return Operator_Less;
		case anon_sym_LT_EQ:
			return Operator_LessEqual;
		case anon_sym_LT_LT:
			return Operator_ShiftLeft;
		case anon_sym_GT_GT:
			return Operator_ShiftRight;
		default:
			fprintf(stderr, "Wrong operation symbol %d\n", symbol);
			assert(false);
			return Operator_Plus;
	}
}

struct LabelInfo {
	u32 labelNum;
	bool used;
};

LabelInfo createLabelInfo(VisitData* data) {
	LabelInfo labelInfo = {nextLabelNum(data), false};
	return labelInfo;
}

u32 pickLabel(bool jumpOnTrue, LabelInfo* thenLabel, LabelInfo* elseLabel) {
	if (jumpOnTrue) {
		thenLabel->used = true;
		return thenLabel->labelNum;
	} else {
		elseLabel->used = true;
		return elseLabel->labelNum;
	}
}

Operand visitExpr(VisitData* data, TSNode node, Operand* resultVar = NULL);

void visitSimpleCondition(VisitData* data, TSNode node, bool jumpOnTrue, LabelInfo* thenLabel, LabelInfo* elseLabel) {
	Operand cond = visitExpr(data, node);
	cond = saveToVarIfLiteral(data, cond);
	addStmt(data, createCompareToConstant(data, cond, 0));
	StmtKind jumpKind = jumpOnTrue ? Stmt_JumpNotEq : Stmt_JumpEq;
	u32 labelNum = pickLabel(jumpOnTrue, thenLabel, elseLabel);
	addStmt(data, createJump(data, jumpKind, labelNum));
}

void visitCondition(VisitData* data, TSNode node, bool jumpOnTrue, LabelInfo* thenLabel, LabelInfo* elseLabel) {
	if (ts_node_symbol(node) == sym_parenthesized_expression) {
		return visitCondition(data, ts_node_named_child(node, 0), jumpOnTrue, thenLabel, elseLabel);
	} else if (ts_node_symbol(node) == sym_binary_expression) {
		assert(ts_node_child_count(node) == 3);
		TSSymbol opSymbol = ts_node_symbol(ts_node_child(node, 1));
		Operator op = getOperatorFromSymbol(opSymbol);
		if (isComparisonOp(op)) {
			Operand left = visitExpr(data, ts_node_child(node, 0));
			Operand right = visitExpr(data, ts_node_child(node, 2));
			Stmt* cmp = arenaPushStruct(data->arena, Stmt);
			cmp->kind = Stmt_Compare;
			cmp->cmp.operands[0] = left;
			cmp->cmp.operands[1] = right;
			cmp->size = getSizeFromType(getOperandType(data, left));
			/*
			{
				Type* rightType = getOperandType(data, right);
				u32 rightSize = getSizeFromType(rightType);
				assert(cmp->size == rightSize);
			}
			*/
			addStmt(data, cmp);
			StmtKind jumpKind;
			switch (op) {
				case Operator_Equal:
					jumpKind = jumpOnTrue ? Stmt_JumpEq : Stmt_JumpNotEq;
					break;
				case Operator_NotEqual:
					jumpKind = jumpOnTrue ? Stmt_JumpNotEq : Stmt_JumpEq;
					break;
				case Operator_Greater:
					jumpKind = jumpOnTrue ? Stmt_JumpGreater : Stmt_JumpLessEq;
					break;
				case Operator_Less:
					jumpKind = jumpOnTrue ? Stmt_JumpLess : Stmt_JumpGreaterEq;
					break;
				case Operator_GreaterEqual:
					jumpKind = jumpOnTrue ? Stmt_JumpGreaterEq : Stmt_JumpLess;
					break;
				case Operator_LessEqual:
					jumpKind = jumpOnTrue ? Stmt_JumpLessEq : Stmt_JumpGreater;
					break;
				default:
					fprintf(stderr, "Unimplemented comparison operator %d\n", op);
					assert(false);
					jumpKind = Stmt_JumpEq;
					break;
			}
			u32 labelNum = pickLabel(jumpOnTrue, thenLabel, elseLabel);
			addStmt(data, createJump(data, jumpKind, labelNum));
		} else if (op == Operator_LogicalAnd) {
			LabelInfo andThenLabel = createLabelInfo(data);
			visitCondition(data, ts_node_child(node, 0), false, &andThenLabel, elseLabel);
			if (andThenLabel.used) {
				addStmt(data, createLabel(data, andThenLabel.labelNum));
			}
			visitCondition(data, ts_node_child(node, 2), jumpOnTrue, thenLabel, elseLabel);
		} else if (op == Operator_LogicalOr) {
			LabelInfo orElseLabel = createLabelInfo(data);
			visitCondition(data, ts_node_child(node, 0), true, thenLabel, &orElseLabel);
			if (orElseLabel.used) {
				addStmt(data, createLabel(data, orElseLabel.labelNum));
			}
			visitCondition(data, ts_node_child(node, 2), jumpOnTrue, thenLabel, elseLabel);
		} else {
			visitSimpleCondition(data, node, jumpOnTrue, thenLabel, elseLabel);
		}
	} else if ((ts_node_symbol(node) == sym_unary_expression) && 
		       (ts_node_symbol(ts_node_child(node, 0)) == anon_sym_BANG)) {
		// Negation.
		visitCondition(data, ts_node_child(node, 1), !jumpOnTrue, elseLabel, thenLabel);
	} else {
		visitSimpleCondition(data, node, jumpOnTrue, thenLabel, elseLabel);
	}
}

inline Operand assignToVarIfNeededAndReturn(VisitData* data, Operand expr, Operand* resultVar) {
	if (resultVar != NULL) {
		addStmt(data, createSimpleAssign(data, *resultVar, expr));
		return *resultVar;
	} else {
		return expr;
	}
}

void printTypeMap(Arena* arena, FuncDef* func) {
	TemproraryMemory temp = beginTemporaryMemory(arena);
	printf("======================\n");
	for (u64 i = 0; i < func->varTypeMap.cap; i++) {
		HashmapBucket* bucket = func->varTypeMap.buckets + i;
		for (HashmapNode* node = bucket->first; node != 0; node = node->next) {
			String key = stringCopy(temp.arena, node->pair.key);
			Type* type = (Type*)node->pair.value;
			printf("%s %s\n", key.data, (type == 0 ? "null" : (type->kind == Type_Pointer ? "pointer" : "int")));
		}
	}
	printf("======================\n");
	endTemporaryMemory(temp);
}

i32 parseIntLiteral(VisitData* data, TSNode node) {
	u32 start = pointToFlatIndex(data->sourceCodeData.lineTable, ts_node_start_point(node));
	u32 end = pointToFlatIndex(data->sourceCodeData.lineTable, ts_node_end_point(node));
	String s = stringFromRange(data->sourceCodeData.source, start, end); 
	i32 literal = parseI32(s);
	return literal;
}

Type* getArrayOrPointerElementType(Type* type) {
	Type* result = 0;
	if (type != 0) {
		if (type->kind == Type_Array) {
			result = type->array.element;
		} else if (type->kind == Type_Pointer) {
			result = type->pointer.pointee;
		}
	}
	return result;
}

Type* tryCreateBasicTypeFromNode(VisitData* data, TSNode typeNode) {
	Type* result = 0;
	if (nodeContentEqualsString(data->sourceCodeData, typeNode, stringLit("int"))) {
		result = createIntType(data);
	} else if (nodeContentEqualsString(data->sourceCodeData, typeNode, stringLit("char"))) {
		result = createCharType(data);
	}
	return result;
}

Operand visitExpr(VisitData* data, TSNode node, Operand* resultVar) {
	TSSymbol nodeSymbol = ts_node_symbol(node);
	if (nodeSymbol == sym_number_literal) {
		i32 literal = parseIntLiteral(data, node);
		Operand expr = {
			.kind = Operand_IntLiteral,
			.intValue = literal
		};
		return assignToVarIfNeededAndReturn(data, expr, resultVar);
	} else if (nodeSymbol == sym_identifier) {
		String name = stringFromNode(data->arena, data->sourceCodeData, node);
		Operand expr = {
			.kind = Operand_Variable,
			.varName = name
		};
		return assignToVarIfNeededAndReturn(data, expr, resultVar);
	} else if (nodeSymbol == sym_parenthesized_expression) {
		return visitExpr(data, ts_node_named_child(node, 0), resultVar);
	} else if (nodeSymbol == sym_update_expression) {
		TSNode child0 = ts_node_child(node, 0);
		TSSymbol symbolChild0 = ts_node_symbol(child0);
		TSNode child1 = ts_node_child(node, 1);
		TSSymbol symbolChild1 = ts_node_symbol(child1);
		Operator op;
		bool pre;
		if (symbolChild0 == anon_sym_PLUS_PLUS) {
			op = Operator_Plus;
			pre = true;
		} else if (symbolChild0 == anon_sym_DASH_DASH) {
			op = Operator_Minus;
			pre = true;
		} else if (symbolChild1 == anon_sym_PLUS_PLUS) {
			op = Operator_Plus;
			pre = false;
		} else if (symbolChild1 == anon_sym_DASH_DASH) {
			op = Operator_Minus;
			pre = false;
		} else {
			fprintf(stderr, "Undefined operation for increment/decrement: child0 %d, child1 %d\n", symbolChild0, symbolChild1);
			assert(false);
		}
		if (pre) {
			// Preincrement/predecrement
			Operand expr = visitExpr(data, child1);
			Stmt* assign = createAssignBinOp(data, op, expr, expr, createIntLiteral(1));
			addStmt(data, assign);
			return assignToVarIfNeededAndReturn(data, expr, resultVar);
		} else if (ts_node_symbol(ts_node_parent(node)) == sym_expression_statement) {
			// Postincrement/postdecrement.
			// The case where
			// the node's parent is an expression statement,
			// like: a++;
			// TODO: very similar to the previous branch.
			Operand expr = visitExpr(data, child0);
			Stmt* assign = createAssignBinOp(data, op, expr, expr, createIntLiteral(1));
			addStmt(data, assign);
			return assignToVarIfNeededAndReturn(data, expr, resultVar);
		} else {
			// Postincrement/postdecrement.
			Operand expr = visitExpr(data, child0);
			Operand finalResult;
			if (resultVar != 0) {
				finalResult = *resultVar;
			} else {
				finalResult = nextTemporaryVar(data);
				Type* type = getOperandType(data, expr);
				assert(type != 0);
				addVarType(data, finalResult.varName, type);
			}
			addStmt(data, createSimpleAssign(data, finalResult, expr));
			addStmt(data, createAssignBinOp(data, op, expr, expr, createIntLiteral(1)));
			return finalResult;
		}
	} else if (nodeSymbol == sym_comma_expression) {
		visitExpr(data, ts_node_named_child(node, 0));
		Operand right = visitExpr(data, ts_node_named_child(node, 1));
		if (resultVar != NULL) {
			addStmt(data, createSimpleAssign(data, *resultVar, right));
			return *resultVar;
		} else {
			Operand result = saveToVarIfLiteral(data, right);
			return result;
		}
	} else if (nodeSymbol == sym_binary_expression) {
		assert(ts_node_child_count(node) == 3);
		TSSymbol opSymbol = ts_node_symbol(ts_node_child(node, 1));
		Operator op = getOperatorFromSymbol(opSymbol);
		if (op == Operator_LogicalAnd) {
			Operand left = visitExpr(data, ts_node_child(node, 0));
			left = saveToVarIfLiteral(data, left);
			addStmt(data, createCompareToConstant(data, left, 0));
			u32 falseLabelNum = nextLabelNum(data); 
			addStmt(data, createJump(data, Stmt_JumpEq, falseLabelNum));
			Operand right = visitExpr(data, ts_node_child(node, 2));
			right = saveToVarIfLiteral(data, right);
			addStmt(data, createCompareToConstant(data, right, 0));
			addStmt(data, createJump(data, Stmt_JumpEq, falseLabelNum));
			addStmt(data, createAssignConstantToReg(data, Reg_Eax, 1));
			u32 endLabelNum = nextLabelNum(data);
			addStmt(data, createJump(data, Stmt_Jump, endLabelNum));
			addStmt(data, createLabel(data, falseLabelNum));
			addStmt(data, createAssignConstantToReg(data, Reg_Eax, 0));
			addStmt(data, createLabel(data, endLabelNum));
			Stmt* movzx = arenaPushStruct(data->arena, Stmt);
			movzx->kind = Stmt_MoveZeroExtend;
			movzx->assign.dest.kind = Operand_Reg;
			movzx->assign.dest.reg = Reg_Eax;
			movzx->assign.operands[0].kind = Operand_Reg;
			movzx->assign.operands[0].reg = Reg_Al;
			addStmt(data, movzx);
			Stmt* finalMove = arenaPushStruct(data->arena, Stmt);
			finalMove->kind = Stmt_Assignment;
			finalMove->assign.op = Operator_Assignment;
			if (resultVar != 0) {
				finalMove->assign.dest = *resultVar;
			} else {
				finalMove->assign.dest = nextTemporaryVar(data);
				addVarType(data, finalMove->assign.dest.varName, createIntType(data));
			}
			finalMove->assign.operands[0] = {
				.kind = Operand_Reg,
				.reg = Reg_Eax
			};
			assert(isIntOperand(data, finalMove->assign.dest));
			finalMove->size = 4;
			addStmt(data, finalMove);
			return finalMove->assign.dest;
		} else if (op == Operator_LogicalOr) {
			Operand left = visitExpr(data, ts_node_child(node, 0));
			left = saveToVarIfLiteral(data, left);
			addStmt(data, createCompareToConstant(data, left, 0));
			u32 trueLabelNum = nextLabelNum(data);
			addStmt(data, createJump(data, Stmt_JumpNotEq, trueLabelNum));
			Operand right = visitExpr(data, ts_node_child(node, 2));
			right = saveToVarIfLiteral(data, right);
			addStmt(data, createCompareToConstant(data, right, 0));
			u32 falseLabelNum = nextLabelNum(data);
			addStmt(data, createJump(data, Stmt_JumpEq, falseLabelNum));
			addStmt(data, createLabel(data, trueLabelNum));
			addStmt(data, createAssignConstantToReg(data, Reg_Eax, 1));
			u32 endLabelNum = nextLabelNum(data);
			addStmt(data, createJump(data, Stmt_Jump, endLabelNum));
			addStmt(data, createLabel(data, falseLabelNum));
			addStmt(data, createAssignConstantToReg(data, Reg_Eax, 0));
			addStmt(data, createLabel(data, endLabelNum));
			Stmt* movzx = arenaPushStruct(data->arena, Stmt);
			movzx->kind = Stmt_MoveZeroExtend;
			movzx->assign.dest.kind = Operand_Reg;
			movzx->assign.dest.reg = Reg_Eax;
			movzx->assign.operands[0].kind = Operand_Reg;
			movzx->assign.operands[0].reg = Reg_Al;
			addStmt(data, movzx);
			Stmt* finalMove = arenaPushStruct(data->arena, Stmt);
			finalMove->kind = Stmt_Assignment;
			finalMove->assign.op = Operator_Assignment;
			if (resultVar != 0) {
				finalMove->assign.dest = *resultVar;
			} else {
				finalMove->assign.dest = nextTemporaryVar(data);
				addVarType(data, finalMove->assign.dest.varName, createIntType(data));
			}
			finalMove->assign.operands[0] = {
				.kind = Operand_Reg,
				.reg = Reg_Eax
			};
			assert(isIntOperand(data, finalMove->assign.dest));
			finalMove->size = 4;
			addStmt(data, finalMove);
			return finalMove->assign.dest;
		} else {
			// Binary operation.
			Operand left = visitExpr(data, ts_node_child(node, 0));
			Operand right = visitExpr(data, ts_node_child(node, 2));
			Type* leftType = getOperandType(data, left);
			Type* rightType = getOperandType(data, right);
			Type* resultType = 0;
			if (leftType == 0 || rightType == 0) {
				fprintf(stderr, "Cannot get type for left or right sub expression\n");
				printTypeMap(data->arena, data->currFunc);
				assert(false);
			} else if (leftType->kind == Type_Char && right.kind == Operand_IntLiteral) {
				resultType = leftType;
			} else if (left.kind == Operand_IntLiteral && rightType->kind == Type_Char) {
				resultType = rightType;
			} else if (leftType->kind == Type_Char && rightType->kind == Type_Int) {
				resultType = rightType;
			} else if (leftType->kind == Type_Int && rightType->kind == Type_Char) {
				resultType = leftType;
			} else if (leftType->kind == Type_Char && rightType->kind == Type_Char) {
				resultType = leftType;
			} else if (leftType->kind == Type_Int && rightType->kind == Type_Int) {
				resultType = leftType;
			} else if (leftType->kind == Type_Int && rightType->kind == Type_Pointer) {
				resultType = rightType;
			} else if (leftType->kind == Type_Pointer && rightType->kind == Type_Int) {
				resultType = leftType;
			} else if (leftType->kind == Type_Array && rightType->kind == Type_Int) {
				resultType = createPointerType(data, leftType->array.element);
			} else if (op == Operator_Minus && 
				leftType->kind == Type_Pointer && 
				(rightType->kind == Type_Pointer || rightType->kind == Type_Array)) {
				resultType = createIntType(data);
			} else {
				fprintf(stderr, "Wrong types for binary operations: left %d, right %d, op %d\n", leftType->kind, rightType->kind, op);
				assert(false);
			}
			Operand dest;
			if (resultVar != 0) {
				dest = *resultVar;
			} else {
				dest = nextTemporaryVar(data);
				addVarType(data, dest.varName, resultType);
			}
			Stmt* stmt = createAssignBinOp(data, op, dest, left, right);
			addStmt(data, stmt);
			return dest;
		}
	} else if (nodeSymbol == sym_unary_expression) {
		assert(ts_node_child_count(node) == 2);
		TSSymbol opSymbol = ts_node_symbol(ts_node_child(node, 0));
		if (opSymbol == anon_sym_DASH) {
			Operand inner = visitExpr(data, ts_node_child(node, 1));
			Stmt* stmt = createUnaryIntOp(data, Operator_Negate, inner, resultVar);
			addStmt(data, stmt);
			return stmt->assign.dest;
		} else if (opSymbol == anon_sym_BANG) {
			Operand inner = visitExpr(data, ts_node_child(node, 1));
			inner = saveToVarIfLiteral(data, inner);
			Stmt* stmt = createUnaryIntOp(data, Operator_LogicalNot, inner, resultVar);
			addStmt(data, stmt);
			return stmt->assign.dest;
		} else {
			fprintf(stderr, "Unimplemented unary expression, operation symbol: %d\n", opSymbol);
			assert(false); // Unimplement unary expression.
		}
	} else if (nodeSymbol == sym_assignment_expression) {
		TSNode left = ts_node_child(node, 0);
		TSSymbol leftSymbol = ts_node_symbol(left);
		TSSymbol opSymbol = ts_node_symbol(ts_node_child(node, 1));
		TSNode right = ts_node_child(node, 2);
		if (leftSymbol == sym_identifier) {
			String varName = stringFromNode(data->arena, data->sourceCodeData, left);
			if (opSymbol == anon_sym_EQ) {
				Operand dest = {
					.kind = Operand_Variable,
					.varName = varName
				};
				Operand rightExpr = visitExpr(data, right, &dest);
				assert(resultVar == NULL); // TODO: What should we do here? Theoretically this is possible: a = b = 3;
				return dest;
			} else {
				Operand rightExpr = visitExpr(data, right);
				Operator op;
				switch (opSymbol) {
					case anon_sym_PLUS_EQ:
						op = Operator_Plus;
						break;
					case anon_sym_DASH_EQ:
						op = Operator_Minus;
						break;
					case anon_sym_STAR_EQ:
						op = Operator_Mult;
						break;
					case anon_sym_SLASH_EQ:
						op = Operator_Div;
						break;
					default:
						fprintf(stderr, "Unimplemented assignment case, op: %d\n", opSymbol);
						assert(false);
						break;
				}
				Stmt* stmt = arenaPushStruct(data->arena, Stmt);
				stmt->kind = Stmt_Assignment;
				stmt->assign.op = op;
				stmt->assign.dest = {
					.kind = Operand_Variable,
					.varName = varName
				};
				stmt->assign.operands[0] = stmt->assign.dest;
				if (op == Operator_Div) {
					stmt->assign.operands[1] = saveToVarIfLiteral(data, rightExpr);
				} else {
					stmt->assign.operands[1] = rightExpr;
				}
				stmt->size = getSizeFromType(getOperandType(data, stmt->assign.dest));
				addStmt(data, stmt);
				assert(resultVar == NULL);
				return stmt->assign.dest;
			}
		} else if (leftSymbol == sym_pointer_expression) {
			if (opSymbol == anon_sym_EQ) {
				// Store.
				left = ts_node_child(left, 1);
				Stmt* stmt = arenaPushStruct(data->arena, Stmt);
				stmt->kind = Stmt_StorePointer;
				stmt->storePtr.dest = visitExpr(data, left);
				stmt->storePtr.value = visitExpr(data, right);
				stmt->size = getSizeFromType(getOperandType(data, stmt->storePtr.dest));
				addStmt(data, stmt);
				return stmt->storePtr.dest;
			} else {
				fprintf(stderr, "Symbol %d is not implemented for pointers on the left\n", opSymbol);
				assert(false);
			}
		} else if (leftSymbol == sym_subscript_expression) {
			if (opSymbol == anon_sym_EQ) {
				// Store in array.
				TSNode argumentNode = ts_node_child_by_field_id(left, field_argument);
				TSNode indexNode = ts_node_child_by_field_id(left, field_index);
				Stmt* stmt = arenaPushStruct(data->arena, Stmt);
				stmt->kind = Stmt_StoreArray;
				stmt->storeArr.base = visitExpr(data, argumentNode);
				stmt->storeArr.index = visitExpr(data, indexNode);
				stmt->storeArr.value = visitExpr(data, right);
				Type* type = getOperandType(data, stmt->storeArr.base);
				if (type != 0) {
					if (type->kind == Type_Array) {
						stmt->size = getSizeFromType(type->array.element);
					} else if (type->kind == Type_Pointer) {
						stmt->size = getSizeFromType(type->pointer.pointee);
					}
				}
				assert(stmt->size != 0);
				addStmt(data, stmt);
				return stmt->storeArr.value; // TODO: Is it fine to return the value here?
			} else {
				fprintf(stderr, "Symbol %d is not implemented for pointers on the left\n", opSymbol);
				assert(false);
			}
		} else {
			fprintf(stderr, "Unhandled case for the left side of an assignment, symbol %d\n", leftSymbol);
			assert(false);
		}
	} else if (nodeSymbol == sym_pointer_expression) {
		TSNode opNode = ts_node_child(node, 0);
		TSSymbol opSymbol = ts_node_symbol(opNode);
		TSNode child = ts_node_child(node, 1);
		if (opSymbol == anon_sym_AMP) {
			// Address-of.
			Operand dest;
			if (resultVar != 0) {
				dest = *resultVar;
			} else {
				dest = nextTemporaryVar(data);
			}
			Stmt* stmt = arenaPushStruct(data->arena, Stmt);
			Type* type;
			if (ts_node_symbol(child) == sym_subscript_expression) {
				TSNode argumentNode = ts_node_child_by_field_id(child, field_argument);
				TSNode indexNode = ts_node_child_by_field_id(child, field_index);
				stmt->kind = Stmt_AddressOfArray;
				stmt->addrArr.dest = dest;
				stmt->addrArr.base = visitExpr(data, argumentNode);
				stmt->addrArr.index = visitExpr(data, indexNode);
				type = getArrayOrPointerElementType(getOperandType(data, stmt->addrArr.base));
			} else {
				stmt->kind = Stmt_AddressOfVariable;
				stmt->addrVar.dest = dest;
				stmt->addrVar.var = visitExpr(data, child);
				stmt->size = 8;
				type = createPointerType(data, getOperandType(data, stmt->addrVar.var));
			}
			if (resultVar == 0) {
				addVarType(data, dest.varName, type);
			}
			addStmt(data, stmt);
			return dest;
		} else if (opSymbol == anon_sym_STAR) {
			// Load.
			Operand value = visitExpr(data, child);
			Operand dest;
			Type* type;
			if (resultVar != 0) {
				dest = *resultVar;
				type = getOperandType(data, *resultVar);
			} else {
				dest = nextTemporaryVar(data);
				if (value.kind == Operand_Variable || value.kind == Operand_TemporaryVar) {
					type = getOperandType(data, value);
					assert(type != 0);
					assert(type->kind == Type_Pointer);
					type = type->pointer.pointee;
				} else {
					assert(false);
				}
				addVarType(data, dest.varName, type);
			}
			Stmt* stmt = arenaPushStruct(data->arena, Stmt);
			stmt->kind = Stmt_Assignment;
			stmt->assign.dest = dest;
			stmt->assign.op = Operator_LoadPointer;
			stmt->assign.operands[0] = value;
			stmt->size = getSizeFromType(type);
			addStmt(data, stmt);
			return dest;
		}
	} else if (nodeSymbol == sym_subscript_expression) {
		TSNode argumentNode = ts_node_child_by_field_id(node, field_argument);
		TSNode indexNode = ts_node_child_by_field_id(node, field_index);
		Stmt* stmt = arenaPushStruct(data->arena, Stmt);
		stmt->kind = Stmt_LoadArray;
		stmt->loadArr.base = visitExpr(data, argumentNode);
		stmt->loadArr.index = visitExpr(data, indexNode);
		Type* type = 0;
		if (resultVar != 0) {
			stmt->loadArr.dest = *resultVar;
			type = getOperandType(data, *resultVar);
		} else {
			stmt->loadArr.dest = nextTemporaryVar(data);
			Type* baseType = getOperandType(data, stmt->loadArr.base);
			if (baseType != 0) {
				if (baseType->kind == Type_Array) {
					type = baseType->array.element;
				} else if (baseType->kind == Type_Pointer) {
					type = baseType->pointer.pointee;
				} else {
					fprintf(stderr, "Incorrect or missing type for load array element\n");
					assert(false);
				}
				addVarType(data, stmt->loadArr.dest.varName, type);
			} else {
				fprintf(stderr, "Incorrect or missing type for load array element\n");
				assert(false);
			}
		}
		stmt->size = getSizeFromType(type);
		addStmt(data, stmt);
		return stmt->loadArr.dest;
	} else if (nodeSymbol == sym_conditional_expression) {
		// if condition is false, jump to elseLabel
		// do thenExpr
		// assign to temporary variable
		// jump to endLabel
		// elseLabel:
		// do elseExpr
		// assign to temporary variable
		// endLabel:
		TSNode condition = ts_node_child_by_field_id(node, field_condition);
		TSNode thenExpr = ts_node_child_by_field_id(node, field_consequence);
		TSNode elseExpr = ts_node_child_by_field_id(node, field_alternative);
		LabelInfo elseLabel = createLabelInfo(data);
		u32 endLabelNum = nextLabelNum(data);
		visitCondition(data, condition, false, NULL, &elseLabel);
		if (resultVar != NULL) {
			visitExpr(data, thenExpr, resultVar);
			addStmt(data, createJump(data, Stmt_Jump, endLabelNum));
			addStmt(data, createLabel(data, elseLabel.labelNum));
			visitExpr(data, elseExpr, resultVar);
			addStmt(data, createLabel(data, endLabelNum));
			return *resultVar;
		} else {
			Operand resultVar = nextTemporaryVar(data);
			addVarType(data, resultVar.varName, createIntType(data));
			Operand thenResult = visitExpr(data, thenExpr, &resultVar);
			addStmt(data, createJump(data, Stmt_Jump, endLabelNum));
			addStmt(data, createLabel(data, elseLabel.labelNum));
			Operand elseResult = visitExpr(data, elseExpr, &resultVar);
			addStmt(data, createLabel(data, endLabelNum));
			return resultVar;
		}
	} else if (nodeSymbol == sym_call_expression) {
		TSNode funcNode = ts_node_child_by_field_id(node, field_function);
		TSNode argsNode = ts_node_child_by_field_id(node, field_arguments);
		Stmt* stmt = arenaPushStruct(data->arena, Stmt);
		stmt->kind = Stmt_Call;
		stmt->call.funcName = stringFromNode(data->arena, data->sourceCodeData, funcNode);
		Type* returnType;
		if (resultVar != 0) {
			stmt->call.dest = *resultVar;
			returnType = getOperandType(data, *resultVar);
		} else {
			stmt->call.dest = nextTemporaryVar(data);
			bool isPointer = false;
			returnType = 0;
			for (FuncDef* func = data->funcDefs.first; func != 0; func = func->next) {
				if (stringEqual(func->signature.name, stmt->call.funcName)) {
					returnType = func->returnType;
				}
			}
			addVarType(data, stmt->call.dest.varName, returnType);
		}
		assert(returnType != 0);
		stmt->size = getSizeFromType(returnType);
		for (int i = 0; i < ts_node_named_child_count(argsNode); i++) {
			TSNode argNode = ts_node_named_child(argsNode, i);
			CallArg* arg = arenaPushStruct(data->arena, CallArg);
			arg->arg = visitExpr(data, argNode);
			push(&stmt->call.args, arg);
			stmt->call.argCount++;
		}
		addStmt(data, stmt);
		return stmt->call.dest;
	}
	fprintf(stderr, "Unimplemented expression case, symbol: %d\n", nodeSymbol);
	assert(false);
	return createIntLiteral(11223344);
}

void visitStmt(VisitData* data, TSNode node) {
	TSSymbol symbol = ts_node_symbol(node);
	if (symbol == sym_return_statement) {
		// handle return.
		assert(ts_node_named_child_count(node) == 1);
		TSNode exprNode = ts_node_named_child(node, 0);
		Operand expr = visitExpr(data, exprNode);
		Stmt* stmt = arenaPushStruct(data->arena, Stmt);
		stmt->kind = Stmt_Return;
		stmt->ret.operand = expr;
		stmt->size = getSizeFromType(getOperandType(data, expr));
		addStmt(data, stmt);
	} else if (symbol == sym_break_statement) {
		if (data->loopLabels.top != NULL) {
			u32 labelNum = data->loopLabels.top->endLabelNum;
			addStmt(data, createJump(data, Stmt_Jump, labelNum));
		} else {
			fprintf(stderr, "Break statement outside of loop.\n");
			assert(false);
		}
	} else if (symbol == sym_continue_statement) {
		if (data->loopLabels.top != NULL) {
			u32 labelNum = data->loopLabels.top->beginLabelNum;
			addStmt(data, createJump(data, Stmt_Jump, labelNum));
		} else {
			fprintf(stderr, "Continue statement outside of loop.\n");
			assert(false);
		}
	} else if (symbol == sym_expression_statement) {
		TSNode exprNode = ts_node_named_child(node, 0);
		visitExpr(data, exprNode);
	} else if (symbol == sym_compound_statement) {
		for (u32 i = 0; i < ts_node_named_child_count(node); i++) {
			TSNode child = ts_node_named_child(node, i);
			visitStmt(data, child);
		}
	} else if (symbol == sym_declaration) {
		TSNode child = ts_node_named_child(node, 1);
		bool isPointer = false;
		TSNode initNode;
		bool initNodeAvailable = false;
		String name = stringLit("");
		TSNode typeNode = ts_node_child_by_field_id(node, field_type);
		Type* type = tryCreateBasicTypeFromNode(data, typeNode);
		if (type == 0) {
			fprintf(stderr, "Unsupported type for variable: %s\n", stringFromNode(data->arena, data->sourceCodeData, typeNode).data);
			assert(false);
		}
		while (true) {
			TSSymbol symbol = ts_node_symbol(child);
			if (ts_node_is_null(child)) {
				fprintf(stderr, "Node is unexpectedly null for init\n");
				assert(false);
				break;
			} else if (symbol == sym_identifier) {
				// This is a simple variable declaration without initialization.
				name = stringFromNode(data->arena, data->sourceCodeData, child);
				addDeclaredVar(data, name, isPointer, type);
				break;
			} else if (symbol == sym_init_declarator) {
				// This is a variable declaration with initialization.
				initNode = ts_node_named_child(child, 1);
				initNodeAvailable = true;
				child = ts_node_named_child(child, 0);
			} else if (symbol == sym_pointer_declarator) {
				// This is a pointer. Save this information and go to the child.
				isPointer = true;
				child = ts_node_named_child(child, 0);
				type = createPointerType(data, type);
			} else if (symbol == sym_array_declarator) {
				TSNode sizeNode = ts_node_child_by_field_id(child, field_size);
				child = ts_node_child_by_field_id(child, field_declarator);
				Type* arrayType = arenaPushStruct(data->arena, Type);
				arrayType->kind = Type_Array;
				arrayType->array.element = type;
				if (!ts_node_is_null(sizeNode)) {
					i32 size = parseIntLiteral(data, sizeNode);
					arrayType->array.size = size;
					arrayType->array.sizeKnown = true;
				} else {
					arrayType->array.sizeKnown = false;
				}
				type = arrayType;
			} else {
				fprintf(stderr, "Unhandled declarator case, symbol %d\n", symbol);
				assert(false);
				break;
			}
		}
		if (initNodeAvailable) {
			assert(name.size > 0);
			Operand dest = {
				.kind = Operand_Variable,
				.varName = name,
			};
			if (ts_node_symbol(initNode) == sym_initializer_list) {
				assert(type != 0);
				if (type->kind == Type_Array) {
					u32 initElementCount = 0;
					for (u32 childIndex = 0; childIndex < ts_node_named_child_count(initNode); childIndex++) {
						if (type->array.sizeKnown && childIndex >= type->array.size) {
							break;
						}
						TSNode initChild = ts_node_named_child(initNode, childIndex);
						Operand value = visitExpr(data, initChild);
						Stmt* stmt = createStoreArray(data, dest, createIntLiteral(initElementCount), value);
						addStmt(data, stmt);
						initElementCount++;
					}
					if (type->array.sizeKnown && initElementCount < type->array.size) {
						for (u32 remainingIndex = initElementCount; remainingIndex < type->array.size; remainingIndex++) {
							Stmt* stmt = createStoreArray(data, dest, createIntLiteral(remainingIndex), createIntLiteral(0));
							addStmt(data, stmt);
						}
					} else if (!type->array.sizeKnown) {
						type->array.sizeKnown = true;
						type->array.size = initElementCount;
					}
				}
			} else {
				visitExpr(data, initNode, &dest);
			}
		}
	} else if (symbol == sym_if_statement) {
		TSNode condNode = ts_node_child_by_field_id(node, field_condition);
		TSNode thenBody = ts_node_child_by_field_id(node, field_consequence);
		TSNode elseNode = ts_node_child_by_field_id(node, field_alternative);

		if (ts_node_is_null(elseNode)) {
			// Simple if without else:
			// cmp operand, 0
			// je endLabel
			// do if body
			// endLabel:
			LabelInfo thenLabel = createLabelInfo(data);
			LabelInfo endLabel = createLabelInfo(data);
			visitCondition(data, condNode, false, &thenLabel, &endLabel);
			if (thenLabel.used) {
				addStmt(data, createLabel(data, thenLabel.labelNum));
			}
			visitStmt(data, thenBody);
			addStmt(data, createLabel(data, endLabel.labelNum));
		} else {
			// If-else:
			// cmp operand, 0
			// je elseLabel
			// do if body
			// jmp endLabel
			// elseLabel:
			// else statements
			// endLabel:
			LabelInfo thenLabel = createLabelInfo(data);
			LabelInfo elseLabel = createLabelInfo(data);
			u32 endLabelNum = nextLabelNum(data);

			visitCondition(data, condNode, false, &thenLabel, &elseLabel);
			if (thenLabel.used) {
				addStmt(data, createLabel(data, thenLabel.labelNum));
			}

			visitStmt(data, thenBody);
			addStmt(data, createJump(data, Stmt_Jump, endLabelNum));

			addStmt(data, createLabel(data, elseLabel.labelNum));
			TSNode elseBody = ts_node_named_child(elseNode, 0);
			visitStmt(data, elseBody);
			addStmt(data, createLabel(data, endLabelNum));
		}
	} else if (symbol == sym_while_statement) {
		// loopBegin:
		// evaluate condition
		// if condition is false, jump to loopEnd
		// do body
		// jump to loopBegin
		// loopEnd:
		TSNode condNode = ts_node_child_by_field_id(node, field_condition);
		TSNode body = ts_node_child_by_field_id(node, field_body);
		LabelInfo loopBeginLabel = createLabelInfo(data);
		LabelInfo loopEndLabel = createLabelInfo(data);
		pushLoopLabels(data, loopBeginLabel.labelNum, loopEndLabel.labelNum);
		addStmt(data, createLabel(data, loopBeginLabel.labelNum));
		visitCondition(data, condNode, false, &loopBeginLabel, &loopEndLabel);
		visitStmt(data, body);
		addStmt(data, createJump(data, Stmt_Jump, loopBeginLabel.labelNum));
		addStmt(data, createLabel(data, loopEndLabel.labelNum));
		popLoopLabels(data);
	} else if (symbol == sym_for_statement) {
		// evaluate init
		// loopBegin:
		// evaluate condition
		// if false jump to loopEnd
		// do body
		// evaluate increment
		// jump to loopBegin
		// loopEnd:
		TSNode initializer = ts_node_child_by_field_id(node, field_initializer);
		TSNode condition = ts_node_child_by_field_id(node, field_condition);
		TSNode update = ts_node_child_by_field_id(node, field_update);
		TSNode body = ts_node_child_by_field_id(node, field_body);
		LabelInfo loopBeginLabel = createLabelInfo(data);
		LabelInfo loopEndLabel = createLabelInfo(data);
		if (!ts_node_is_null(initializer)) {
			visitStmt(data, initializer);
		}
		pushLoopLabels(data, loopBeginLabel.labelNum, loopEndLabel.labelNum);
		addStmt(data, createLabel(data, loopBeginLabel.labelNum));
		visitCondition(data, condition, false, &loopBeginLabel, &loopEndLabel);
		visitStmt(data, body);
		if (!ts_node_is_null(update)) {
			visitExpr(data, update);
		}
		addStmt(data, createJump(data, Stmt_Jump, loopBeginLabel.labelNum));
		addStmt(data, createLabel(data, loopEndLabel.labelNum));
	} else if (symbol == sym_do_statement) {
		// loopBegin:
		// do body
		// evaluate condition
		// if condition is true, jump to loopBegin
		// loopEnd:
		TSNode body = ts_node_child_by_field_id(node, field_body);
		TSNode condNode = ts_node_child_by_field_id(node, field_condition);
		LabelInfo loopBeginLabel = createLabelInfo(data);
		LabelInfo loopEndLabel = createLabelInfo(data);
		pushLoopLabels(data, loopBeginLabel.labelNum, loopEndLabel.labelNum);
		addStmt(data, createLabel(data, loopBeginLabel.labelNum));
		visitStmt(data, body);
		visitCondition(data, condNode, true, &loopBeginLabel, &loopEndLabel);
		addStmt(data, createLabel(data, loopEndLabel.labelNum));
		popLoopLabels(data);
	} else {
		fprintf(stderr, "Unimplemented statement case, symbol: %d\n", symbol);
		assert(false);
	}
}

void visitBody(VisitData* data, TSNode node) {
	for (u32 i = 0; i < ts_node_named_child_count(node); i++) {
		TSNode stmtNode = ts_node_named_child(node, i);
		if (ts_node_symbol(stmtNode) != sym_comment) {
			visitStmt(data, stmtNode);
		}
	}
}

void visitFunc(VisitData* data, TSNode node) {
	TSNode declarator = ts_node_child_by_field_id(node, field_declarator);
	bool returnsPointer = false;
	TSNode typeNode = ts_node_child_by_field_id(node, field_type);
	Type* returnType = tryCreateBasicTypeFromNode(data, typeNode);
	if (returnType == 0) {
		fprintf(stderr, "Unsupported return type for function %s\n", stringFromNode(data->arena, data->sourceCodeData, typeNode).data);
		assert(false);
	}
	while (ts_node_symbol(declarator) != sym_function_declarator) {
		if (ts_node_symbol(declarator) == sym_pointer_declarator) {
			returnsPointer = true;
			declarator = ts_node_named_child(declarator, 0);
			returnType = createPointerType(data, returnType);
		} else {
			fprintf(stderr, "Unexpected symbol for the return type of function: %d\n", ts_node_symbol(declarator));
			assert(false);
		}
	}
	TSNode nameNode = ts_node_child_by_field_id(declarator, field_declarator);
	TSNode parameters = ts_node_child_by_field_id(declarator, field_parameters);
	TSNode bodyNode = ts_node_child_by_field_id(node, field_body);

	if (ts_node_is_null(bodyNode)) {
		// TODO: Add support for function declarations.
		return;
	}

	FuncDef* funcDef = arenaPushStruct(data->arena, FuncDef);
	funcDef->varTypeMap = hashmapCreate(data->arena, 4096);
	String name = stringFromNode(data->arena, data->sourceCodeData, nameNode);
	funcDef->signature.name = name;
	funcDef->returnType = returnType;
	data->currFunc = funcDef;
	push(&data->funcDefs, funcDef);

	for (int i = 0; i < ts_node_named_child_count(parameters); i++) {
		TSNode paramNode = ts_node_named_child(parameters, i);
		TSNode paramTypeNode = ts_node_child_by_field_id(paramNode, field_type);
		TSNode paramDeclarator = ts_node_child_by_field_id(paramNode, field_declarator);
		bool isPointer = false;
		Type* paramType = tryCreateBasicTypeFromNode(data, paramTypeNode);
		if (paramType == 0) {
			fprintf(stderr, "Unsupported type for parameter: %s\n", stringFromNode(data->arena, data->sourceCodeData, paramTypeNode).data);
			assert(false);
		}
		while (ts_node_symbol(paramDeclarator) != sym_identifier) {
			assert(!ts_node_is_null(paramDeclarator));
			if (!isPointer && ts_node_symbol(paramDeclarator) == sym_pointer_declarator) {
				isPointer = true;
			}
			if (ts_node_symbol(paramDeclarator) == sym_pointer_declarator) {
				paramType = createPointerType(data, paramType);
			}
			
			paramDeclarator = ts_node_child_by_field_id(paramDeclarator, field_declarator);
		}
		Param* param = arenaPushStruct(data->arena, Param);
		param->name = stringFromNode(data->arena, data->sourceCodeData, paramDeclarator);
		push(&funcDef->signature.params, param);
		addVarType(data, param->name, paramType);
	}

	funcDef->body.funcEndLabelNum = nextLabelNum(data);
	visitBody(data, bodyNode);
}

void visitRoot(VisitData* data, TSNode node) {
	for (int i = 0; i < ts_node_named_child_count(node); i++) {
		TSNode child = ts_node_named_child(node, i);
		if (ts_node_symbol(child) == sym_function_definition) {
			visitFunc(data, child);
		}
	}
}

void findAndExecuteClang(Arena* arena, char* asmFile, char* outputFile) {
	DWORD size = GetEnvironmentVariableA("PATH", NULL, 0) + 1;
	TemproraryMemory temporary = beginTemporaryMemory(arena);
	char* pathVar = arenaPushArray(arena, char, (u64)size);
	if (GetEnvironmentVariableA("PATH", pathVar, size)) {
		char* possiblePath = arenaPushArray(arena, char, MAX_PATH);
		const char* clangExe = "\\clang.exe";
		u64 clangExeLen = strlen(clangExe);
		while (true) {
			memset(possiblePath, 0, MAX_PATH);
			char* semicolon = strchr(pathVar, ';');
			u64 offset = 0;
			if (semicolon == NULL) {
				offset = strlen(pathVar);
			} else {
				offset = semicolon - pathVar;
			}
			copyString(pathVar, possiblePath, offset);
			copyString(clangExe, possiblePath + offset, clangExeLen);
			if (fileExists(possiblePath)) {
				char* fullCmd = formatString(arena, "%s %s -o %s", possiblePath, asmFile, outputFile);
				//printf("Full command is: %s\n", fullCmd);
				STARTUPINFOA startupInfo = {};
				startupInfo.cb = sizeof(startupInfo);
				PROCESS_INFORMATION procInfo = {};
				BOOL r = CreateProcessA(
					NULL,
					fullCmd,
					NULL,
					NULL,
					FALSE,
					NORMAL_PRIORITY_CLASS,
					NULL,
					NULL,
					&startupInfo,
					&procInfo
				);

				if (r) {
					//printf("Process ID: %lu\n", procInfo.dwProcessId);
					WaitForSingleObject(procInfo.hProcess, 100000);
				} else {
					//printf("Failed to create a process %lu\n", GetLastError());
				}
				break;
			}
			pathVar = semicolon + 1;
		}
	}
	endTemporaryMemory(temporary);
}

enum VarSlotKind {
	VarSlot_RegParam,
	VarSlot_StackParam,
	VarSlot_Local,
};

struct VarSlot {
	VarSlot* next;
	Type* type;
	Operand var;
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

u32 align(u32 value, u32 alignment) {
	u32 m1 = alignment - 1;
	u32 result = (value + m1) & ~m1;
	return result;
}

bool isVarOperand(Operand operand) {
	return operand.kind == Operand_Variable
		|| operand.kind == Operand_TemporaryVar;
}

bool equal(Operand operand1, Operand operand2) {
	if (operand1.kind == operand2.kind) {
		if (isVarOperand(operand1) && stringEqual(operand1.varName, operand2.varName)) {
			return true;
		} else if (operand1.intValue == operand2.intValue) {
			return true;
		}
	}
	return false;
}

void dumpVarsMap(VarSlots varSlots) {
	TemproraryMemory temp = beginScratchArena();
	Hashmap* map = &varSlots.varsMap;
	for (u64 i = 0; i < map->cap; i++) {
		HashmapBucket* bucket = map->buckets + i;
		for (HashmapNode* node = bucket->first; node != 0; node = node->next) {
			String key = node->pair.key;
			VarSlot* slot = (VarSlot*)node->pair.value;
			char* str = stringToCString(temp.arena, key);
			printf("Variable: %s\n", str);
		}
	}
	endScratchArena(temp);
}

struct SizeAlignment {
	u32 size;
	u32 alignment;
};

SizeAlignment getSizeAndAlignmentForType(Type* type) {
	SizeAlignment sizeAlign;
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
		SizeAlignment elementSizeAlign = getSizeAndAlignmentForType(type->array.element);
		sizeAlign.size = elementSizeAlign.size * type->array.size;
		sizeAlign.alignment = elementSizeAlign.alignment;
	} else {
		assert(type->kind == Type_Pointer);
		sizeAlign.size = 8;
		sizeAlign.alignment = 8;
	}
	return sizeAlign;
}

void addSlot(Arena* arena, FuncDef* func, VarSlots* slots, Operand var, VarSlotKind kind) {
	assert(var.kind == Operand_Variable || var.kind == Operand_TemporaryVar);
	VarSlot* slot = arenaPushStruct(arena, VarSlot);
	slot->kind = kind;
	slot->var = var;
	KeyValuePair* pair = hashmapSearch(&func->varTypeMap, var.varName);
	if (pair != 0) {
		Type* type = (Type*)pair->value;
		assert(type != 0);
		SizeAlignment sizeAlign = getSizeAndAlignmentForType(type);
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

Operand* tryGetAssignedOperand(Stmt* stmt) {
	Operand* result;
	switch (stmt->kind) {
	case Stmt_Assignment:
		result = &stmt->assign.dest;
		break;
	case Stmt_Call:
		result = &stmt->call.dest;
		break;
	case Stmt_LoadArray:
		result = &stmt->loadArr.dest;
		break;
	case Stmt_ConvertType:
		result = &stmt->convert.dest;
		break;
	case Stmt_AddressOfVariable:
		result = &stmt->addrVar.dest;
		break;
	case Stmt_AddressOfArray:
		result = &stmt->addrArr.dest;
		break;
	default:
		result = 0;
		break;
	}
	return result;
}

// For, we use a linked list for var -> index mapping.
VarSlots assignVarsToSlots(Arena* arena, FuncDef* func) {
	VarSlots result = {};
	result.varsMap = hashmapCreate(arena, 4096);
	u32 index = 0;
	u32 paramsCount = 0;
	// We add only the first four parameters to the stack, others should be already there.
	for (Param* param = func->signature.params.first; param != NULL; param = param->next) {
		Operand operand = {
			.kind = Operand_Variable,
			.varName = param->name,
		};
		VarSlotKind kind = (paramsCount < 4) ? VarSlot_RegParam : VarSlot_StackParam;
		addSlot(arena, func, &result, operand, kind);
		paramsCount++;
	}
	for (DeclaredVar* var = func->declearedVars.first; var != NULL; var = var->next) {
		Operand operand = {
			.kind = Operand_Variable,
			.varName = var->name
		};
		addSlot(arena, func, &result, operand, VarSlot_Local);
	}
	for (Stmt* stmt = func->body.stmts.first; stmt != NULL; stmt = stmt->next) {
		Operand* dest = tryGetAssignedOperand(stmt);
		if (dest != 0 && isVarOperand(*dest)) {
			addSlot(arena, func, &result, *dest, VarSlot_Local);
		}
	}
	return result;
}

void printVar(Operand var) {
	TemproraryMemory temp = beginScratchArena();
	if (isVarOperand(var)) {
		TemproraryMemory temp = beginScratchArena();
		char* varName = stringToCString(temp.arena, var.varName);
		const char* type = (var.kind == Operand_Variable) ? "Named" : "Temp";
		printf("%s variable: %s\n", type, varName);
		endScratchArena(temp);
	} else {
		printf("Not a variable\n");
	}
}

struct SizeAndOffset {
	u32 size;
	u32 offset;
};

u32 getRspOffsetForVar(VarSlots varSlots, VarSlot* slot) {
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

SizeAndOffset getRspOffsetAndSizeForVar(VarSlots varSlots, VarSlot* slot) {
	SizeAndOffset result;
	result.offset = getRspOffsetForVar(varSlots, slot);
	result.size = slot->size;
	return result;
}

SizeAndOffset getRspOffsetAndSizeForVar(VarSlots varSlots, Operand var, bool arrayAsPointer) {
	assert(var.kind == Operand_Variable || var.kind == Operand_TemporaryVar);
	SizeAndOffset result = {};
	KeyValuePair* pair = hashmapSearch(&varSlots.varsMap, var.varName);
	if (pair != 0) {
		VarSlot* slot = (VarSlot*)pair->value;
		if (slot->kind == VarSlot_StackParam) {
			// byteInFrame gives the offset to the return address.
			// 5 = (1 for return address) + (4 for register parameter slots)
			result.offset = varSlots.bytesInFrame + (slot->index + 5) * 8;
		} else {
			result.offset = varSlots.bytesInFrame - slot->offset;
		}
		if (arrayAsPointer && slot->type->kind == Type_Array) {
			result.size = getSizeFromType(slot->type->array.element);
		} else {
			result.size = slot->size;
		}
	} else {
		printf("==========================\n");
		printf("Failed to find a variable:\n");
		printVar(var);
		printf("List:\n");
		dumpVarsMap(varSlots);
		printf("==========================\n");
		assert(false); // Var has not been found
	}
	return result;
}

u32 getRspOffsetForVar(VarSlots varSlots, Operand var, bool arrayAsPointer) {
	assert(var.kind == Operand_Variable || var.kind == Operand_TemporaryVar);
	u32 result = 0;
	KeyValuePair* pair = hashmapSearch(&varSlots.varsMap, var.varName);
	if (pair != 0) {
		VarSlot* slot = (VarSlot*)pair->value;
		if (slot->kind == VarSlot_StackParam) {
			// byteInFrame gives the offset to the return address.
			// 5 = (1 for return address) + (4 for register parameter slots)
			result = varSlots.bytesInFrame + (slot->index + 5) * 8;
		} else {
			result = varSlots.bytesInFrame - slot->offset;
		}
	} else {
		printf("==========================\n");
		printf("Failed to find a variable:\n");
		printVar(var);
		printf("List:\n");
		dumpVarsMap(varSlots);
		printf("==========================\n");
		assert(false); // Var has not been found
	}
	return result;
}

char* getRegString(Reg reg) {
	switch (reg) {
		case Reg_Rax:
			return "rax";
		case Reg_Eax:
			return "eax";
		case Reg_Al:
			return "al";
		case Reg_Rcx:
			return "rcx";
		case Reg_Ecx:
			return "ecx";
		case Reg_Cl:
			return "cl";
		case Reg_Rdx:
			return "rdx";
		case Reg_Edx:
			return "edx";
		case Reg_Dl:
			return "dl";
		case Reg_R8:
			return "r8";
		case Reg_R8d:
			return "r8d";
		case Reg_R8b:
			return "r8b";
		case Reg_R9:
			return "r9";
		case Reg_R9d:
			return "r9d";
		case Reg_R9b:
			return "r9b";
		default:
			fprintf(stderr, "Cannot get string for reg %d\n", reg);
			assert(false);
			return "wrongReg";
	}
}

char* getWordStringFromSize(u64 size) {
	if (size == 8) {
		return "qword";
	} else if (size == 4) {
		return "dword";
	} else if (size == 1) {
		return "byte";
	} else {
		fprintf(stderr, "Cannot get word string for size %llu\n", size);
		assert(false);
		return "dword";
	}
}

void writeOperand(FILE* out, Operand operand, VarSlots varSlots, bool newLine) {
	if (operand.kind == Operand_IntLiteral) {
		fprintf(out, "%d", operand.intValue);
	} else if (operand.kind == Operand_Reg) {
		fprintf(out, "%s", getRegString(operand.reg));
	} else {
		assert(operand.kind == Operand_Variable || operand.kind == Operand_TemporaryVar);
		KeyValuePair* pair = hashmapSearch(&varSlots.varsMap, operand.varName);
		if (pair != 0) {
			VarSlot* slot = (VarSlot*)pair->value;
			assert(slot != 0);
			char* wordStr = getWordStringFromSize(slot->size);
			u32 offset = getRspOffsetForVar(varSlots, slot);
			fprintf(out, "%s ptr [rsp + %u]", wordStr, offset);
		} else {
			printf("==========================\n");
			printf("Failed to find a variable:\n");
			printVar(operand);
			printf("List:\n");
			dumpVarsMap(varSlots);
			printf("==========================\n");
			assert(false); // Var has not been found
		}
	}
	if (newLine) {
		fprintf(out, "\n");
	}
}

void writeInstruction2Operands(FILE* out, VarSlots varSlots, const char* inst, Operand operand1, Operand operand2) {
	fprintf(out, "\t%s\t", inst);
	writeOperand(out, operand1, varSlots, false);
	fprintf(out, ", ");
	writeOperand(out, operand2, varSlots, true);
}

void writeInstruction2Operands(FILE* out, VarSlots varSlots, const char* inst, Operand operand1, Reg reg) {
	Operand operand2 = {
		.kind = Operand_Reg,
		.reg = reg,
	};
	writeInstruction2Operands(out, varSlots, inst, operand1, operand2);
}

void writeInstruction2Operands(FILE* out, VarSlots varSlots, const char* inst, Reg reg, Operand operand2) {
	Operand operand1 = {
		.kind = Operand_Reg,
		.reg = reg,
	};
	writeInstruction2Operands(out, varSlots, inst, operand1, operand2);
}

void writeInstruction2Operands(FILE* out, VarSlots varSlots, const char* inst, Reg reg1, Reg reg2) {
	Operand operand1 = {
		.kind = Operand_Reg,
		.reg = reg1,
	};
	Operand operand2 = {
		.kind = Operand_Reg,
		.reg = reg2,
	};
	writeInstruction2Operands(out, varSlots, inst, operand1, operand2);
}

const char* getJumpInstIfPossible(StmtKind kind) {
	switch (kind) {
		case Stmt_Jump:
			return "jmp";
		case Stmt_JumpEq:
			return "je";
		case Stmt_JumpNotEq:
			return "jne";
		case Stmt_JumpLess:
			return "jl";
		case Stmt_JumpLessEq:
			return "jle";
		case Stmt_JumpGreater:
			return "jg";
		case Stmt_JumpGreaterEq:
			return "jge";
		default:
			return NULL;
	}
}

const char* getSetFlagInstForComparison(Operator op) {
	switch (op) {
		case Operator_Equal:
			return "sete";
		case Operator_NotEqual:
			return "setne";
		case Operator_Less:
			return "setl";
		case Operator_LessEqual:
			return "setle";
		case Operator_Greater:
			return "setg";
		case Operator_GreaterEqual:
			return "setge";
		default:
			fprintf(stderr, "Cannot find comparison instruction for op %d\n", op);
			assert(false);
			return "invlidInstru";
	}
}

Reg lowerRegSizeIfNeeded(u32 size, Reg regq) {
	Reg result = regq;
	if (size == 1) {
		if (regq == Reg_Rcx) {
			result = Reg_Cl;
		} else if (regq == Reg_Rdx) {
			result = Reg_Dl;
		} else if (regq == Reg_Rax) {
			result = Reg_Al;
		} else if (regq == Reg_R8) {
			result = Reg_R8b;
		} else if (regq == Reg_R9) {
			result = Reg_R9b;
		}
	} else if (size == 4) {
		if (regq == Reg_Rcx) {
			result = Reg_Ecx;
		} else if (regq == Reg_Rdx) {
			result = Reg_Edx;
		} else if (regq == Reg_Rax) {
			result = Reg_Eax;
		} else if (regq == Reg_R8) {
			result = Reg_R8d;
		} else if (regq == Reg_R9) {
			result = Reg_R9d;
		}
	}
	return result;
}

void moveParamToSlot(FILE* out, VarSlots varSlots, Param* param, Reg reg) {
	Operand operand = {
		.kind = Operand_Variable,
		.varName = param->name,
	};
	SizeAndOffset sizeOff = getRspOffsetAndSizeForVar(varSlots, operand, true);
	reg = lowerRegSizeIfNeeded(sizeOff.size, reg);
	writeInstruction2Operands(out, varSlots, "mov", operand, reg);
}

void passRegArgument(FILE* out, VarSlots varSlots, Reg reg, CallArg* arg) {
	u32 argSize;
	if (arg->arg.kind == Operand_IntLiteral) {
		argSize = 4;
		reg = lowerRegSizeIfNeeded(argSize, reg);
		writeInstruction2Operands(out, varSlots, "mov", reg, arg->arg);
	} else {
		KeyValuePair* pair = hashmapSearch(&varSlots.varsMap, arg->arg.varName);
		if (pair != 0) {
			VarSlot* slot = (VarSlot*)pair->value;
			u32 offset = getRspOffsetForVar(varSlots, slot);
			if (slot->type->kind == Type_Array) {
				fprintf(out, "\tlea\t%s, qword ptr [rsp + %u]\n", getRegString(reg), offset);
			} else {
				u32 argSize = slot->size;
				reg = lowerRegSizeIfNeeded(argSize, reg);
				fprintf(out, "\tmov\t%s, %s ptr [rsp + %u]\n",
				  getRegString(reg), getWordStringFromSize(argSize), offset);
			}
		} else {
			fprintf(stderr, "Cannot find slot for variable\n");
			assert(false);
		}
	}
}

void passStackArgument(FILE* out, VarSlots varSlots, CallArg* arg, u32 slotIndex) {
	if (isVarOperand(arg->arg)) {
		KeyValuePair* pair = hashmapSearch(&varSlots.varsMap, arg->arg.varName);
		if (pair != 0) {
			VarSlot* slot = (VarSlot*)pair->value;
			u32 offset = getRspOffsetForVar(varSlots, slot);
			u32 argSize;
			const char* wordStr;
			const char* raxStr;
			if (slot->type->kind == Type_Array) {
				argSize = 8;
				wordStr = getWordStringFromSize(argSize);
				raxStr = getRegString(Reg_Rax);
				fprintf(out, "\tlea\t%s, qword ptr [rsp + %u]\n", raxStr, offset);
			} else {
				argSize = slot->size;
				wordStr = getWordStringFromSize(argSize);
				raxStr = getRegString(lowerRegSizeIfNeeded(argSize, Reg_Rax));
				fprintf(out, "\tmov\t%s, %s ptr [rsp + %u]\n",
				  raxStr, wordStr, offset);
			}
			fprintf(out, "\tmov\t%s ptr [rsp + %d], %s\n", wordStr, slotIndex * 8, raxStr);
		} else {
			fprintf(stderr, "Cannot find slot for variable\n");
			assert(false);
		}
	} else {
		fprintf(out, "\tmov\tdword ptr [rsp + %d], ", slotIndex * 8);
		writeOperand(out, arg->arg, varSlots, true);
	}
}

void writeAddOrSubAddress(FILE* out, VarSlots varSlots, const char* opStr, 
						  Type* type, Operand dest, Operand base, Operand index) {
	if (isVarOperand(index)) {
		writeInstruction2Operands(out, varSlots, "movsxd", Reg_Rcx, index);
	} else {
		writeInstruction2Operands(out, varSlots, "mov", Reg_Rcx, index);
	}
	if (type->kind == Type_Pointer) {
		writeInstruction2Operands(out, varSlots, "mov", Reg_Rax, base);
		u32 pointeeSize = getSizeFromType(type->pointer.pointee);
		fprintf(out, "\timul\trcx, rcx, %u\n", pointeeSize);
		fprintf(out, "\t%s\trax, rcx\n", opStr);
	} else {
		assert(type->kind == Type_Array);
		u32 offset = getRspOffsetForVar(varSlots, base, true);
		u32 elementSize = getSizeFromType(type->array.element);
		fprintf(out, "\tlea\trax, qword ptr [rsp + %u]\n", offset);
		fprintf(out, "\timul\trcx, rcx, %u\n", elementSize);
		fprintf(out, "\t%s\trax, rcx\n", opStr);
	}
	writeInstruction2Operands(out, varSlots, "mov", dest, Reg_Rax);
}

VarSlot* getVarSlot(VarSlots varSlots, Operand var) {
	assert(isVarOperand(var));
	KeyValuePair* pair = hashmapSearch(&varSlots.varsMap, var.varName);
	VarSlot* result = 0;
	if (pair != 0) {
		result = (VarSlot*)pair->value;
	}
	return result;
}

void writeFuncBody(Arena* arena, FILE* out, FuncDef* func) {
	TemproraryMemory temp = beginTemporaryMemory(arena);
	bool funcCalled = false;
	u32 maxArgs = 0;
	for (Stmt* stmt = func->body.stmts.first; stmt != NULL; stmt = stmt->next) {
		if (stmt->kind == Stmt_Call) {
			funcCalled = true;
			if (maxArgs < stmt->call.argCount) {
				maxArgs = stmt->call.argCount;
			}
		}
	}

	VarSlots varSlots = assignVarsToSlots(arena, func);
	if (funcCalled) {
		varSlots.bytesInFrame = 4 * 8; // Register parameters for callee.
	} else {
		varSlots.bytesInFrame = 0;
	}
	if (maxArgs > 4) {
		varSlots.bytesInFrame += (maxArgs - 4) * 8;
	}
	varSlots.bytesInFrame += align(varSlots.lastOffset, 8);
	
	fprintf(out, "\tsub\trsp, %d\n", varSlots.bytesInFrame);
	// Move parameters to slots.
	//		5th+ 	4th 	3rd 	2nd 	1st
	//		stack 	R9		R8		RDX 	RCX
	Param* param = func->signature.params.first;
	if (param != NULL) {
		moveParamToSlot(out, varSlots, param, Reg_Rcx);
		param = param->next;
		if (param != NULL) {
			moveParamToSlot(out, varSlots, param, Reg_Rdx);
			param = param->next;
			if (param != NULL) {
				moveParamToSlot(out, varSlots, param, Reg_R8);
				param = param->next;
				if (param != NULL) {
					moveParamToSlot(out, varSlots, param, Reg_R9);
					param = param->next;
				}
			}
		}
	}
	for (Stmt* stmt = func->body.stmts.first; stmt != NULL; stmt = stmt->next) {
		if (stmt->kind == Stmt_Assignment) {
			if (stmt->assign.op == Operator_Assignment) {
				if (isVarOperand(stmt->assign.operands[0])) {
					KeyValuePair* pair = hashmapSearch(&varSlots.varsMap, stmt->assign.operands[0].varName);
					assert(pair != 0);
					VarSlot* rightSlot = (VarSlot*)pair->value;
					u32 offset = getRspOffsetForVar(varSlots, rightSlot);
					if (rightSlot->type->kind == Type_Array) {
						fprintf(out, "\tlea\trax, qword ptr [rsp + %u]\n", offset);
						writeInstruction2Operands(out, varSlots, "mov", stmt->assign.dest, Reg_Rax);
					} else {
						Reg reg = lowerRegSizeIfNeeded(stmt->size, Reg_Rax);
						writeInstruction2Operands(out, varSlots, "mov", reg, stmt->assign.operands[0]);
						writeInstruction2Operands(out, varSlots, "mov", stmt->assign.dest, reg);
					}
				} else {
					writeInstruction2Operands(out, varSlots, "mov", stmt->assign.dest, stmt->assign.operands[0]);
				}
			} else if (stmt->assign.op == Operator_Div) {
				fprintf(out, "\tmov\teax, ");
				writeOperand(out, stmt->assign.operands[0], varSlots, true);
				fprintf(out, "\tcdq\n");
				fprintf(out, "\tidiv\t");
				writeOperand(out, stmt->assign.operands[1], varSlots, true);
				writeInstruction2Operands(out, varSlots, "mov", stmt->assign.dest, Reg_Eax);
			} else if (stmt->assign.op == Operator_Negate) {
				fprintf(out, "\txor\teax, eax\n");
				fprintf(out, "\tsub\teax, ");
				writeOperand(out, stmt->assign.operands[0], varSlots, true);
				writeInstruction2Operands(out, varSlots, "mov", stmt->assign.dest, Reg_Eax);
			} else if (stmt->assign.op == Operator_LogicalNot) {
				assert(stmt->assign.operands[0].kind != Operand_IntLiteral);
				fprintf(out, "\tcmp\t");
				writeOperand(out, stmt->assign.operands[0], varSlots, false);
				fprintf(out, ", 0\n");
				fprintf(out, "\tsetne\tal\n");
				fprintf(out, "\txor\tal, -1\n");
				fprintf(out, "\tand\tal, 1\n");
				fprintf(out, "\tmovzx\teax, al\n");
				writeInstruction2Operands(out, varSlots, "mov", stmt->assign.dest, Reg_Eax);
			} else if (isComparisonOp(stmt->assign.op)) {
				const char* reg = getRegString(lowerRegSizeIfNeeded(stmt->size, Reg_Rax));
				fprintf(out, "\tmov\t%s, ", reg);
				writeOperand(out, stmt->assign.operands[0], varSlots, true);
				fprintf(out, "\tcmp\t%s, ", reg);
				writeOperand(out, stmt->assign.operands[1], varSlots, true);
				const char* inst = getSetFlagInstForComparison(stmt->assign.op);
				fprintf(out, "\t%s\tal\n", inst);
				fprintf(out, "\tmovzx\teax, al\n");
				writeInstruction2Operands(out, varSlots, "mov", stmt->assign.dest, Reg_Eax);
			} else if (stmt->assign.op == Operator_LogicalAnd) {
				assert(false); // We should not get logical and at this point.
			} else if (stmt->assign.op == Operator_LoadPointer) {
				writeInstruction2Operands(out, varSlots, "mov", Reg_Rax, stmt->assign.operands[0]);
				SizeAndOffset destSizeOff = getRspOffsetAndSizeForVar(varSlots, stmt->assign.dest, true);
				const char* regStr = getRegString(lowerRegSizeIfNeeded(stmt->size, Reg_Rax));
				const char* wordStr = getWordStringFromSize(stmt->size);
				fprintf(out, "\tmov\t%s, %s ptr [rax]\n", regStr, wordStr);
				fprintf(out, "\tmov\t%s ptr [rsp + %u], %s\n", wordStr, destSizeOff.offset, regStr);
/*
				if (destSizeOff.size == 8) {
					fprintf(out, "\tmov\trax, qword ptr [rax]\n");
					fprintf(out, "\tmov\tqword ptr [rsp + %u], rax\n", destSizeOff.offset);
				} else {
					fprintf(out, "\tmov\teax, dword ptr [rax]\n");
					fprintf(out, "\tmov\tdword ptr [rsp + %u], eax\n", destSizeOff.offset);
				 }
			*/
			} else {
				const char* opString;
				if (stmt->assign.op == Operator_Plus) {
					opString = "add";
				} else if (stmt->assign.op == Operator_Minus) {
					opString = "sub";
				} else if (stmt->assign.op == Operator_Mult) {
					opString = "imul";
				} else if (stmt->assign.op == Operator_BitwiseAnd) {
					opString = "and";
				} else if (stmt->assign.op == Operator_BitwiseOr) {
					opString = "or";
				} else if (stmt->assign.op == Operator_ShiftLeft) {
					opString = "or";
				} else {
					opString = "add";
				}
				Type* leftType = getOperandType(arena, func, stmt->assign.operands[0]);
				Type* rightType = getOperandType(arena, func, stmt->assign.operands[1]);
				assert(leftType != 0 && rightType != 0);
				bool plusOrMinus = (stmt->assign.op == Operator_Plus || stmt->assign.op == Operator_Minus);
				if (plusOrMinus && ((leftType->kind == Type_Pointer || leftType->kind == Type_Array) && rightType->kind == Type_Int)) {
					const char* opStr = (stmt->assign.op == Operator_Plus) ? "add" : "sub";
					writeAddOrSubAddress(out, varSlots, opStr, leftType, stmt->assign.dest, stmt->assign.operands[0], stmt->assign.operands[1]);
				} else if (stmt->assign.op == Operator_Minus &&
					leftType->kind == Type_Pointer && (rightType->kind == Type_Pointer || rightType->kind == Type_Array)) {
					// Pointer difference.
					writeInstruction2Operands(out, varSlots, "mov", Reg_Rax, stmt->assign.operands[0]);
					if (rightType->kind == Type_Pointer) {
						writeInstruction2Operands(out, varSlots, "sub", Reg_Rax, stmt->assign.operands[1]);
					} else {
						u32 offset = getRspOffsetForVar(varSlots, stmt->assign.operands[1], true);
						fprintf(out, "\tlea\trcx, qword ptr [rsp + %u]\n", offset);
						writeInstruction2Operands(out, varSlots, "sub", Reg_Rax, Reg_Rcx);
					}
					u32 pointeeSize = getSizeFromType(leftType->pointer.pointee);
					fprintf(out, "\tcdq\n");
					fprintf(out, "\tmov\trcx, %u\n", pointeeSize);
					fprintf(out, "\tidiv\trcx\n");
					writeInstruction2Operands(out, varSlots, "mov", stmt->assign.dest, Reg_Eax);
				} else if (plusOrMinus &&
					stmt->assign.operands[1].kind == Operand_IntLiteral &&
					equal(stmt->assign.dest, stmt->assign.operands[0])) {
					// Optimize the case where we change a variable by a constant.
					writeInstruction2Operands(out, varSlots, opString, stmt->assign.dest, stmt->assign.operands[1]);
				} else if (stmt->assign.op == Operator_Mult && 
					stmt->size == 1 && 
					isVarOperand(stmt->assign.operands[0]) && 
					stmt->assign.operands[1].kind == Operand_IntLiteral) {
					writeInstruction2Operands(out, varSlots, "movsx", Reg_Eax, stmt->assign.operands[0]);
					fprintf(out, "\timul\teax, eax, ");
					writeOperand(out, stmt->assign.operands[1], varSlots, true);
					writeInstruction2Operands(out, varSlots, "mov", stmt->assign.dest, Reg_Al);
				} else {
					assert(leftType->kind != Type_Pointer && rightType->kind != Type_Pointer); // Other pointer operations to be implemented.
					// x86 does not allow memory to memory operation,
					// we need to pass it through intermediary register.
					Reg reg = lowerRegSizeIfNeeded(stmt->size, Reg_Rax);
					const char* regStr = getRegString(reg);
					if (getSizeFromType(leftType) < stmt->size) {
						fprintf(out, "\tmovsx\t%s, ", regStr);
					} else {
						fprintf(out, "\tmov\t%s, ", regStr);
					}
					writeOperand(out, stmt->assign.operands[0], varSlots, true);
					if (getSizeFromType(rightType) < stmt->size) {
						const char* regStr2 = getRegString(lowerRegSizeIfNeeded(stmt->size, Reg_Rcx));
						fprintf(out, "\tmovsx\t%s, ", regStr2);
						writeOperand(out, stmt->assign.operands[1], varSlots, true);
						fprintf(out, "\t%s\t%s, %s\n", opString, regStr, regStr2);
					} else {
						fprintf(out, "\t%s\t%s, ", opString, regStr);
						writeOperand(out, stmt->assign.operands[1], varSlots, true);
					}
					writeInstruction2Operands(out, varSlots, "mov", stmt->assign.dest, reg);
				}
			}
		} else if (stmt->kind == Stmt_StorePointer) {
			// move destination address to rax
			// move value to rcx
			assert(isVarOperand(stmt->storePtr.dest));
			SizeAndOffset destSizeOff = getRspOffsetAndSizeForVar(varSlots, stmt->storePtr.dest, true);
			assert(destSizeOff.size == 8);
			fprintf(out, "\tmov\trax, qword ptr [rsp + %u]\n", destSizeOff.offset);
			VarSlot* destSlot = getVarSlot(varSlots, stmt->storePtr.dest);
			assert(destSlot != 0);
			assert(destSlot->type->kind == Type_Pointer);
			u32 destSize = getSizeFromType(destSlot->type->pointer.pointee);
			const char* wordStr1;
			const char* regStr1;
			if (stmt->storePtr.value.kind == Operand_IntLiteral) {
				wordStr1 = getWordStringFromSize(destSize);
				fprintf(out, "\tmov\t%s ptr [rax], %d\n", wordStr1, stmt->storePtr.value.intValue);
			} else {
				assert(isVarOperand(stmt->storePtr.value));
				SizeAndOffset valueSizeOff = {};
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
		} else if (stmt->kind == Stmt_LoadArray) {
			assert(isVarOperand(stmt->loadArr.dest));
			KeyValuePair* pair = hashmapSearch(&varSlots.varsMap, stmt->loadArr.base.varName);
			assert(pair != 0);
			VarSlot* baseSlot = (VarSlot*)pair->value;
			u32 baseOffset = getRspOffsetForVar(varSlots, baseSlot);
			const char* regStr = getRegString(lowerRegSizeIfNeeded(stmt->size, Reg_Rax));
			const char* wordStr = getWordStringFromSize(stmt->size);
			if (baseSlot->type->kind == Type_Array) {
				// We assume that the array is allocated on the stack.
				// If the index is a literal:
				// mov eax, dword ptr [rsp + arrOffset + 4 * index]
				// If the index is a variable:
				// movxsd rcx, dword ptr [rsp + indexOffset]
				// mov eax, dword ptr [rsp + arrOffset + 4 * rcx]
				if (stmt->loadArr.index.kind == Operand_IntLiteral) {
					fprintf(out, "\tmov\t%s, %s ptr [rsp + %u + %u * %u]\n", 
						regStr, wordStr, baseOffset, stmt->size, stmt->loadArr.index.intValue);
				} else {
					SizeAndOffset indexOff = getRspOffsetAndSizeForVar(varSlots, stmt->loadArr.index, false);
					fprintf(out, "\tmovsxd\trcx, ");
					writeOperand(out, stmt->loadArr.index, varSlots, true);
					fprintf(out, "\tmov\t%s, %s ptr [rsp + %u + %u * rcx]\n", 
						regStr, wordStr, baseOffset, stmt->size);
				}
			} else {
				// If the base is a pointer:
				// If the index is a literal:
				// mov rdx, qword ptr [rsp + pointerOffset]
				// mov eax, dword ptr [rdx + 4 * index]
				// If the index is a variable:
				// mov rdx, dword ptr [rsp + pointerOffset]
				// movxsd rcx, dword ptr [rsp + indexOffset]
				// mov eax, dword ptr [rdx + 4 * rcx]
				fprintf(out, "\tmov\trdx, qword ptr [rsp + %u]\n", baseOffset);
				if (stmt->loadArr.index.kind == Operand_IntLiteral) {
					fprintf(out, "\tmov\t%s, %s ptr [rdx + %u * %u]\n", 
						regStr, wordStr, stmt->size, stmt->loadArr.index.intValue);
				} else {
					SizeAndOffset indexOff = getRspOffsetAndSizeForVar(varSlots, stmt->loadArr.index, false);
					fprintf(out, "\tmovsxd\trcx, ");
					writeOperand(out, stmt->loadArr.index, varSlots, true);
					fprintf(out, "\tmov\t%s, %s ptr [rdx + %u * rcx]\n", 
						regStr, wordStr, stmt->size);
				}
			}
			// mov dest, eax
			fprintf(out, "\tmov\t");
			writeOperand(out, stmt->loadArr.dest, varSlots, false);
			fprintf(out, ", %s\n", regStr);
		} else if (stmt->kind == Stmt_StoreArray) {
			// If the value is a literal:
			// Don't use intermediate register.
			// If the index is a literal:
			// mov dword ptr [rsp + arrOffset + 4 * index], 1234
			// If the index is a variable:
			// movxsd rcx, dword ptr [rsp + indexOffset]
			// mov dword ptr [rsp + arrOffset + 4 * rcx], 1234
			assert(isVarOperand(stmt->storeArr.base));
			KeyValuePair* pair = hashmapSearch(&varSlots.varsMap, stmt->storeArr.base.varName);
			assert(pair != 0);
			VarSlot* baseSlot = (VarSlot*)pair->value;
			if (baseSlot->type->kind == Type_Array) {
				SizeAndOffset arrOff = getRspOffsetAndSizeForVar(varSlots, stmt->storeArr.base, false);
				if (stmt->storeArr.value.kind == Operand_IntLiteral) {
					assert(stmt->size == 4); // Because int literals take 4 bytes.
					if (stmt->storeArr.index.kind == Operand_IntLiteral) {
						fprintf(out, "\tmov\tdword ptr [rsp + %u + %u * %u], %u\n",
							arrOff.offset, stmt->size, stmt->storeArr.index.intValue, stmt->storeArr.value.intValue);
					} else {
						SizeAndOffset indexOff = getRspOffsetAndSizeForVar(varSlots, stmt->storeArr.index, true);
						fprintf(out, "\tmovsxd\trcx, ");
						writeOperand(out, stmt->storeArr.index, varSlots, true);
						fprintf(out, "\tmov\tdword ptr [rsp + %u + %u * rcx], %u\n",
							arrOff.offset, stmt->size, stmt->storeArr.value.intValue);
					}
				} else {
					// The value is not a literal.
					// We should use intermediate register.
					// If the index is a literal.
					// mov eax, dword ptr [rsp + valueOffset]
					// mov dword ptr [rsp + arrOffset + 4 * index, eax
					// If the index is not a literal
					// movxsd rcx, dword ptr [rsp + indexOffset]
					// mov eax, dword ptr [rsp + valueOffset]
					// mov dword ptr [rsp + arrOffset + 4 * rcx], eax
					const char* raxStr = getRegString(lowerRegSizeIfNeeded(stmt->size, Reg_Rax));
					const char* word = getWordStringFromSize(stmt->size);
					if (stmt->storeArr.index.kind == Operand_IntLiteral) {
						fprintf(out, "\tmov\t%s, ", raxStr);
						writeOperand(out, stmt->storeArr.value, varSlots, true);
						fprintf(out, "\tmov\t%s ptr [rsp + %u + %u * %u], %s\n",
							word, arrOff.offset, stmt->size, stmt->storeArr.index.intValue, raxStr);
					} else {
						SizeAndOffset indexOff = getRspOffsetAndSizeForVar(varSlots, stmt->storeArr.index, true);
						fprintf(out, "\tmovsxd\trcx, ");
						writeOperand(out, stmt->storeArr.index, varSlots, true);
						fprintf(out, "\tmov\t%s, ", raxStr);
						writeOperand(out, stmt->storeArr.value, varSlots, true);
						fprintf(out, "\tmov\t%s ptr [rsp + %u + %u * rcx], %s\n",
							word, arrOff.offset, stmt->size, raxStr);
					}
				}
			} else {
				assert(baseSlot->type->kind == Type_Pointer);
				// The base is a pointer.
				// If the value is a literal:
				// If the index is a literal:
				// mov rdx, qword ptr [rsp + pointerOffset]
				// mov dword ptr [rdx + 4 * index], 1234
				// If the index is a variable:
				// mov rdx, qword ptr [rsp + pointerOffset]
				// mov rcx, dword ptr [rsp + indexOffset]
				// mov dword ptr [rdx + 4 * rcx], 1234
				u32 pointerOffset = getRspOffsetForVar(varSlots, baseSlot);
				const char* wordStr = getWordStringFromSize(stmt->size);
				fprintf(out, "\tmov\trdx, qword ptr [rsp + %u]\n",
					pointerOffset);
				if (stmt->storeArr.value.kind == Operand_IntLiteral) {
					if (stmt->storeArr.index.kind == Operand_IntLiteral) {
						fprintf(out, "\tmov\t%s ptr [rdx + %u * %u], %u\n",
							wordStr, stmt->size, stmt->storeArr.index.intValue, stmt->storeArr.value.intValue);
					} else {
						fprintf(out, "\tmovsxd\trcx, ");
						writeOperand(out, stmt->storeArr.index, varSlots, true);
						fprintf(out, "\tmov\t%s ptr [rdx + %u * rcx], %u\n",
							wordStr, stmt->size, stmt->storeArr.value.intValue);
					}
				} else {
					const char* raxStr = getRegString(lowerRegSizeIfNeeded(stmt->size, Reg_Rax));
					fprintf(out, "\tmov\t%s, ", raxStr);
					writeOperand(out, stmt->storeArr.value, varSlots, true);
					if (stmt->storeArr.index.kind == Operand_IntLiteral) {
						fprintf(out, "\tmov\t%s ptr [rdx + %u * %u], %s\n",
							wordStr, stmt->size, stmt->storeArr.index.intValue, raxStr);
					} else {
						fprintf(out, "\tmovsxd\trcx, ");
						writeOperand(out, stmt->storeArr.index, varSlots, true);
						fprintf(out, "\tmov\t%s ptr [rdx + %u * rcx], %s\n",
							wordStr, stmt->size, raxStr);
					}
				}
			}
		} else if (stmt->kind == Stmt_AddressOfVariable) {
			// Handle local variables.
			writeInstruction2Operands(out, varSlots, "lea", Reg_Rax, stmt->addrVar.var);
			writeInstruction2Operands(out, varSlots, "mov", stmt->addrVar.dest, Reg_Rax);
		} else if (stmt->kind == Stmt_AddressOfArray) {
			// Handle array access: a[i].
			Type* baseType = getOperandType(arena, func, stmt->addrArr.base);
			assert(baseType != 0);
			writeAddOrSubAddress(out, varSlots, "add", baseType, stmt->addrArr.dest, stmt->addrArr.base, stmt->addrArr.index);
		} else if (stmt->kind == Stmt_ConvertType) {
			// This is a temporary implementation and might not work correctly.
			if (stmt->convert.destType->kind == Type_Int64 && stmt->convert.sourceType->kind == Type_Int) {
				fprintf(out, "\tmovsxd\trax, ");
				writeOperand(out, stmt->convert.source, varSlots, true);
				fprintf(out, "\tmov\t");
				writeOperand(out, stmt->convert.dest, varSlots, false);
				fprintf(out, ", rax\n");
			} else {
				assert(false);
			}
		} else if (stmt->kind == Stmt_Return) {
			if (stmt->size == 1) {
				fprintf(out, "\tmovsx\teax, ");
				writeOperand(out, stmt->ret.operand, varSlots, true);
			} else {
				const char* regStr = getRegString(lowerRegSizeIfNeeded(stmt->size, Reg_Rax));
				fprintf(out, "\tmov\t%s, ", regStr);
				writeOperand(out, stmt->ret.operand, varSlots, true);
			}

			// This will add a jump even if the label follows immediately.
			// It does not matter for now. We can later make a pass to remove it.
			fprintf(out, "\tjmp\t.L%d\n", func->body.funcEndLabelNum);
		} else if (stmt->kind == Stmt_MoveZeroExtend) {
			writeInstruction2Operands(out, varSlots, "movzx", stmt->assign.dest, stmt->assign.operands[0]);
		} else if (stmt->kind == Stmt_Compare) {
			if (stmt->cmp.operands[0].kind != Operand_Reg) {
				Reg reg = lowerRegSizeIfNeeded(stmt->size, Reg_Rax);
				writeInstruction2Operands(out, varSlots, "mov", reg, stmt->cmp.operands[0]);
				writeInstruction2Operands(out, varSlots, "cmp", reg, stmt->cmp.operands[1]);
			} else {
				writeInstruction2Operands(out, varSlots, "cmp", stmt->cmp.operands[0], stmt->cmp.operands[1]);
			}
		} else if (stmt->kind == Stmt_Label) {
			fprintf(out, ".L%d:\n", stmt->label.labelNum);
		} else if (stmt->kind == Stmt_Call) {
			//		5th+ 	4th 	3rd 	2nd 	1st
			//		stack 	R9		R8		RDX 	RCX
			SingleList<CallArg> args = stmt->call.args;
			CallArg* arg = stmt->call.args.first;
			if (arg != NULL) {
				passRegArgument(out, varSlots, Reg_Rcx, arg);
				arg = arg->next;
				if (arg != NULL) {
					passRegArgument(out, varSlots, Reg_Rdx, arg);
					arg = arg->next;
					if (arg != NULL) {
						passRegArgument(out, varSlots, Reg_R8, arg);
						arg = arg->next;
						if (arg != NULL) {
							passRegArgument(out, varSlots, Reg_R9, arg);
							arg = arg->next;
							u32 slotIndex = 4;
							for (; arg != NULL; arg = arg->next) {
								// TODO: Correct this for multiple sizes.
								passStackArgument(out, varSlots, arg, slotIndex);
								slotIndex++;
							}
						}
					}
				}
			}
			fprintf(out, "\tcall\t%s\n", stringToCString(temp.arena, stmt->call.funcName));
			Reg reg = lowerRegSizeIfNeeded(stmt->size, Reg_Rax);
			writeInstruction2Operands(out, varSlots, "mov", stmt->call.dest, reg);
		} else {
			const char* jumpInst = getJumpInstIfPossible(stmt->kind);
			if (jumpInst != NULL) {
				fprintf(out, "\t%s\t.L%d\n", jumpInst, stmt->jump.labelNum);
			} else {
				assert(false);
			}
		}
	}
	fprintf(out, ".L%d:\n", func->body.funcEndLabelNum);
	fprintf(out, "\tadd\trsp, %d\n", varSlots.bytesInFrame);

	endTemporaryMemory(temp);
}

void writeFuncDef(Arena* arena, FILE* out, FuncDef* func) {
	TemproraryMemory temp = beginTemporaryMemory(arena);
	char* funcName = stringToCString(temp.arena, func->signature.name);
	fprintf(out, "\t.globl\t%s\n", funcName);
	fprintf(out, "%s:\n", funcName);
	endTemporaryMemory(temp);
	writeFuncBody(arena, out, func);
	fprintf(out, "\tret\n\n");
}

void printUsage(char** argv) {
	printf("Usage:\n");
	printf("%s source.c -o output\n", argv[0]);
}

char* readEntireFile(Arena* arena, const char* filePath) {
	FILE* file = fopen(filePath, "rb");
	fseek(file, 0, SEEK_END);
	u32 pos = ftell(file);
	fseek(file, 0, SEEK_SET);
	char* result = arenaPushArray(arena, char, pos + 1);
	TemproraryMemory temp = beginTemporaryMemory(arena);
	char* content = arenaPushArray(arena, char, pos + 1);
	fread(content, 1, pos, file);
	for (u32 i = 0, j = 0; j < pos + 1; j++) {
		if (content[j] == '\r') {
		} else {
			result[i] = content[j];
			i++;
		}
	}
	endTemporaryMemory(temp);
	return result;
}

void writeOperandDebug(Arena* arena, FILE* out, Operand operand) {
	if (operand.kind == Operand_Variable || operand.kind == Operand_TemporaryVar) {
		String name = stringCopy(arena, operand.varName);
		fprintf(out, "%s", name.data);
	} else if (operand.kind == Operand_IntLiteral) {
		fprintf(out, "%d", operand.intValue);
	} else if (operand.kind == Operand_Reg) {
		fprintf(out, "%s", getRegString(operand.reg));
	}
}

void writeTypeDebug(FILE* out, Type* type, bool newLine) {
	//fprintf(out, "\n");
	//return;
	fprintf(out, "\t\t# ");
	if (type == 0) {
		fprintf(out, "<undefined type>");
	} else {
		while (type != 0) {
			if (type->kind == Type_Pointer) {
				fprintf(out, "*");
				type = type->pointer.pointee;
			} else if (type->kind == Type_Array) {
				fprintf(out, "[%u]", type->array.size);
				type = type->array.element;
			} else if (type->kind == Type_Char) {
				fprintf(out, "char");
				break;
			} else if (type->kind == Type_Int) {
				fprintf(out, "int");
				break;
			} else if (type->kind == Type_Int64) {
				fprintf(out, "int64");
				break;
			} else {
				fprintf(out, "<undefined type 2>");
				break;
			}
		}
	}
	if (newLine) {
		fprintf(out, "\n");
	}
}

void writeSizeDebug(FILE* out, Stmt* stmt) {
	fprintf(out, "\t\t# size = %u", stmt->size);
}

void writeAssignmentDebug(Arena* arena, FILE* out, FuncDef* func, Stmt* stmt) {
	Operand dest = stmt->assign.dest;
	Operator op = stmt->assign.op;
	Operand* operands = stmt->assign.operands;
	writeOperandDebug(arena, out, dest);
	fprintf(out, " = ");
	writeOperandDebug(arena, out, operands[0]);
	bool printSecond = false;
	String opString = stringLit("");
	switch (op) {
		case Operator_Plus:
			opString = stringLit("+");
			printSecond = true;
			break;
		case Operator_Minus:
			opString = stringLit("-");
			printSecond = true;
			break;
		case Operator_Mult:
			opString = stringLit("*");
			printSecond = true;
			break;
		case Operator_Div:
			opString = stringLit("/");
			printSecond = true;
			break;
		case Operator_Assignment:
			opString = stringLit("");
			printSecond = false;
			break;
		case Operator_Negate:
			opString = stringLit("-");
			printSecond = false;
			break;
		case Operator_BitwiseNot:
			opString = stringLit("~");
			printSecond = false;
			break;
		case Operator_LogicalNot:
			opString = stringLit("!");
			printSecond = false;
			break;
		case Operator_BitwiseAnd:
			opString = stringLit("&");
			printSecond = true;
			break;
		case Operator_LogicalAnd:
			opString = stringLit("&&");
			printSecond = true;
			break;
		case Operator_BitwiseOr:
			opString = stringLit("|");
			printSecond = true;
			break;
		case Operator_LogicalOr:
			opString = stringLit("||");
			printSecond = true;
			break;
		case Operator_Equal:
			opString = stringLit("==");
			printSecond = true;
			break;
		case Operator_NotEqual:
			opString = stringLit("!=");
			printSecond = true;
			break;
		case Operator_Greater:
			opString = stringLit(">");
			printSecond = true;
			break;
		case Operator_GreaterEqual:
			opString = stringLit(">=");
			printSecond = true;
			break;
		case Operator_Less:
			opString = stringLit("<");
			printSecond = true;
			break;
		case Operator_LessEqual:
			opString = stringLit("<=");
			printSecond = true;
			break;
		case Operator_LoadPointer:
			opString = stringLit("*");
			printSecond = false;
			break;
		case Operator_ShiftLeft:
			opString = stringLit("<<");
			printSecond = true;
			break;
		case Operator_ShiftRight:
			opString = stringLit(">>");
			printSecond = true;
			break;
	}
	if (opString.size > 0) {
		fprintf(out, " %s ", opString.data);
	}
	if (printSecond) {
		writeOperandDebug(arena, out, operands[1]);
	}
	writeSizeDebug(out, stmt);
	if (dest.kind == Operand_TemporaryVar) {
		KeyValuePair* pair = hashmapSearch(&func->varTypeMap, dest.varName);
		if (pair != 0) {
			Type* type = (Type*)pair->value;
			writeTypeDebug(out, type, true);
		} else {
			writeTypeDebug(out, 0, true);
		}
	} else {
		fprintf(out, "\n");
	}
}

void writeStmtsDebug(Arena* arena, SingleList<FuncDef> funcDefs, String filePath) {
	FILE* out = fopen(filePath.data, "w");
	for (FuncDef* func = funcDefs.first; func != 0; func = func->next) {
		TemproraryMemory temp = beginTemporaryMemory(arena);
		String funcName = stringCopy(temp.arena, func->signature.name);
		fprintf(out, "%s(", funcName.data);
		for (Param* param = func->signature.params.first; param != 0; param = param->next) {
			String paramName = stringCopy(temp.arena, param->name);
			fprintf(out, "%s%s", paramName.data, (param->next != 0 ? ", " : ""));
		}
		fprintf(out, "):\n");
		for (DeclaredVar* var = func->declearedVars.first; var != 0; var = var->next) {
			String varName = stringCopy(arena, var->name);
			fprintf(out, "var %s", varName.data);
			KeyValuePair* pair = hashmapSearch(&func->varTypeMap, varName);
			writeTypeDebug(out, (pair == 0 ? 0 : (Type*)pair->value), true);
		}
		for (Stmt* stmt = func->body.stmts.first; stmt != 0; stmt = stmt->next) {
			switch (stmt->kind) {
				case Stmt_Assignment:
					writeAssignmentDebug(temp.arena, out, func, stmt);
					break;
				case Stmt_Return:
					fprintf(out, "return ");
					writeOperandDebug(temp.arena, out, stmt->ret.operand);
					writeSizeDebug(out, stmt);
					fprintf(out, "\n");
					break;
				case Stmt_Break:
					fprintf(out, "break\n");
					break;
				case Stmt_Continue:
					fprintf(out, "continue\n");
					break;
				case Stmt_Compare:
					fprintf(out, "cmp ");
					writeOperandDebug(temp.arena, out, stmt->cmp.operands[0]);
					fprintf(out, ", ");
					writeOperandDebug(temp.arena, out, stmt->cmp.operands[1]);
					writeSizeDebug(out, stmt);
					fprintf(out, "\n");
					break;
				case Stmt_Jump:
				case Stmt_JumpEq:
				case Stmt_JumpNotEq:
				case Stmt_JumpLess:
				case Stmt_JumpLessEq:
				case Stmt_JumpGreater:
				case Stmt_JumpGreaterEq: {
					const char* s = getJumpInstIfPossible(stmt->kind);
					if (s != 0) {
						u32 label = stmt->jump.labelNum;
						fprintf(out, "%s %ul\n", s, label);
					} else {
						fprintf(out, "<unknown jump>\n");
					}
					break;
				}
				case Stmt_MoveZeroExtend:
					fprintf(out, "mvze\n");
					break;
				case Stmt_Label:
					fprintf(out, "%ul:\n", stmt->label.labelNum);
					break;
				case Stmt_Call: {
					String varName = stringCopy(temp.arena, stmt->call.dest.varName);
					String funcName = stringCopy(temp.arena, stmt->call.funcName);
					fprintf(out, "%s = %s(", varName.data, funcName.data);
					for (CallArg* arg = stmt->call.args.first; arg != 0; arg = arg->next) {
						writeOperandDebug(temp.arena, out, arg->arg);
						if (arg->next != 0) {
							fprintf(out, ", ");
						}
					}
					fprintf(out, ")");
					writeSizeDebug(out, stmt);
					if (stmt->call.dest.kind == Operand_TemporaryVar) {
						KeyValuePair* pair = hashmapSearch(&func->varTypeMap, stmt->call.dest.varName);
						writeTypeDebug(out, (pair == 0 ? 0 : (Type*)pair->value), true);
					} else {
						fprintf(out, "\n");
					}
					break;
				}
				case Stmt_StorePointer: {
					fprintf(out, "store ");
					writeOperandDebug(arena, out, stmt->storePtr.dest);
					fprintf(out, " = ");
					writeOperandDebug(arena, out, stmt->storePtr.value);
					writeSizeDebug(out, stmt);
					fprintf(out, "\n");
					break;
				}
				case Stmt_LoadArray: {
					fprintf(out, "load ");
					writeOperandDebug(arena, out, stmt->loadArr.dest);
					fprintf(out, " = ");
					writeOperandDebug(arena, out, stmt->loadArr.base);
					fprintf(out, " [");
					writeOperandDebug(arena, out, stmt->loadArr.index);
					fprintf(out, "]");
					writeSizeDebug(out, stmt);
					fprintf(out, "\n");
					break;
				}
				case Stmt_StoreArray: {
					fprintf(out, "store ");
					writeOperandDebug(arena, out, stmt->storeArr.base);
					fprintf(out, " [");
					writeOperandDebug(arena, out, stmt->storeArr.index);
					fprintf(out, "] = ");
					writeOperandDebug(arena, out, stmt->storeArr.value);
					writeSizeDebug(out, stmt);
					fprintf(out, "\n");
					break;
				}
				case Stmt_AddressOfVariable: {
					writeOperandDebug(arena, out, stmt->addrVar.dest);
					fprintf(out, " = &");
					writeOperandDebug(arena, out, stmt->addrVar.var);
					writeSizeDebug(out, stmt);
					fprintf(out, "\n");
					break;
				}
				case Stmt_AddressOfArray: {
					writeOperandDebug(arena, out, stmt->addrArr.dest);
					fprintf(out, " = &");
					writeOperandDebug(arena, out, stmt->addrArr.base);
					fprintf(out, "[");
					writeOperandDebug(arena, out, stmt->addrArr.index);
					fprintf(out, "]");
					writeSizeDebug(out, stmt);
					fprintf(out, "\n");
					break;
				}
				case Stmt_ConvertType: {
					fprintf(out, "convert ");
					writeOperandDebug(arena, out, stmt->convert.dest);
					fprintf(out, " = ");
					writeOperandDebug(arena, out, stmt->convert.source);
					fprintf(out, " :: ");
					writeTypeDebug(out, stmt->convert.destType, false);
					fprintf(out, " <- ");
					writeTypeDebug(out, stmt->convert.sourceType, false);
					fprintf(out,  "\n");
					break;
				}
			}
		}
		fprintf(out, "\n");
		endTemporaryMemory(temp);
	}
	fclose(out);
}

int main(int argc, char** argv) {
	createScratchArena(1 * 1024 * 1024);
	Arena arena = createArena(1 * 1024 * 1024);

	// Parse command line arguments.
	if (argc < 4) {
		printf("Wrong number of arguments\n");
		printUsage(argv);
		return 1;
	}
	char* sourceFile = argv[1];
	if (strcmp(argv[2], "-o") != 0) {
		printf("-o is missing\n");
		printUsage(argv);
		return 1;
	}
	char* outputFile = argv[3];

	// Build path to asm file.
	// TODO: cleanup input file handling.
	String outputFile1 = stringFromCString(outputFile);
	String asmFile1;
	String debugStmtFile1;
	{
		u64 index = stringFind(outputFile1, stringLit(".exe"));
		if (index < outputFile1.size) {
			asmFile1 = concatenate(&arena, stringSub(outputFile1, 0, index), stringLit(".s"));
			debugStmtFile1 = concatenate(&arena, stringSub(outputFile1, 0, index), stringLit(".stmt"));
		} else {
			asmFile1 = concatenate(&arena, outputFile1, stringLit(".s"));
			debugStmtFile1 = concatenate(&arena, outputFile1, stringLit(".stmt"));
		}
	}

	char* fileData = readEntireFile(&arena, sourceFile);

	u32 lineCount = 0;
	for (char* p = fileData; *p; p++) {
		if (*p == '\n') {
			lineCount++;
		}
	}
	LineTable lineTable;
	lineTable.count = lineCount;
	lineTable.linesOffsets = arenaPushArray(&arena, u32, lineCount);
	u32 sourceLength = strlen(fileData);
	for (u32 charIndex = 0, lineIndex = 1; charIndex < sourceLength; charIndex++) {
		if (fileData[charIndex] == '\n') {
			lineTable.linesOffsets[lineIndex] = charIndex + 1;
			lineIndex++;
			if (lineIndex >= lineCount) {
				break;
			}
		}
	}

	TSParser* parser = ts_parser_new();
	ts_parser_set_language(parser, tree_sitter_c());
	char* sourceCode = fileData;
	TSTree* tree = ts_parser_parse_string(
		parser,
		NULL,
		sourceCode,
		strlen(sourceCode)
	);

	SourceCodeData sourceCodeData;
	sourceCodeData.source = sourceCode;
	sourceCodeData.lineTable = lineTable;
	VisitData visitData = {
		.arena = &arena,
		//.currFuncBody = arenaPushStruct(&arena, FuncBody),
		.sourceCodeData = sourceCodeData,
	};

	visitRoot(&visitData, ts_tree_root_node(tree));

	ts_tree_delete(tree);
	ts_parser_delete(parser);

	writeStmtsDebug(&arena, visitData.funcDefs, debugStmtFile1);

	FILE* out = fopen(asmFile1.data, "w");
	fprintf(out, "\t.text\n");
	fprintf(out, "\t.intel_syntax noprefix\n");
	fprintf(out, "\t.file\t\"test1.c\"\n");

	for (FuncDef* func = visitData.funcDefs.first; func != NULL; func = func->next) {
		writeFuncDef(&arena, out, func);
	}

	fclose(out);

	findAndExecuteClang(&arena, asmFile1.data, outputFile);

	return 0;
}
