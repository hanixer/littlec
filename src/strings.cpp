#include "strings.h"

String stringFromCString(char* cstring) {
	String result;
	result.size = strlen(cstring);
	result.data = cstring;
	return result;
}

String stringCopy(Arena* arena, String string) {
	String result;
	result.data = arenaPushArray(arena, char, string.size + 1);
	result.size = string.size;
	memcpy(result.data, string.data, string.size);
	result.data[string.size] = 0;
	return result;
}

String stringFromRange(char* data, u64 start, u64 end) {
	assert(end >= start);
	String result;
	result.data = data + start;
	result.size = end - start;
	return result;
}

String stringFromRangeCopy(Arena* arena, char* data, u64 start, u64 end) {
	String result;
	result.size = end - start;
	result.data = arenaPushArray(arena, char, result.size + 1);
	memcpy(result.data, data + start, result.size);
	result.data[result.size] = 0;
	return result;
}

bool stringEqual(String a, String b) {
	bool result = true;
	if (a.size != b.size) {
		result = false;
	} else {
		for (u64 i = 0; i < a.size; i++) {
			if (a.data[i] != b.data[i]) {
				result = false;
				break;
			}
		}
	}
	return result;
}

String concatenate(Arena* arena, String a, String b) {
	String result;
	result.size = a.size + b.size + 1;
	result.data = arenaPushArray(arena, char, result.size);
	memcpy(result.data, a.data, a.size);
	memcpy(result.data + a.size, b.data, b.size);
	result.data[result.size] = 0;
	return result;
}

char* stringToCString(Arena* arena, String string) {
	char* result = arenaPushArray(arena, char, string.size + 1);
	memcpy(result, string.data, string.size);
	result[string.size] = 0;
	return result;
}

u64 stringFind(String string, String sub) {
	u64 result = string.size;
	if (sub.size <= string.size) {
		u64 onePastLast = string.size - sub.size + 1;
		for (u64 i = 0; i < onePastLast; i++) {
			bool matched = true;
			for (u64 j = 0; j < sub.size; j++) {
				if (string.data[i + j] != sub.data[j]) {
					matched = false;
					break;
				}
			}
			if (matched) {
				result = i;
				break;
			}
		}
	}
	return result;
}

String stringSub(String string, u64 start, u64 end) {
	assert(start < string.size);
	assert(end <= string.size);
	String result;
	result.data = string.data + start;
	result.size = end - start;
	return result;
}

u64 stringHashcode(String s) {
	u64 result = 0;
	for (u64 i = 0; i < s.size; i++) {
		result = (result * 31) + s.data[i];
	}
	return result;
}

i32 parseI32(String s) {
	i32 sign = 1;
	char* firstDigit = s.data;
	if (s.size > 0 && s.data[0] == '-') {
		sign = -1;
		firstDigit++;
	}
	char* p = s.data + s.size - 1;
	i32 result = 0;
	i32 multiplier = sign;
	while (true) {
		char c = *p;
		assert(c >= '0' && c <= '9');
		result += multiplier * (c - '0');
		multiplier *= 10;
		if (p == firstDigit) {
			break;
		}
		p--;
	};
	return result;
}

