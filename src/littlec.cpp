#include <cstring>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>
#include <windows.h>

#include <clang-c/Index.h>

#include "typedefs.h"
#include "memory.h"
#include "clang-c/CXString.h"

#define arrayCount(a) (sizeof(a)/sizeof((a)[0]))

CXTranslationUnit unit;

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

struct VisitData {
	Arena* arena;
	int returnCode;
	bool isNegate;
	FILE* out;
	TranslateExprResult* exprResult;
	TranslateExprResult* nextFreeExprResult;
	FuncBody* funcBody;
	int tempCount;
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

Operator getOperator(CXString tokenString) {
	const char* cstring = clang_getCString(tokenString);
	if (strcmp(cstring, "+") == 0) {
		return Operator_Plus;
	} else if (strcmp(cstring, "-") == 0) {
		return Operator_Minus;
	} else {
		assert(false);
		return Operator_Plus;
	}
}

CXChildVisitResult visitNode(
	CXCursor cursor,
	CXCursor parent,
	CXClientData client_data) {

	VisitData* data = (VisitData*)client_data;
	CXCursorKind cursorKind = clang_getCursorKind(cursor);
	if (cursorKind == CXCursor_IntegerLiteral) {
		CXSourceLocation loc = clang_getCursorLocation(cursor);
		CXToken* token = clang_getToken(unit, loc);
		CXString tokenString = clang_getTokenSpelling(unit, *token);
		data->returnCode = atoi(clang_getCString(tokenString));
		Operand operand;
		operand.kind = OperandKind_IntLiteral;
		operand.intValue = atoi(clang_getCString(tokenString));
		pushExprResult(data->arena, data, operand);
		if (clang_getCursorKind(parent) == CXCursor_UnaryOperator) {
			CXSourceLocation loc = clang_getCursorLocation(parent);
			CXToken* token = clang_getToken(unit, loc);
			CXString tokenString = clang_getTokenSpelling(unit, *token);
			if (strcmp(clang_getCString(tokenString), "-") == 0) {
				data->isNegate = true;
				//fprintf(data->out, "\txor\teax, eax\n");
				//fprintf(data->out, "\tsub\teax, %d\n", data->returnCode);
			}
			clang_disposeString(tokenString);
			clang_disposeTokens(unit, token, 1);
		}
		if (!data->isNegate) {
			//fprintf(data->out, "\tmov\teax, %d\n", data->returnCode);
		}
		clang_disposeString(tokenString);
		clang_disposeTokens(unit, token, 1);
		return CXChildVisit_Continue;
	} else if (cursorKind == CXCursor_BinaryOperator) {
		clang_visitChildren(cursor, visitNode, client_data);
		CXSourceLocation loc = clang_getCursorLocation(cursor);
		CXToken* token = clang_getToken(unit, loc);
		CXString tokenString = clang_getTokenSpelling(unit, *token);
		Operator op = getOperator(tokenString);
		data->tempCount++;
		Stmt* stmt = arenaPushStructZero(data->arena, Stmt);
		stmt->kind = StmtKind_Assignment;
		stmt->op = op;
		stmt->dest.kind = OperandKind_TemporaryVar;
		stmt->dest.tempNum = data->tempCount;
		stmt->operands[1] = popExprResult(data); // Order of pop is important.
		stmt->operands[0] = popExprResult(data);
		pushExprResult(data->arena, data, stmt->dest);
		addStmt(data->funcBody, stmt);
		clang_disposeString(tokenString);
		clang_disposeTokens(unit, token, 1);
		return CXChildVisit_Continue;
	} else if (cursorKind == CXCursor_ReturnStmt) {
		clang_visitChildren(cursor, visitNode, client_data);
		Stmt* stmt = arenaPushStructZero(data->arena, Stmt);
		stmt->kind = StmtKind_Return;
		stmt->operand = popExprResult(data);
		addStmt(data->funcBody, stmt);
		return CXChildVisit_Continue;
	}

	return CXChildVisit_Recurse;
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

u32 getRspOffsetForVar(VarSlots varSlots, Operand var) {
	for (VarSlot* slot = varSlots.first; slot != NULL; slot = slot->next) {
		if (memcmp(&slot->var, &var, sizeof(Operand)) == 0) {
			u32 offset = varSlots.slotsSpace - (slot->index + 1) * 4;
			assert(offset >= 0);
			return offset;
		}
	}
	assert(false); // Var has not been found;
	return 0;
}

void writeFuncBody(Arena* arena, FILE* out, FuncBody* funcBody) {
	TemproraryMemory temp = beginTemporaryMemory(arena);
	VarSlots varSlots = assignVarsToSlots(arena, funcBody);
	fprintf(out, "\tsub\trsp, %d\n", varSlots.slotsSpace);
	for (Stmt* stmt = funcBody->first; stmt != NULL; stmt = stmt->next) {
		if (stmt->kind == StmtKind_Assignment) {
			u32 destOffset = getRspOffsetForVar(varSlots, stmt->dest);
			const char* opString;
			if (stmt->op == Operator_Plus) {
				opString = "add";
			} if (stmt->op == Operator_Minus) {
				opString = "sub";
			} else {
				opString = "add";
			}
			if (stmt->operands[0].kind != OperandKind_IntLiteral ||
			    stmt->operands[1].kind != OperandKind_IntLiteral) {
				// x86 does not allow memory to memory operation,
				// we need to pass it through intermediary register.
				fprintf(out, "\tmov\teax, ");
				if (stmt->operands[0].kind == OperandKind_IntLiteral) {
					fprintf(out, "%d\n", stmt->operands[0].intValue);
				} else {
					u32 operandOffset = getRspOffsetForVar(varSlots, stmt->operands[0]);
					fprintf(out, "dword ptr [rsp + %d]\n", operandOffset);
				}
				// TODO: Use correct operation!
				fprintf(out, "\t%s\teax, ", opString);
				if (stmt->operands[1].kind == OperandKind_IntLiteral) {
					fprintf(out, "%d\n", stmt->operands[1].intValue);
				} else {
					u32 operandOffset = getRspOffsetForVar(varSlots, stmt->operands[1]);
					fprintf(out, "dword ptr [rsp + %d]\n", operandOffset);
				}
				fprintf(out, "\tmov\tdword ptr [rsp + %d], eax\n", destOffset);
			} else {
				fprintf(out, "\tmov\tdword ptr [rsp + %d], ", destOffset);
				if (stmt->operands[0].kind == OperandKind_IntLiteral) {
					fprintf(out, "%d\n", stmt->operands[0].intValue);
				} else {
					u32 operandOffset = getRspOffsetForVar(varSlots, stmt->operands[0]);
					fprintf(out, "dword ptr [rsp + %d]\n", operandOffset);
				}
				// TODO: Use correct operation!
				fprintf(out, "\t%s\tdword ptr [rsp + %d], ", opString, destOffset);
				if (stmt->operands[1].kind == OperandKind_IntLiteral) {
					fprintf(out, "%d\n", stmt->operands[1].intValue);
				} else {
					u32 operandOffset = getRspOffsetForVar(varSlots, stmt->operands[1]);
					fprintf(out, "dword ptr [rsp + %d]\n", operandOffset);
				}
			}
		} else if (stmt->kind == StmtKind_Return) {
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

int main(int argc, char** argv) {
	CXIndex index = clang_createIndex(0, 0);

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

	unit = clang_parseTranslationUnit(
		index,
		sourceFile, NULL, 0,
		NULL, 0,
		CXTranslationUnit_None);

	FILE* out = fopen(asmFile, "w");
	fprintf(out, "\t.text\n");
	fprintf(out, "\t.intel_syntax noprefix\n");
	fprintf(out, "\t.file\t\"test1.c\"\n");
	fprintf(out, "\t.globl\tmain\n");
	fprintf(out, "main:\n");

	CXCursor cursor = clang_getTranslationUnitCursor(unit);
	VisitData data = {};
	data.isNegate = false;
	data.out = out;
	data.arena = &arena;
	data.funcBody = arenaPushStructZero(&arena, FuncBody);
	clang_visitChildren(cursor, visitNode, &data);

	clang_disposeTranslationUnit(unit);

	writeFuncBody(&arena, out, data.funcBody);

	fprintf(out, "\tret\n");
	fprintf(out, "\n");
	fclose(out);

	findAndExecuteClang(&arena, asmFile, outputFile);

	return 0;
}

