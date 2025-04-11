#ifndef MEMORY_H
#define MEMORY_H

#include <string.h>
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

#endif
