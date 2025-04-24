#ifndef MEMORY_H
#define MEMORY_H

#include <cstdio>
#include <stdarg.h>
#include <string.h>
#include <Windows.h>
#include "typedefs.h"

struct Arena {
	u8* base;
	u64 used;
};

struct TemproraryMemory {
	Arena* arena;
	u64 saved;
};

u8* arenaPushZero_(Arena* arena, u64 count) {
	u8* result = arena->base + arena->used;
	arena->used += count;
	memset(result, 0, count);
	return result;
}

Arena createArena(u64 size) {
	Arena result = {
		(u8*)malloc(size),
		0
	};
	return result;
}

#define arenaPushArrayZero(arena, T, count) (T*)arenaPushZero_(arena, sizeof(T) * (count))
#define arenaPushStructZero(arena, T) (T*)arenaPushZero_(arena, sizeof(T))

TemproraryMemory beginTemporaryMemory(Arena* arena) {
	TemproraryMemory result = {
		arena,
		arena->used,
	};
	return result;
}

void endTemporaryMemory(TemproraryMemory temp) {
	temp.arena->used = temp.saved;
}

void copyString(const char* source, char* destination, u64 count) {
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
	char* result = arenaPushArrayZero(arena, char, lengthA + lengthB + 1);
	copyString(a, result, lengthA);
	copyString(b, result + lengthA, lengthB);
	return result;
}

char* formatString(Arena* arena, const char* fmt, ...) {
	va_list args;

	va_start(args, fmt);
	int length = vsnprintf(NULL, 0, fmt, args) + 1;
	char* result = arenaPushArrayZero(arena, char, length);
	va_end(args);

	va_start(args, fmt);
	vsnprintf(result, length, fmt, args);
	va_end(args);

	return result;
}

#endif
