#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#ifdef __SWITCH__
#include <switch.h>
#endif

typedef enum { GD_AUTO, GD_ENGLISH, GD_SPANISH } GdLanguage;

static inline GdLanguage gd_preference(const char *s, size_t n)
{
    while (n && (s[n-1] == '\n' || s[n-1] == '\r')) --n;
    if (n == 2 && !memcmp(s, "en", 2)) return GD_ENGLISH;
    if (n == 2 && !memcmp(s, "es", 2)) return GD_SPANISH;
    return GD_AUTO;
}

static inline bool gd_system_spanish(void)
{
#ifdef __SWITCH__
    if (R_FAILED(setInitialize())) return false;
    u64 code = 0;
    SetLanguage language = SetLanguage_ENUS;
    bool ok = R_SUCCEEDED(setGetSystemLanguage(&code)) &&
              R_SUCCEEDED(setMakeLanguage(code, &language));
    setExit();
    return ok && (language == SetLanguage_ES || language == SetLanguage_ES419);
#else
    return false;
#endif
}

static inline bool gd_use_spanish(GdLanguage choice, bool system_spanish)
{
    return choice == GD_SPANISH || (choice == GD_AUTO && system_spanish);
}
