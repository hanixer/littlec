#ifndef MEMORY_H
#define MEMORY_H

#include <string.h>
#include <Windows.h>
#include "typedefs.h"

typedef struct Arena Arena;
struct Arena {
	u8* base;
	u64 used;
};

typedef struct TemproraryMemory TemproraryMemory;
struct TemproraryMemory {
	Arena* arena;
	u64 saved;
};

u8* ArenaPushZero_(Arena* arena, u64 count) {
	u8* result = arena->base + arena->used;
	arena->used += count;
	memset(result, 0, count);
	return result;
}

Arena CreateArena(u64 size) {
	Arena result = {
		(u8*)malloc(size),
		0
	};
	return result;
}

#define ArenaPushArrayZero(arena, T, count) (T*)ArenaPushZero_(arena, sizeof(T) * (count))

TemproraryMemory BeginTemporaryMemory(Arena* arena) {
	TemproraryMemory result = {
		arena,
		arena->used,
	};
	return result;
}

void EndTemporaryMemory(TemproraryMemory temp) {
	temp.arena->used = temp.saved;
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

#endif
