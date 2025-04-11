#include <cstdlib>
#include <stdio.h>
#include <string.h>
#include <windows.h>

#include <clang-c/Index.h>

#include "typedefs.h"
#include "memory.h"

CXTranslationUnit unit;

struct VisitData {
	int returnCode;
};

CXChildVisitResult visitNode(
	CXCursor cursor,
	CXCursor parent,
	CXClientData client_data) {

	VisitData* data = (VisitData*)client_data;
	if (clang_getCursorKind(cursor) == CXCursor_IntegerLiteral) {
		CXSourceLocation loc = clang_getCursorLocation(cursor);
		CXToken* token = clang_getToken(unit, loc);
		CXString tokenString = clang_getTokenSpelling(unit, *token);
		data->returnCode = atoi(clang_getCString(tokenString));
		clang_disposeString(tokenString);
		clang_disposeTokens(unit, token, 1);
		return CXChildVisit_Break;
	}

	return CXChildVisit_Recurse;
}

void copyString(char* source, char* destination, u64 count) {
	for (u64 i = 0; i < count; i++) {
		*destination = *source;
		source++;
		destination++;
	}
	*destination = 0;
}

bool fileExists(char* fileName) {
	DWORD attrs = GetFileAttributesA(fileName);
	bool result = (attrs != INVALID_FILE_ATTRIBUTES);
	return result;
}

void concatenate(char* string1, char* string2, char* dest) {
	u64 length1 = strlen(string1);
	u64 length2 = strlen(string2);
	copyString(string1, dest, length1);
	copyString(string2, dest + length1, length2);
	dest[length1 + length2] = 0;
}

char* concatenate(Arena* arena, char* a, char* b) {
	u64 lengthA = strlen(a);
	u64 lengthB = strlen(b);
	char* result = ArenaPushArrayZero(arena, char, lengthA + lengthB + 1);
	copyString(a, result, lengthA);
	copyString(b, result + lengthA, lengthB);
	return result;
}

void findAndExecuteClang(Arena* arena) {
	DWORD size = GetEnvironmentVariableA("PATH", NULL, 0) + 1;
	TemproraryMemory temporary = BeginTemporaryMemory(arena);
	char* pathVar = ArenaPushArrayZero(arena, char, (u64)size);
	if (GetEnvironmentVariableA("PATH", pathVar, size)) {
		char* possiblePath = ArenaPushArrayZero(arena, char, MAX_PATH);
		char* clangExe = "\\clang.exe";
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
				printf("Possible path: %s\n", possiblePath);
				printf("File is available!\n");
				char* fullCmd = concatenate(arena, possiblePath, " build/out.s -o build/out.exe");
				printf("Full command is: %s\n", fullCmd);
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
					printf("Process ID: %lu\n", procInfo.dwProcessId);
				} else {
					printf("Failed to create a process %lu\n", GetLastError());
				}
				break;
			}
			pathVar = semicolon + 1;
		}
	}
	EndTemporaryMemory(temporary);
}

int main(int argc, char** argv) {
	printf("Hello all!\n");
	CXIndex index = clang_createIndex(0, 0);

	unit = clang_parseTranslationUnit(
		index,
		"test/first.c", NULL, 0,
		NULL, 0,
		CXTranslationUnit_None);

	CXCursor cursor = clang_getTranslationUnitCursor(unit);
	VisitData data = {};
	clang_visitChildren(cursor, visitNode, &data);

	printf("Return is %d\n", data.returnCode);

	clang_disposeTranslationUnit(unit);

	FILE* out = fopen("build/out.s", "w");
	fprintf(out, "\t.text\n");
	fprintf(out, "\t.intel_syntax noprefix\n");
	fprintf(out, "\t.file\t\"test1.c\"\n");
	fprintf(out, "\t.globl\tmain\n");
	fprintf(out, "main:\n");
	fprintf(out, "\tpush\trax\n");
	fprintf(out, "\tmov\tdword ptr [rsp + 4], 0\n");
	fprintf(out, "\tmov\teax, %d\n", data.returnCode);
	fprintf(out, "\tpop\trcx\n");
	fprintf(out, "\tret\n");
	fprintf(out, "\n");
	fclose(out);

	Arena arena = CreateArena(1 * 1024 * 1024);
	findAndExecuteClang(&arena);

	return 0;
}

