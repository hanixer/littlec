#include "memory.h"

static Arena globalScratchArena;

void createScratchArena(u64 size) {
	globalScratchArena = createArena(size);
}

TemproraryMemory beginScratchArena() {
	return beginTemporaryMemory(&globalScratchArena);
}

