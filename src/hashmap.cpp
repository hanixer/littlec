#include "hashmap.h"


Hashmap hashmapCreate(Arena* arena, u64 cap) {
	Hashmap result;
	result.buckets = arenaPushArray(arena, HashmapBucket, cap);
	result.cap = cap;
	return result;
}

u32 hashCode(String key) {
	u32 result = 0;
	for (u32 i = 0; i < key.size; i++) {
		result = (result * 31) + key.data[i];
	}
	return result;
}

void hashmapAdd(Arena* arena, Hashmap* map, String key, void* value) {
	u32 hash = hashCode(key);
	HashmapBucket* bucket = map->buckets + (hash % map->cap);
	bool found = false;
	for (HashmapNode* node = bucket->first; node != 0; node = node->next) {
		if (stringEqual(node->pair.key, key)) {
			found = true;
			node->pair.value = value;
		}
	}
	if (!found) {
		HashmapNode* node = arenaPushStruct(arena, HashmapNode);
		node->pair.key = key;
		node->pair.value = value;
		push(bucket, node);
	}
}

KeyValuePair* hashmapSearch(Hashmap* map, String key) {
	KeyValuePair* result = 0;
	u32 hash = hashCode(key);
	HashmapBucket* bucket = map->buckets + (hash % map->cap);
	for (HashmapNode* node = bucket->first; node != 0; node = node->next) {
		if (stringEqual(node->pair.key, key)) {
			result = &node->pair;
			break;
		}
	}
	return result;
}

