#include <cstring>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>
#include <windows.h>

#include "tree_sitter/api.h"
#include "typedefs.h"
#include "parser_defs.h"
#include "memory.h"

#define arrayCount(a) (sizeof(a)/sizeof((a)[0]))

enum OperandKind {
	OperandKind_Variable,
	OperandKind_IntLiteral,
	OperandKind_TemporaryVar
};

struct Operand {
	OperandKind kind;
	union {
		char* varName;
		int intValue;
		int tempNum;
	};
};

struct TranslateExprResult {
	TranslateExprResult* next;
	Operand operand;
};

enum StmtKind {
	StmtKind_Assignment,
	StmtKind_Return,
};

enum Operator {
	Operator_Plus,
	Operator_Minus,
	Operator_Mult,
	Operator_Div,
	Operator_Assignment,
	Operator_Negate,
	Operator_LogicalNot,
};

struct Stmt {
	StmtKind kind;
	union {
		Operand operand;
		struct {
			Operator op;
			Operand dest;
			Operand operands[2];
		};
	};
	Stmt* next;
};

struct FuncBody {
	Stmt* first;
	Stmt* last;
};

struct LineTable {
	u32* linesOffsets;
	u32 count;
};

struct SourceCodeData {
	const char* source;
	LineTable lineTable;
};

struct VisitData {
	Arena* arena;
	int returnCode;
	bool isNegate;
	TranslateExprResult* exprResult;
	TranslateExprResult* nextFreeExprResult;
	FuncBody* funcBody;
	int tempCount;
	SourceCodeData sourceCodeData;
};

void addStmt(FuncBody* body, Stmt* stmt) {
	if (body->first == NULL) {
		body->first = stmt;
		body->last = stmt;
	} else {
		body->last->next = stmt;
		body->last = stmt;
	}
}

void pushExprResult(Arena* arena, VisitData* data, Operand operand) {
	TranslateExprResult* result;
	if (data->nextFreeExprResult != NULL) {
		result = data->nextFreeExprResult;
		data->nextFreeExprResult = result->next;
	} else {
		result = arenaPushStructZero(arena, TranslateExprResult);
	}
	result->next = data->exprResult;
	result->operand = operand;
	data->exprResult = result;
}

Operand popExprResult(VisitData* data) {
	assert(data->exprResult != NULL);
	TranslateExprResult* result = data->exprResult;
	Operand operand = result->operand;
	data->exprResult = result->next;
	memset(result, 0, sizeof(TranslateExprResult));
	result->next = data->nextFreeExprResult;
	data->nextFreeExprResult = result;
	return operand;
}

void findAndExecuteClang(Arena* arena, char* asmFile, char* outputFile) {
	DWORD size = GetEnvironmentVariableA("PATH", NULL, 0) + 1;
	TemproraryMemory temporary = beginTemporaryMemory(arena);
	char* pathVar = arenaPushArrayZero(arena, char, (u64)size);
	if (GetEnvironmentVariableA("PATH", pathVar, size)) {
		char* possiblePath = arenaPushArrayZero(arena, char, MAX_PATH);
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

struct VarSlot {
	VarSlot* next;
	Operand var;
	u32 index;
};

struct VarSlots {
	VarSlot* first;
	VarSlot* last;
	u32 slotsCount;
	u32 slotsSpace;
};

u32 align(u32 value, u32 alignment) {
	u32 m1 = alignment - 1;
	u32 result = (value + m1) & ~m1;
	return result;
}

// For, we use a linked list for var -> index mapping.
VarSlots assignVarsToSlots(Arena* arena, FuncBody* body) {
	VarSlots result = {};
	u32 index = 0;
	for (Stmt* stmt = body->first; stmt != NULL; stmt = stmt->next) {
		if (stmt->kind == StmtKind_Assignment) {
			// For now, we assume that each variable
			// has only one assignment.
			VarSlot* slot = arenaPushStructZero(arena, VarSlot);
			slot->var = stmt->dest;
			slot->index = index;
			index++;
			result.slotsCount++;
			if (result.first == NULL) {
				result.first = slot;
			}
			if (result.last != NULL) {
				result.last->next = slot;
			}
			result.last = slot;
		}
	}
	result.slotsSpace = align(result.slotsCount * 4, 8);
	return result;
}

bool equal(Operand operand1, Operand operand2) {
	if (operand1.kind == operand2.kind) {
		if (operand1.kind == OperandKind_TemporaryVar && operand1.tempNum == operand2.tempNum) {
			return true;
		} else if (operand1.kind == OperandKind_Variable && strcmp(operand1.varName, operand2.varName) == 0) {
			return true;
		} else if (operand1.intValue == operand2.intValue) {
			return true;
		}
	}
	return false;
}

u32 getRspOffsetForVar(VarSlots varSlots, Operand var) {
	for (VarSlot* slot = varSlots.first; slot != NULL; slot = slot->next) {
		if (equal(slot->var, var)) {
			u32 offset = varSlots.slotsSpace - (slot->index + 1) * 4;
			assert(offset >= 0);
			return offset;
		}
	}
	assert(false); // Var has not been found;
	return 0;
}

void writeOperand(FILE* out, Operand operand, VarSlots varSlots, bool newLine) {
	if (operand.kind == OperandKind_IntLiteral) {
		fprintf(out, "%d", operand.intValue);
	} else {
		u32 operandOffset = getRspOffsetForVar(varSlots, operand);
		fprintf(out, "dword ptr [rsp + %d]", operandOffset);
	}
	if (newLine) {
		fprintf(out, "\n");
	}
}

void writeFuncBody(Arena* arena, FILE* out, FuncBody* funcBody) {
	TemproraryMemory temp = beginTemporaryMemory(arena);
	VarSlots varSlots = assignVarsToSlots(arena, funcBody);
	fprintf(out, "\tsub\trsp, %d\n", varSlots.slotsSpace);
	for (Stmt* stmt = funcBody->first; stmt != NULL; stmt = stmt->next) {
		if (stmt->kind == StmtKind_Assignment) {
			u32 destOffset = getRspOffsetForVar(varSlots, stmt->dest);
			if (stmt->op == Operator_Assignment) {
				fprintf(out, "\tmov\t");
				writeOperand(out, stmt->dest, varSlots, false);
				fprintf(out, ", ");
				writeOperand(out, stmt->operands[0], varSlots, true);
			} else if (stmt->op == Operator_Div) {
				fprintf(out, "\tmov\teax, ");
				writeOperand(out, stmt->operands[0], varSlots, true);
				fprintf(out, "\tcdq\n");
				fprintf(out, "\tidiv\t");
				writeOperand(out, stmt->operands[1], varSlots, true);
				fprintf(out, "\tmov\tdword ptr [rsp + %d], eax\n", destOffset);
			} else if (stmt->op == Operator_Negate) {
				fprintf(out, "\txor\teax, eax\n");
				fprintf(out, "\tsub\teax, ");
				writeOperand(out, stmt->operands[0], varSlots, true);
				fprintf(out, "\tmov\tdword ptr [rsp + %d], eax\n", destOffset);
			} else if (stmt->op == Operator_LogicalNot) {
				assert(stmt->operands[0].kind != OperandKind_IntLiteral);
				fprintf(out, "\tcmp\t");
				writeOperand(out, stmt->operands[0], varSlots, false);
				fprintf(out, ", 0\n");
				fprintf(out, "\tsetne\tal\n");
				fprintf(out, "\txor\tal, -1\n");
				fprintf(out, "\tand\tal, 1\n");
				fprintf(out, "\tmovzx\teax, al\n");
				fprintf(out, "\tmov\tdword ptr [rsp + %d], eax\n", destOffset);
			} else {
				const char* opString;
				if (stmt->op == Operator_Plus) {
					opString = "add";
				} else if (stmt->op == Operator_Minus) {
					opString = "sub";
				} else if (stmt->op == Operator_Mult) {
					opString = "imul";
				} else {
					opString = "add";
				}
				// x86 does not allow memory to memory operation,
				// we need to pass it through intermediary register.
				fprintf(out, "\tmov\teax, ");
				writeOperand(out, stmt->operands[0], varSlots, true);
				fprintf(out, "\t%s\teax, ", opString);
				writeOperand(out, stmt->operands[1], varSlots, true);
				fprintf(out, "\tmov\tdword ptr [rsp + %d], eax\n", destOffset);
			}
		} else if (stmt->kind == StmtKind_Return) {
			fprintf(out, "\tmov\teax, ");
			writeOperand(out, stmt->operand, varSlots, true);
			if (stmt->operand.kind == OperandKind_IntLiteral) {
				fprintf(out, "\tmov\teax, %d\n", stmt->operand.intValue);
			} else {
				u32 operandOffset = getRspOffsetForVar(varSlots, stmt->operand);
				fprintf(out, "\tmov\teax, dword ptr [rsp + %d]\n", operandOffset);
			}
		} else {
			assert(false);
		}
	}
	fprintf(out, "\tadd\trsp, %d\n", varSlots.slotsSpace);

	endTemporaryMemory(temp);
}

void printUsage(char** argv) {
	printf("Usage:\n");
	printf("%s source.c -o output\n", argv[0]);
}

void visitTSNode(TSNode node) {
	printf("Visiting node type: %s\n", ts_node_type(node));
	printf("String: %s\n",	ts_node_string(node));
	for (int i = 0; i < ts_node_named_child_count(node); i++) {
		TSNode child = ts_node_named_child(node, i);
		visitTSNode(child);
	}
}

u32 pointToFlatIndex(LineTable lineTable, TSPoint point) {
	return lineTable.linesOffsets[point.row] + point.column;
}

bool nodeContentEqualsString(SourceCodeData data, TSNode node, const char* string) {
	TSPoint pointStart = ts_node_start_point(node);
	TSPoint pointEnd = ts_node_end_point(node);
	u32 start = pointToFlatIndex(data.lineTable, pointStart);
	u32 end = pointToFlatIndex(data.lineTable, pointEnd);
	u32 i = start;
	u32 j = 0;
	for (; i < end && string[j] != 0; i++, j++) {
		if (data.source[i] != string[j]) {
			return false;
		}
	}
	if (i < end) {
		return false;
	}
	return true;
}

bool isMain(SourceCodeData data, TSNode node) {
	if (strcmp(ts_node_type(node), "function_definition") == 0) { 
		TSNode declarator1 = ts_node_child_by_field_id(node, field_declarator);
		if (!ts_node_is_null(declarator1)) {
			TSNode declarator2 = ts_node_child_by_field_id(declarator1, field_declarator);
			if (!ts_node_is_null(declarator2)) {
				TSPoint start = ts_node_start_point(declarator2);
				TSPoint end = ts_node_end_point(declarator2);
				if (nodeContentEqualsString(data, declarator2, "main")) {
					return true;
				}
			}
		}
	}
	return false;
}

void copyNodeString(SourceCodeData sourceData, TSNode node, char* dest) {
	u32 start = pointToFlatIndex(sourceData.lineTable, ts_node_start_point(node));
	u32 end = pointToFlatIndex(sourceData.lineTable, ts_node_end_point(node));
	copyString(sourceData.source + start, dest, end - start);
}

Operand nextTemporaryVar(VisitData* data) {
	data->tempCount++;
	return {
		.kind = OperandKind_TemporaryVar,
		.tempNum = data->tempCount,
	};
}

Operand saveLiteralToVar(VisitData* data, Operand literal) {
	Stmt* stmt = arenaPushStructZero(data->arena, Stmt);
	stmt->kind = StmtKind_Assignment;
	stmt->op = Operator_Assignment;
	stmt->dest = nextTemporaryVar(data);
	stmt->operands[0] = literal;
	addStmt(data->funcBody, stmt);
	return stmt->dest;
}

Operand visitExpr(VisitData* data, TSNode node) {
	TSSymbol nodeSymbol = ts_node_symbol(node);
	if (nodeSymbol == sym_number_literal) {
		char buf[256] = {};
		copyNodeString(data->sourceCodeData, node, buf);
		int literal = atoi(buf);
		return {
			.kind = OperandKind_IntLiteral,
			.intValue = literal
		};
	} else if (nodeSymbol == sym_binary_expression) {
		assert(ts_node_child_count(node) == 3);
		Operand left = visitExpr(data, ts_node_child(node, 0));
		Operand right = visitExpr(data, ts_node_child(node, 2));
		Operator op;
		switch (ts_node_symbol(ts_node_child(node, 1))) {
			case anon_sym_PLUS:
				op = Operator_Plus;
				break;
			case anon_sym_DASH:
				op = Operator_Minus;
				break;
			case anon_sym_STAR:
				op = Operator_Mult;
				break;
			case anon_sym_SLASH:
				op = Operator_Div;
				break;
			default:
				break;
		}
		Stmt* stmt = arenaPushStructZero(data->arena, Stmt);
		stmt->kind = StmtKind_Assignment;
		stmt->op = op;
		stmt->dest = nextTemporaryVar(data);
		stmt->operands[0] = left;
		if (op == Operator_Div && right.kind == OperandKind_IntLiteral) {
			// For divide operation, save the literal to a stack location.
			stmt->operands[1] = saveLiteralToVar(data, right);
		} else {
			stmt->operands[1] = right;
		}
		addStmt(data->funcBody, stmt);
		return stmt->dest;
	} else if (nodeSymbol == sym_unary_expression) {
		assert(ts_node_child_count(node) == 2);
		TSSymbol firstChildSymbol = ts_node_symbol(ts_node_child(node, 0));
		if (firstChildSymbol == anon_sym_DASH) {
			Operand inner = visitExpr(data, ts_node_child(node, 1));
			Stmt* stmt = arenaPushStructZero(data->arena, Stmt);
			stmt->kind = StmtKind_Assignment;
			stmt->op = Operator_Negate;
			stmt->dest = nextTemporaryVar(data);
			stmt->operands[0] = inner;
			addStmt(data->funcBody, stmt);
			return stmt->dest;
		} else if (firstChildSymbol == anon_sym_BANG) {
			Operand inner = visitExpr(data, ts_node_child(node, 1));
			if (inner.kind == OperandKind_IntLiteral) {
				inner = saveLiteralToVar(data, inner);
			}
			Stmt* stmt = arenaPushStructZero(data->arena, Stmt);
			stmt->kind = StmtKind_Assignment;
			stmt->op = Operator_LogicalNot;
			stmt->dest = nextTemporaryVar(data);
			stmt->operands[0] = inner;
			addStmt(data->funcBody, stmt);
			return stmt->dest;
		} else {
			assert(false); // Unimplement unary expression.
		}
	} else if (nodeSymbol == sym_parenthesized_expression) {
		return visitExpr(data, ts_node_named_child(node, 0));
	}
	return {};
}

void visitBody(VisitData* data, TSNode node) {
	for (u32 i = 0; i < ts_node_named_child_count(node); i++) {
		TSNode child = ts_node_named_child(node, i);
		if (ts_node_symbol(child) == sym_return_statement) {
			// handle return.
			assert(ts_node_named_child_count(child) == 1);
			TSNode exprNode = ts_node_named_child(child, 0);
			Operand expr = visitExpr(data, exprNode);
			Stmt* stmt = arenaPushStructZero(data->arena, Stmt);
			stmt->kind = StmtKind_Return;
			stmt->operand = expr;
			addStmt(data->funcBody, stmt);
		} else if (ts_node_symbol(child) == sym_assignment_expression) {
			// handle assignment.
		}
	}
}

void visitRoot(VisitData* data, TSNode node) {
	for (int i = 0; i < ts_node_named_child_count(node); i++) {
		TSNode child = ts_node_named_child(node, i);
		if (isMain(data->sourceCodeData, child)) {
			TSNode body = ts_node_child_by_field_id(child, field_body);
			if (!ts_node_is_null(body)) {
				visitBody(data, body);
			}
		}
	}
}

char* readEntireFile(Arena* arena, const char* filePath) {
	FILE* file = fopen(filePath, "rb");
	fseek(file, 0, SEEK_END);
	u32 pos = ftell(file);
	fseek(file, 0, SEEK_SET);
	char* result = arenaPushArrayZero(arena, char, pos + 1);
	TemproraryMemory temp = beginTemporaryMemory(arena);
	char* content = arenaPushArrayZero(arena, char, pos + 1);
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

int main(int argc, char** argv) {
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
	char* substring = strstr(outputFile, ".exe");
	assert(substring != NULL);
	int outputNameLength = substring - outputFile;
	char* asmFile = (char*)arenaPushZero_(&arena, outputNameLength + 3); // .s + 0 terminate.
	memcpy(asmFile, outputFile, outputNameLength);
	memcpy(asmFile + outputNameLength, ".s", 3);

	char* fileData = readEntireFile(&arena, sourceFile);

	u32 lineCount = 0;
	for (char* p = fileData; *p; p++) {
		if (*p == '\n') {
			lineCount++;
		}
	}
	LineTable lineTable;
	lineTable.count = lineCount;
	lineTable.linesOffsets = arenaPushArrayZero(&arena, u32, lineCount);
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
	const char* sourceCode = fileData;
	TSTree* tree = ts_parser_parse_string(
		parser,
		NULL,
		sourceCode,
		strlen(sourceCode)
	);

	SourceCodeData sourceCodeData;
	sourceCodeData.source = sourceCode;
	sourceCodeData.lineTable = lineTable;
	VisitData visitData = {};
	visitData.isNegate = false;
	visitData.arena = &arena;
	visitData.funcBody = arenaPushStructZero(&arena, FuncBody);
	visitData.sourceCodeData = sourceCodeData;

	visitRoot(&visitData, ts_tree_root_node(tree));

	ts_tree_delete(tree);
	ts_parser_delete(parser);


	FILE* out = fopen(asmFile, "w");
	fprintf(out, "\t.text\n");
	fprintf(out, "\t.intel_syntax noprefix\n");
	fprintf(out, "\t.file\t\"test1.c\"\n");
	fprintf(out, "\t.globl\tmain\n");
	fprintf(out, "main:\n");

	writeFuncBody(&arena, out, visitData.funcBody);

	fprintf(out, "\tret\n");
	fprintf(out, "\n");
	fclose(out);

	findAndExecuteClang(&arena, asmFile, outputFile);

	return 0;
}

