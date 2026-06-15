#ifndef STRINGS_H
#define STRINGS_H

#include "memory.h"

struct String {
	char* data;
	u64 size;
};

#define stringLit(s) { .data = s, .size = strlen(s) }

inline String stringCreate(Arena* arena, u64 size) {
	String result = {
		.data = arenaPushArray(arena, char, size),
		.size = size,
	};
	return result;
}

String stringFromCString(char* cstring);
String stringCopy(Arena* arena, String string);
String stringFromRange(char* data, u64 start, u64 end); 
String stringFromRangeCopy(Arena* arena, char* data, u64 start, u64 end); 
bool stringEqual(String a, String b);
String concatenate(Arena* arena, String a, String b);
u64 stringFind(String string, String sub);
String stringSub(String string, u64 start, u64 end);
char* stringToCString(Arena* arena, String string);

u64 stringHashcode(String s);

i32 parseI32(String s);


#endif
