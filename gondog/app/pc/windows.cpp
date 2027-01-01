#ifdef _WIN32
#include <windows.h>
#include <sys/statvfs.h>
#undef statvfs
extern "C" {
static int mal() { const DWORD e = GetLastError(); errno = e == ERROR_DISK_FULL || e == ERROR_HANDLE_DISK_FULL ? ENOSPC : EIO; return -1; }
long long gd_pread(int f, void* b, size_t n, long long at) {
    OVERLAPPED o = {};
    o.Offset = (DWORD)at;
    o.OffsetHigh = (DWORD)(at >> 32);
    DWORD k = 0;
    if (ReadFile((HANDLE)_get_osfhandle(f), b, (DWORD)(n < (1u << 30) ? n : 1u << 30), &k, &o)) return k;
    return GetLastError() == ERROR_HANDLE_EOF ? 0 : mal();
}
long long gd_pwrite(int f, const void* b, size_t n, long long at) {
    OVERLAPPED o = {};
    o.Offset = (DWORD)at;
    o.OffsetHigh = (DWORD)(at >> 32);
    DWORD k = 0;
    return WriteFile((HANDLE)_get_osfhandle(f), b, (DWORD)(n < (1u << 30) ? n : 1u << 30), &k, &o) ? k : mal();
}
int gd_rename(const char* a, const char* b) {
    for (int i = 0;; i++) { // el antivirus puede tenerlo abierto un momento
        if (MoveFileExA(a, b, MOVEFILE_REPLACE_EXISTING)) return 0;
        const DWORD e = GetLastError();
        if ((e != ERROR_ACCESS_DENIED && e != ERROR_SHARING_VIOLATION) || i == 20) return mal();
        Sleep(100);
    }
}
int gd_statvfs(const char* p, struct statvfs* v) {
    ULARGE_INTEGER n;
    if (!GetDiskFreeSpaceExA(p, &n, nullptr, nullptr)) return -1;
    v->f_bavail = n.QuadPart;
    v->f_frsize = 1;
    return 0;
}
}
#endif
