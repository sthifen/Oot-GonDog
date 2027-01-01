#pragma once
struct statvfs { unsigned long long f_bavail, f_frsize; };
#ifdef __cplusplus
extern "C"
#endif
int gd_statvfs(const char* p, struct statvfs* v); // pc/windows.cpp
#define statvfs(p, v) gd_statvfs(p, v)
