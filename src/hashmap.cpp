#include "hashmap.h"

Hashmap hashmapCreate(Arena* arena, u64 cap) {
	Hashmap result;
	result.buckets = arenaPushArray(arena, HashmapBucket, cap);
	result.cap = cap;
	return result;
}

u64 hashCode(String key) {
	u64 result = 0;
	for (u64 i = 0; i < key.size; i++) {
		result = (result * 31) + key.data[i];
	}
	return result;
}

KeyValuePair* hashmapPrepareAdd(Arena* arena, Hashmap* map, String key) {
	u64 hash = hashCode(key);
	HashmapBucket* bucket = map->buckets + (hash % map->cap);
	bool found = false;
	KeyValuePair* pair = NULL;
	for (HashmapNode* node = bucket->first; node != 0; node = node->next) {
		if (stringEqual(node->pair.key, key)) {
			found = true;
			node->pair.u64Value = 0;
			pair = &node->pair;
		}
	}
	if (!found) {
		HashmapNode* node = arenaPushStruct(arena, HashmapNode);
		node->pair.key = key;
		node->pair.u64Value = 0;
		push(bucket, node);
		pair = &node->pair;
	}
	return pair;
}

void hashmapAdd(Arena* arena, Hashmap* map, String key, void* value) {
	KeyValuePair* pair = hashmapPrepareAdd(arena, map, key);
	assert(pair != NULL);
	pair->ptrValue = value;
}

void hashmapAdd(Arena* arena, Hashmap* map, String key, u64 value) {
	KeyValuePair* pair = hashmapPrepareAdd(arena, map, key);
	assert(pair != NULL);
	pair->u64Value = value;
}

KeyValuePair* hashmapSearch(Hashmap* map, String key) {
	KeyValuePair* result = 0;
	u64 hash = hashCode(key);
	HashmapBucket* bucket = map->buckets + (hash % map->cap);
	for (HashmapNode* node = bucket->first; node != 0; node = node->next) {
		if (stringEqual(node->pair.key, key)) {
			result = &node->pair;
			break;
		}
	}
	return result;
}

