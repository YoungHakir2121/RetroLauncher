#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif

#include "util.h"

#include <stdarg.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#include <windows.h>
#endif

int rl_str_copy(char *out, size_t capacity, const char *text) {
    size_t length;
    if (!out || capacity == 0u) return 0;
    if (!text) { out[0] = '\0'; return 1; }
    length = strlen(text);
    if (length >= capacity) return 0;
    memcpy(out, text, length + 1u);
    return 1;
}

int rl_str_append(char *out, size_t capacity, const char *text) {
    size_t used, added;
    if (!out || !text || capacity == 0u) return 0;
    used = strlen(out);
    added = strlen(text);
    if (used >= capacity || added >= capacity - used) return 0;
    memcpy(out + used, text, added + 1u);
    return 1;
}

#if defined(_WIN32) && !defined(_UCRT)
int rl_vsnprintf(char *out, size_t capacity, const char *format, va_list args) {
    int written;
    va_list copy;
    if (!format) return -1;
    if (!out || capacity == 0u) {
        va_copy(copy, args);
        written = _vscprintf(format, copy);
        va_end(copy);
        return written; /* -1 on a formatting error */
    }
    written = _vsnprintf(out, capacity, format, args);
    if (written < 0) {
        /* Truncated (or invalid): MSVCRT leaves out unterminated and returns -1. */
        out[capacity - 1u] = '\0';
        va_copy(copy, args);
        written = _vscprintf(format, copy);
        va_end(copy);
    }
    return written;
}

int rl_vswprintf(wchar_t *out, size_t capacity, const wchar_t *format, va_list args) {
    int written;
    va_list copy;
    if (!format) return -1;
    if (!out || capacity == 0u) {
        va_copy(copy, args);
        written = _vscwprintf(format, copy);
        va_end(copy);
        return written;
    }
    written = _vsnwprintf(out, capacity, format, args);
    if (written < 0) {
        out[capacity - 1u] = L'\0';
        va_copy(copy, args);
        written = _vscwprintf(format, copy);
        va_end(copy);
    }
    return written;
}
#else
int rl_vsnprintf(char *out, size_t capacity, const char *format, va_list args) {
    if (!format) return -1;
    if (!out || capacity == 0u) {
        va_list copy;
        int written;
        va_copy(copy, args);
        written = vsnprintf(NULL, 0u, format, copy);
        va_end(copy);
        return written;
    }
    return vsnprintf(out, capacity, format, args);
}

int rl_vswprintf(wchar_t *out, size_t capacity, const wchar_t *format, va_list args) {
    /* C99 swprintf returns a negative value on truncation, so the untruncated
     * length is measured with a temporary buffer. Every call works on a
     * private copy of args because passing va_list may advance it in place. */
    va_list copy;
    int written;
    size_t size = 256u;
    if (!format) return -1;
    if (out && capacity > 0u) {
        va_copy(copy, args);
        written = vswprintf(out, capacity, format, copy);
        va_end(copy);
        if (written >= 0) return written;
        out[capacity - 1u] = L'\0';
    }
    for (;;) {
        wchar_t *temporary = (wchar_t *)malloc(size * sizeof(wchar_t));
        if (!temporary) return -1;
        va_copy(copy, args);
        written = vswprintf(temporary, size, format, copy);
        va_end(copy);
        free(temporary);
        if (written >= 0) return written;
        if (size > (1u << 20)) return -1; /* encoding error, not truncation */
        size *= 2u;
    }
}

#endif

int rl_snprintf(char *out, size_t capacity, const char *format, ...) {
    va_list args;
    int written;
    va_start(args, format);
    written = rl_vsnprintf(out, capacity, format, args);
    va_end(args);
    return written;
}

int rl_swprintf(wchar_t *out, size_t capacity, const wchar_t *format, ...) {
    va_list args;
    int written;
    va_start(args, format);
    written = rl_vswprintf(out, capacity, format, args);
    va_end(args);
    return written;
}

int rl_str_appendf(char *out, size_t capacity, const char *fmt, ...) {
    size_t used;
    int written;
    va_list args;
    if (!out || !fmt || capacity == 0u) return 0;
    used = strlen(out);
    if (used >= capacity) return 0;
    va_start(args, fmt);
    written = rl_vsnprintf(out + used, capacity - used, fmt, args);
    va_end(args);
    if (written < 0 || (size_t)written >= capacity - used) {
        out[used] = '\0';
        return 0;
    }
    return 1;
}

int rl_utf8_valid(const char *text, size_t length) {
    size_t i = 0u;
    if (!text) return length == 0u;
    while (i < length) {
        unsigned char c = (unsigned char)text[i];
        unsigned int cp;
        size_t extra;
        unsigned int lowest;
        if (c < 0x80u) { ++i; continue; }
        if (c >= 0xC2u && c <= 0xDFu) { cp = c & 0x1Fu; extra = 1u; lowest = 0x80u; }
        else if (c >= 0xE0u && c <= 0xEFu) { cp = c & 0x0Fu; extra = 2u; lowest = 0x800u; }
        else if (c >= 0xF0u && c <= 0xF4u) { cp = c & 0x07u; extra = 3u; lowest = 0x10000u; }
        else return 0;
        if (length - i - 1u < extra) return 0;
        {
            size_t k;
            for (k = 1u; k <= extra; ++k) {
                unsigned char cc = (unsigned char)text[i + k];
                if ((cc & 0xC0u) != 0x80u) return 0;
                cp = (cp << 6) | (cc & 0x3Fu);
            }
        }
        if (cp < lowest || cp > 0x10FFFFu) return 0;
        if (cp >= 0xD800u && cp <= 0xDFFFu) return 0;
        i += extra + 1u;
    }
    return 1;
}

long rl_utf8_to_utf16(const char *text, size_t length, uint16_t *out, size_t out_units) {
    size_t i = 0u, written = 0u;
    if (!text) return 0;
    if (!rl_utf8_valid(text, length)) return -1;
    while (i < length) {
        unsigned char c = (unsigned char)text[i];
        unsigned int cp;
        size_t extra;
        if (c < 0x80u) { cp = c; extra = 0u; }
        else if (c <= 0xDFu) { cp = c & 0x1Fu; extra = 1u; }
        else if (c <= 0xEFu) { cp = c & 0x0Fu; extra = 2u; }
        else { cp = c & 0x07u; extra = 3u; }
        {
            size_t k;
            for (k = 1u; k <= extra; ++k)
                cp = (cp << 6) | ((unsigned int)(unsigned char)text[i + k] & 0x3Fu);
        }
        i += extra + 1u;
        if (cp >= 0x10000u) {
            if (written + 2u >= out_units) return -1;
            cp -= 0x10000u;
            out[written++] = (uint16_t)(0xD800u + (cp >> 10));
            out[written++] = (uint16_t)(0xDC00u + (cp & 0x3FFu));
        } else {
            if (written + 1u >= out_units) return -1;
            out[written++] = (uint16_t)cp;
        }
    }
    if (written >= out_units) return -1;
    out[written] = 0;
    return (long)written;
}

int rl_ascii_lower(char *out, size_t capacity, const char *text) {
    size_t i;
    if (!out || !text || rl_str_copy(out, capacity, text) == 0) return 0;
    for (i = 0u; out[i] != '\0'; ++i)
        if (out[i] >= 'A' && out[i] <= 'Z') out[i] = (char)(out[i] - 'A' + 'a');
    return 1;
}

int rl_ascii_ieq(const char *a, const char *b) {
    if (!a || !b) return a == b;
    while (*a && *b) {
        char ca = *a >= 'A' && *a <= 'Z' ? (char)(*a - 'A' + 'a') : *a;
        char cb = *b >= 'A' && *b <= 'Z' ? (char)(*b - 'A' + 'a') : *b;
        if (ca != cb) return 0;
        ++a; ++b;
    }
    return *a == '\0' && *b == '\0';
}

int rl_str_starts(const char *text, const char *prefix) {
    if (!text || !prefix) return 0;
    while (*prefix) {
        if (*text != *prefix) return 0;
        ++text; ++prefix;
    }
    return 1;
}

int rl_parse_u64(const char *text, unsigned long long *value) {
    unsigned long long result = 0u;
    size_t digits = 0u;
    if (!text || !value) return 0;
    while (*text >= '0' && *text <= '9') {
        unsigned int digit = (unsigned int)(*text - '0');
        if (result > (0xFFFFFFFFFFFFFFFFull - digit) / 10u) return 0;
        result = result * 10u + digit;
        ++digits;
        ++text;
    }
    if (digits == 0u || *text != '\0' || digits > 19u) return 0;
    *value = result;
    return 1;
}

int rl_is_hex(const char *text, size_t count) {
    size_t i;
    if (!text) return 0;
    for (i = 0u; i < count; ++i) {
        char c = text[i];
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return 0;
    }
    return text[count] == '\0';
}

void rl_utc_timestamp(char out[21]) {
    static const char digits[] = "0123456789";
    time_t now;
    int year, month, day, hour, minute, second;
    long days, seconds_of_day;
    now = time(NULL);
    seconds_of_day = (long)(now % 86400);
    if (seconds_of_day < 0) seconds_of_day += 86400;
    days = (long)((now - seconds_of_day) / 86400);
    /* Civil-from-days (Howard Hinnant's algorithm), valid for the POSIX era. */
    {
        long z = days + 719468L;
        long era = (z >= 0 ? z : z - 146096L) / 146097L;
        unsigned long doe = (unsigned long)(z - era * 146097L);
        unsigned long yoe = (doe - doe / 1460u + doe / 36524u - doe / 146096u) / 365u;
        long y = (long)yoe + era * 400u;
        unsigned long doy = doe - (365u * yoe + yoe / 4u - yoe / 100u);
        unsigned long mp = (5u * doy + 2u) / 153u;
        day = (int)(doy - (153u * mp + 2u) / 5u + 1u);
        month = (int)(mp + (mp < 10u ? 3u : -9u));
        year = (int)(y + (month <= 2 ? 1 : 0));
    }
    hour = (int)(seconds_of_day / 3600L);
    minute = (int)((seconds_of_day % 3600L) / 60L);
    second = (int)(seconds_of_day % 60L);
    {
        char *p = out;
        *p++ = digits[(year / 1000) % 10]; *p++ = digits[(year / 100) % 10];
        *p++ = digits[(year / 10) % 10]; *p++ = digits[year % 10];
        *p++ = '-';
        *p++ = digits[month / 10]; *p++ = digits[month % 10];
        *p++ = '-';
        *p++ = digits[day / 10]; *p++ = digits[day % 10];
        *p++ = 'T';
        *p++ = digits[hour / 10]; *p++ = digits[hour % 10];
        *p++ = ':';
        *p++ = digits[minute / 10]; *p++ = digits[minute % 10];
        *p++ = ':';
        *p++ = digits[second / 10]; *p++ = digits[second % 10];
        *p++ = 'Z';
        *p = '\0';
    }
}

void rl_sleep_ms(unsigned milliseconds) {
#ifdef _WIN32
    Sleep(milliseconds);
#else
    struct timespec ts;
    ts.tv_sec = (time_t)(milliseconds / 1000u);
    ts.tv_nsec = (long)(milliseconds % 1000u) * 1000000L;
    nanosleep(&ts, NULL);
#endif
}

unsigned long rl_tick_ms(void) {
#ifdef _WIN32
    return (unsigned long)GetTickCount();
#else
    struct timespec ts;
    static unsigned long long start = 0u;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) return 0u;
    {
        unsigned long long now = (unsigned long long)ts.tv_sec * 1000u
                               + (unsigned long long)ts.tv_nsec / 1000000u;
        if (start == 0u) start = now;
        return (unsigned long)(now - start);
    }
#endif
}
