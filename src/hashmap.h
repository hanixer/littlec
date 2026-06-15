#ifndef HASHMAP_H
#define HASHMAP_H

#include "memory.h"
#include "strings.h"

struct KeyValuePair {
	String key;
	union {
		void* ptrValue;
		u64 u64Value;
	};
};

struct HashmapNode {
	KeyValuePair pair;
	HashmapNode* next;
};

typedef SingleList<HashmapNode> HashmapBucket;

struct Hashmap {
	HashmapBucket* buckets;
	u64 cap;
};

Hashmap hashmapCreate(Arena* arena, u64 cap);
void hashmapAdd(Arena* arena, Hashmap* map, String key, void* value);
void hashmapAdd(Arena* arena, Hashmap* map, String key, u64 value);
KeyValuePair* hashmapSearch(Hashmap* map, String key);

#endif
