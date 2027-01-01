// Lo que MinGW no trae de POSIX, para el GonDog de PC en Windows. Se incluye antes que todo (-include).
#pragma once
#ifdef _WIN32
#include <direct.h>
#include <fcntl.h>
#include <io.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/stat.h>
#include <sys/types.h>
#ifdef __cplusplus
extern "C" {
#endif
long long gd_pread(int f, void* b, size_t n, long long at); // sin mover el archivo: lo usan varios hilos a la vez
long long gd_pwrite(int f, const void* b, size_t n, long long at);
int gd_rename(const char* a, const char* b); // en Windows el de siempre no cambia un archivo que ya está
#ifdef __cplusplus
}
#endif
#define pread gd_pread
#define pwrite gd_pwrite
#define rename gd_rename
#define fsync _commit
#define mkdir(p, m) _mkdir(p)
#ifndef O_CLOEXEC
#define O_CLOEXEC _O_NOINHERIT
#endif
#endif
