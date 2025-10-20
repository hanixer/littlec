#ifndef MEMORY_H
#define MEMORY_H

#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <assert.h>
#include <Windows.h>
#include "typedefs.h"

#define arrayCount(a) (sizeof(a)/sizeof((a)[0]))

struct Arena {
	u8* base;
	u64 offset;
};

struct TemproraryMemory {
	Arena* arena;
	u64 saved;
};

u8* arenaPushZero_(Arena* arena, u64 count, u64 alignment) {
	u32 minus1 = alignment - 1;
	arena->offset = (arena->offset + minus1) & (~(minus1));
	u8* result = arena->base + arena->offset;
	arena->offset += count;
	memset(result, 0, count);
	return result;
}

Arena createArena(u64 size) {
	Arena result;
	result.offset = 0;
	result.base = (u8*)VirtualAlloc(NULL, size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
	if (result.base == 0) {
		fprintf(stderr, "Arena allocation failed, code %lu\n", GetLastError());
		assert(false);
	}
	return result;
}

void createScratchArena(u64 size);

#define arenaPushArray(arena, T, count) (T*)arenaPushZero_(arena, sizeof(T) * (count), 8)
#define arenaPushStruct(arena, T) (T*)arenaPushZero_(arena, sizeof(T), 8)

template <typename T>
struct SingleList {
	T* first;
	T* last;
};

template <typename T>
struct DoubleList {
	T* first;
	T* last;
};

template <typename T>
void push(SingleList<T>* list, T* node) {
	if (list->first == NULL) {
		list->first = list->last = node;
	} else {
		list->last->next = node;
		list->last = node;
	}
	node->next = NULL;
}

template <typename T>
void doubleListPush(DoubleList<T>* list, T* node) {
	if (list->first == NULL) {
		list->first = list->last = node;
		node->next = NULL;
		node->prev = NULL;
	} else {
		list->last->next = node;
		node->prev = list->last;
		list->last = node;
		node->next = NULL;
	}
}

template <typename T>
void doubleListAddFirst(DoubleList<T>* list, T* node) {
	if (list->first == NULL) {
		list->first = list->last = node;
		node->next = NULL;
		node->prev = NULL;
	} else {
		list->first->prev = node;
		node->next = list->first;
		list->first = node;
		node->prev = NULL;
	}
}

// Inserts a node after the specified node.
template <typename T>
void doubleListInsertAfter(DoubleList<T>* list, T* target, T* newNode) {
	if (target->next != NULL) {
		target->next->prev = newNode;
	}
	if (list->last == target) {
		list->last = newNode;
	}
	newNode->prev = target;
	newNode->next = target->next;
	target->next = newNode;
}

// Inserts a node before the specified node.
template <typename T>
void doubleListInsertBefore(DoubleList<T>* list, T* target, T* newNode) {
	if (target->prev != NULL) {
		target->prev->next = newNode;
	}
	if (list->first == target) {
		list->first = newNode;
	}
	newNode->prev = target->prev;
	newNode->next = target;
	target->prev = newNode;
}

#define sllQueuePush(sll, elem) (((sll)->first == NULL) ?\
	(sll)->first = (sll)->last = elem, (elem)->next = NULL : \
	(sll)->last->next = (elem), (sll)->last = (elem), (elem)->next = NULL)

TemproraryMemory beginTemporaryMemory(Arena* arena) {
	TemproraryMemory result = {
		arena,
		arena->offset,
	};
	return result;
}

void endTemporaryMemory(TemproraryMemory temp) {
	temp.arena->offset = temp.saved;
}

TemproraryMemory beginScratchArena();

#define endScratchArena(temp) endTemporaryMemory(temp)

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
	char* result = arenaPushArray(arena, char, lengthA + lengthB + 1);
	copyString(a, result, lengthA);
	copyString(b, result + lengthA, lengthB);
	return result;
}

char* formatString(Arena* arena, const char* fmt, ...) {
	va_list args;

	va_start(args, fmt);
	int length = vsnprintf(NULL, 0, fmt, args) + 1;
	char* result = arenaPushArray(arena, char, length);
	va_end(args);

	va_start(args, fmt);
	vsnprintf(result, length, fmt, args);
	va_end(args);

	return result;
}

u32 align(u32 value, u32 alignment) {
	u32 m1 = alignment - 1;
	u32 result = (value + m1) & ~m1;
	return result;
}

#endif
