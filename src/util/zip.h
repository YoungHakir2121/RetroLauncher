#ifndef RETROLAUNCH_ZIP_H
#define RETROLAUNCH_ZIP_H

#include "retrolaunch.h"

#include <stddef.h>

/*
 * Read-only ZIP archive support for Minecraft native-library JARs.
 *
 * Security model: every entry name is validated with rl_safe_relative_path
 * before it can be used; entries that are absolute, contain drive prefixes,
 * "..", backslashes, or that are symbolic links are rejected. Sizes come from
 * the central directory and are cross-checked against the local header; all
 * lengths are bounded by rl_zip_limits so a hostile archive can never make
 * the process allocate or write more than the limits allow.
 */

#define RL_ZIP_MAX_ENTRIES 100000u
#define RL_ZIP_MAX_FILE_BYTES (256u * 1024u * 1024u)
#define RL_ZIP_MAX_TOTAL_BYTES (512u * 1024u * 1024u)
#define RL_ZIP_MAX_NAME_BYTES 512u
#define RL_ZIP_MAX_ARCHIVE_BYTES (512u * 1024u * 1024u)

typedef struct rl_zip rl_zip;

typedef struct {
    size_t max_entries;
    long long max_file_bytes;
    long long max_total_bytes;
} rl_zip_limits;

rl_zip_limits rl_zip_default_limits(void);

typedef struct {
    const char *name;        /* NUL-terminated, validated by rl_zip_entry */
    int is_directory;
    int method;              /* 0 stored, 8 deflate */
    unsigned long crc32;
    long long compressed_size;
    long long uncompressed_size;
} rl_zip_entry_info;

/* Returns NULL when the archive is malformed or exceeds a limit. */
rl_zip *rl_zip_open(const unsigned char *data, size_t length, const rl_zip_limits *limits);
rl_zip *rl_zip_open_memory(const unsigned char *data, size_t length); /* default limits */
void rl_zip_close(rl_zip *zip);
size_t rl_zip_count(const rl_zip *zip);

/* Fills info for entry index. Returns 0 when the entry is unsafe (path
   traversal, symlink, unsupported method, oversized) or out of range; e
   receives the reason. */
int rl_zip_entry(const rl_zip *zip, size_t index, rl_zip_entry_info *info, rl_err *e);

/* Decompresses one entry into out. Verifies the uncompressed size and the
 * CRC-32. Returns 0 with RL_E_CHECKSUM on a mismatch and RL_E_OVERFLOW when
 * the buffer is too small. */
int rl_zip_extract(const rl_zip *zip, size_t index, unsigned char *out,
                   size_t capacity, size_t *out_length, rl_err *e);

typedef struct {
    const char *const *exclude; /* entry-name prefixes to skip, e.g. "META-INF/" */
    size_t exclude_count;
} rl_zip_extract_options;

/* Extracts every regular file (minus excluded prefixes) under root, creating
 * directories as needed. Nothing outside root is ever written. A failure
 * leaves already extracted files in place; callers extract into a fresh
 * directory. Returns the number of extracted files in *extracted. */
int rl_zip_extract_tree(const unsigned char *data, size_t length, const char *root,
                        const rl_zip_extract_options *options, size_t *extracted, rl_err *e);

#endif
