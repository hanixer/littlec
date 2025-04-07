#include <cstdlib>
#include <stdio.h>
#include <string.h>
#include <windows.h>

#include <clang-c/Index.h>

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

	return 0;
}

