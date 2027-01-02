#ifndef GAME_LIBC_H
#define GAME_LIBC_H

extern "C" void exit(int status);
extern "C" float logf(float value);
extern "C" void *memcpy(void *dest, const void *src, unsigned int size);
extern "C" void *memmove(void *dest, const void *src, unsigned int size);
extern "C" void *func_0028943C(void *dest, int value, unsigned int size);
// strchr
extern "C" char *func_00289624(const char *str, int ch);
extern "C" char *strcpy(char *dest, const char *src);
extern "C" char *strcat(char *dest, const char *src);
extern "C" int strcmp(const char *left, const char *right);
extern "C" int strncmp(const char *left, const char *right, unsigned int count);
extern "C" unsigned int strlen(const char *str);
extern "C" char *func_00289D38(char *dest, const char *src, unsigned int count);
// printf
extern "C" int func_0028A0C8(const char *format, ...);
// sprintf
extern "C" int func_0028A2B0(char *dest, const char *format, ...);
// sscanf
extern "C" int func_0028A338(const char *str, const char *format, ...);
extern "C" char *strtok(char *str, const char *delimiters);
extern "C" int rand(void);
extern "C" int atoi(const char *str);
// strcasecmp
extern "C" int func_0028D270(const char *left, const char *right);
// strncasecmp
extern "C" int func_0028D2F0(const char *left, const char *right, unsigned int count);
// strupr
extern "C" char *func_0028D4D0(char *str);
// strtol
extern "C" long func_00291078(const char *str, char **end, int base);

#endif
