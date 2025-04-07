#include "clang-c/CXString.h"
#include <stdio.h>
#include <windows.h>

#include <clang-c/Index.h>


CXChildVisitResult visitNode(
	CXCursor cursor,
	CXCursor parent,
	CXClientData client_data
) {
	CXString name = clang_getCursorDisplayName(cursor);
	printf("Visiting: %s\n", clang_getCString(name));
	clang_disposeString(name);
	return CXChildVisit_Recurse;
}

int main(int argc, char** argv) {
	printf("Hello all!\n");
	CXIndex index = clang_createIndex(0, 0);

	CXTranslationUnit unit = clang_parseTranslationUnit(
		index,
		"test/first.c", NULL, 0,
		NULL, 0,
		CXTranslationUnit_None); //Parse "file.cpp"

	CXCursor cursor = clang_getTranslationUnitCursor(unit);
	clang_visitChildren(cursor, visitNode, 0);

	printf("Unit %p\n", unit);

	return 0;
}

