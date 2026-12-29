#ifndef RETROLAUNCH_UTIL_H
#define RETROLAUNCH_UTIL_H

#include "retrolaunch.h"

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <wchar.h>

/* ------------------------------------------------------------------ */
/* Bounded string helpers (src/util/str.c)                             */
/* ------------------------------------------------------------------ */

/* Appends text to a NUL-terminated buffer. Returns 0 when the result would
 * not fit (the buffer is left unchanged). */
int rl_str_append(char *out, size_t capacity, const char *text);
/* printf-style append with the same failure semantics. */
int rl_str_appendf(char *out, size_t capacity, const char *fmt, ...);
/* Copies text into out. Returns 0 if it does not fit. */
int rl_str_copy(char *out, size_t capacity, const char *text);

/* Strict UTF-8 validation (rejects overlong forms, surrogates and > U+10FFFF).
 * Returns 1 when [text, text+length) is valid UTF-8, 0 otherwise. */
int rl_utf8_valid(const char *text, size_t length);
/* Converts UTF-8 to UTF-16LE. Returns the number of 16-bit units written
 * (excluding the terminator), or -1 when the input is invalid UTF-8 or the
 * output buffer is too small. The output is always NUL-terminated on success. */
long rl_utf8_to_utf16(const char *text, size_t length, uint16_t *out, size_t out_units);
/* Lowercases an ASCII copy. Returns 0 if it does not fit. */
int rl_ascii_lower(char *out, size_t capacity, const char *text);
/* Case-insensitive ASCII comparison. */
int rl_ascii_ieq(const char *a, const char *b);
/* Returns 1 if text starts with prefix. */
int rl_str_starts(const char *text, const char *prefix);
/* Parses a decimal unsigned integer with bounds. Returns 0 on error. */
int rl_parse_u64(const char *text, unsigned long long *value);
/* True when the string is exactly count lowercase hexadecimal digits. */
int rl_is_hex(const char *text, size_t count);
/* Current UTC time formatted as YYYY-MM-DDThh:mm:ssZ into out (>= 21). */
void rl_utc_timestamp(char out[21]);
/* Sleeps for the given number of milliseconds. */
void rl_sleep_ms(unsigned milliseconds);
/* Monotonic milliseconds since process start; differences are wrap safe. */
unsigned long rl_tick_ms(void);

/* ------------------------------------------------------------------ */
/* Bounded formatting (src/util/str.c)                                 */
/* ------------------------------------------------------------------ */

/* rl_snprintf / rl_vsnprintf / rl_swprintf have C99 semantics: the output is
 * always NUL-terminated, the return value is the number of characters that
 * would have been written (excluding the terminator) or -1 on an error.
 *
 * On Windows they are backed by MSVCRT, the only C runtime that Windows XP
 * ships. MinGW-w64's C99 replacement for snprintf links its own decimal
 * conversion library, which contains tzcnt encodings that are not Pentium III
 * instructions, so it is deliberately not linked (see docs/compatibility.md).
 * MSVCRT does not understand the "ll" length modifier: write 64-bit values
 * as "%" RL_FMT_I64 with a long long argument. */
#if defined(_WIN32) && !defined(_UCRT)
#define RL_FMT_I64 "I64d"
#define RL_FMT_U64 "I64u"
#else
#define RL_FMT_I64 "lld"
#define RL_FMT_U64 "llu"
#endif

#if defined(__GNUC__)
#if defined(_WIN32) && !defined(_UCRT)
/* MSVCRT format syntax: unknown conversions such as %zu fail the build.
 * GCC has no MS wide archetype, so wide formatting is not lint-checked. */
#define RL_FORMAT_PRINTF(f, a) __attribute__((format(ms_printf, f, a)))
#define RL_FORMAT_WPRINTF(f, a)
#else
#define RL_FORMAT_PRINTF(f, a) __attribute__((format(printf, f, a)))
#define RL_FORMAT_WPRINTF(f, a)
#endif
#else
#define RL_FORMAT_PRINTF(f, a)
#define RL_FORMAT_WPRINTF(f, a)
#endif
#define RL_FORMAT_VPRINTF(f) RL_FORMAT_PRINTF(f, 0)
#define RL_FORMAT_VWPRINTF(f) RL_FORMAT_WPRINTF(f, 0)

int rl_vsnprintf(char *out, size_t capacity, const char *format, va_list args) RL_FORMAT_VPRINTF(3);
RL_FORMAT_PRINTF(3, 4)
int rl_snprintf(char *out, size_t capacity, const char *format, ...);
int rl_vswprintf(wchar_t *out, size_t capacity, const wchar_t *format, va_list args) RL_FORMAT_VWPRINTF(3);
RL_FORMAT_WPRINTF(3, 4)
int rl_swprintf(wchar_t *out, size_t capacity, const wchar_t *format, ...);

/* ------------------------------------------------------------------ */
/* Streaming SHA-1 (src/util/sha1.c)                                   */
/* ------------------------------------------------------------------ */

typedef struct {
    uint32_t state[5];
    uint64_t bits;
    unsigned char block[64];
    size_t used;
} rl_sha1_ctx;

void rl_sha1_init(rl_sha1_ctx *ctx);
void rl_sha1_update(rl_sha1_ctx *ctx, const void *data, size_t length);
/* Writes 40 lowercase hex digits plus a terminator into out[41]. */
void rl_sha1_final(rl_sha1_ctx *ctx, char out[41]);

#endif
