/* string.h - String and memory utility functions */
#ifndef STRING_H
#define STRING_H

#include "types.h"

size_t strlen(const char* str);
int    strcmp(const char* str1, const char* str2);
char*  strcpy(char* dest, const char* src);

/* GCC may emit calls to these four even in freestanding code */
void*  memset(void* dest, int value, size_t count);
void*  memcpy(void* dest, const void* src, size_t count);
void*  memmove(void* dest, const void* src, size_t count);
int    memcmp(const void* a, const void* b, size_t count);

#endif
