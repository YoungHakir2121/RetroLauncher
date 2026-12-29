#include "zip.h"
#include "fs.h"
#include "util.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(__GNUC__) && !defined(__clang__)
/* GCC's static analyzer models the archive bytes handed in by the caller as
 * possibly uninitialized memory and reports every read that flows from them
 * (entry names, sizes, CRCs). Those reads are the purpose of this module and
 * every offset and length is bounds-checked against the archive length before
 * it is used, so only that one analyzer check is disabled for this file. All
 * other -Wanalyzer-* diagnostics stay enabled; make analyze covers them. */
#pragma GCC diagnostic ignored "-Wanalyzer-use-of-uninitialized-value"
#endif

/*
 * Read-only ZIP reader with a self-contained inflate (RFC 1951).
 *
 * The archive is parsed once by rl_zip_open: the end of central directory
 * record is located by scanning backwards, every central directory header is
 * bounds-checked against the buffer, and every local header must agree with
 * its central directory record (name, method and, unless a data descriptor is
 * used, the sizes and CRC).  ZIP64 archives are rejected outright.
 *
 * Per-entry policy (unsafe names, symlinks, unsupported methods) is applied
 * by rl_zip_entry so that callers can inspect an archive entry by entry;
 * rl_zip_extract and rl_zip_extract_tree refuse to touch entries that
 * rl_zip_entry rejects.  rl_safe_relative_path and rl_path_join are declared
 * in retrolaunch.h (there is no separate paths.h in this tree).
 */

#define RL_ZIP_SIG_LOCAL     0x04034b50u
#define RL_ZIP_SIG_CENTRAL   0x02014b50u
#define RL_ZIP_SIG_EOCD      0x06054b50u
#define RL_ZIP_SIG_EOCD64    0x06064b50u
#define RL_ZIP_SIG_LOCATOR64 0x07064b50u

#define RL_ZIP_FLAG_ENCRYPTED  0x0001u
#define RL_ZIP_FLAG_DESCRIPTOR 0x0008u
#define RL_ZIP_FLAG_STRONG     0x0040u
#define RL_ZIP_FLAG_MASKED     0x2000u

#define RL_ZIP_EOCD_BYTES       22u
#define RL_ZIP_LOCAL_BYTES      30u
#define RL_ZIP_CENTRAL_BYTES    46u
#define RL_ZIP_LOCATOR64_BYTES  20u
#define RL_ZIP_EOCD64_BYTES     56u
#define RL_ZIP_COMMENT_MAX      0xFFFFu
#define RL_ZIP_EXTRA_ZIP64      0x0001u

#define RL_ZIP_DOS_DIRECTORY  0x10u
#define RL_ZIP_UNIX_TYPE      0xF000u
#define RL_ZIP_UNIX_DIRECTORY 0x4000u
#define RL_ZIP_UNIX_FILE      0x8000u
#define RL_ZIP_UNIX_LINK      0xA000u

#ifdef _WIN32
#define RL_ZIP_SEPARATOR '\\'
#else
#define RL_ZIP_SEPARATOR '/'
#endif

typedef struct {
    unsigned long long name_offset;      /* offset of the NUL-terminated name in rl_zip.names */
    unsigned long long data_offset;      /* offset of the first compressed byte in the archive */
    unsigned long long compressed_size;
    unsigned long long uncompressed_size;
    uint32_t crc32;
    uint32_t attributes;
    unsigned method;
    unsigned flags;
    unsigned name_length;
} rl_zip_entry_record;

struct rl_zip {
    rl_zip_limits limits;
    const unsigned char *data;           /* caller-owned, must outlive the handle */
    size_t length;
    rl_zip_entry_record *entries;
    char *names;
    size_t count;
    unsigned long long total_uncompressed;
};

/* ------------------------------------------------------------------ */
/* Little-endian field readers                                         */
/* ------------------------------------------------------------------ */

static unsigned rl_zip_le16(const unsigned char *p) {
    return (unsigned)p[0] | ((unsigned)p[1] << 8);
}

static uint32_t rl_zip_le32(const unsigned char *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

/* ------------------------------------------------------------------ */
/* CRC-32 (IEEE 802.3, reflected, polynomial 0xEDB88320)               */
/* ------------------------------------------------------------------ */

/* Remainder of each low nibble after four reduction steps; two lookups per
 * byte give the same result as the usual 256-entry table. */
static const uint32_t rl_zip_crc_table[16] = {
    0x00000000u, 0x1DB71064u, 0x3B6E20C8u, 0x26D930ACu,
    0x76DC4190u, 0x6B6B51F4u, 0x4DB26158u, 0x5005713Cu,
    0xEDB88320u, 0xF00F9344u, 0xD6D6A3E8u, 0xCB61B38Cu,
    0x9B64C2B0u, 0x86D3D2D4u, 0xA00AE278u, 0xBDBDF21Cu
};

static uint32_t rl_zip_crc32(const unsigned char *data, size_t length) {
    uint32_t crc = 0xFFFFFFFFu;
    size_t i;
    for (i = 0u; i < length; ++i) {
        crc ^= data[i];
        crc = (crc >> 4) ^ rl_zip_crc_table[crc & 0xFu];
        crc = (crc >> 4) ^ rl_zip_crc_table[crc & 0xFu];
    }
    return crc ^ 0xFFFFFFFFu;
}

/* ------------------------------------------------------------------ */
/* Inflate: whole-buffer inflater for RFC 1951 streams                 */
/* ------------------------------------------------------------------ */

#define RL_INFLATE_BITS         15
#define RL_INFLATE_SYMBOLS      288  /* 256 literals, end of block, 29 lengths, 2 unused */
#define RL_INFLATE_DISTANCES    30
#define RL_INFLATE_CODE_LENGTHS 19

/* Negative results of the bit reader and the decoders. */
enum {
    RL_INFLATE_OK = 0,
    RL_INFLATE_NO_INPUT = -1,     /* the stream ended inside a code or field */
    RL_INFLATE_NO_ROOM = -2,      /* more output than the caller allows */
    RL_INFLATE_BAD_DATA = -3,     /* invalid block header, code tree or code */
    RL_INFLATE_BAD_DISTANCE = -4, /* a distance points before the start of the output */
    RL_INFLATE_TOO_MANY_STEPS = -5
};

typedef struct {
    const unsigned char *in;
    size_t in_length;
    size_t in_position;
    uint32_t bit_buffer;
    unsigned bit_count;
    unsigned char *out;
    size_t out_length;
    size_t out_position;
    unsigned long long steps;
    unsigned long long max_steps;
} rl_inflate_state;

/* Canonical Huffman code: number of codes per bit length and the symbols
 * sorted by code.  A symbol is decoded by walking the bit lengths and
 * checking whether the bits read so far fall into that length's code range. */
typedef struct {
    short count[RL_INFLATE_BITS + 1];
    short symbol[RL_INFLATE_SYMBOLS];
} rl_inflate_tree;

static const unsigned short rl_inflate_length_base[29] = {
    3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115,
    131, 163, 195, 227, 258
};
static const unsigned char rl_inflate_length_extra[29] = {
    0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0
};
static const unsigned short rl_inflate_distance_base[RL_INFLATE_DISTANCES] = {
    1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769,
    1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577
};
static const unsigned char rl_inflate_distance_extra[RL_INFLATE_DISTANCES] = {
    0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13
};
static const unsigned char rl_inflate_code_order[RL_INFLATE_CODE_LENGTHS] = {
    16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15
};

/* Returns the next `need` bits (at most 16, least significant bit first) or
 * a negative error.  Every call needs at least one input bit or drains the
 * bit buffer, and the step counter bounds the total number of calls, so a
 * hostile stream cannot keep the decoder busy forever. */
static int rl_inflate_bits(rl_inflate_state *s, unsigned need) {
    uint32_t value = s->bit_buffer;
    while (s->bit_count < need) {
        if (s->in_position == s->in_length) return RL_INFLATE_NO_INPUT;
        value |= (uint32_t)s->in[s->in_position++] << s->bit_count;
        s->bit_count += 8u;
    }
    if (++s->steps > s->max_steps) return RL_INFLATE_TOO_MANY_STEPS;
    s->bit_buffer = value >> need;
    s->bit_count -= need;
    return (int)(value & (((uint32_t)1 << need) - 1u));
}

/* Builds the decoding tables for `total` code lengths.  Returns the number
 * of unused codes (0 for a complete tree, > 0 for an incomplete one) or -1
 * when the lengths are over-subscribed or out of range. */
static int rl_inflate_build(rl_inflate_tree *tree, const unsigned short *lengths, unsigned total) {
    unsigned offsets[RL_INFLATE_BITS + 1];
    unsigned symbol, length;
    int left = 1;
    for (length = 0u; length <= RL_INFLATE_BITS; ++length) tree->count[length] = 0;
    for (symbol = 0u; symbol < total; ++symbol) {
        if (lengths[symbol] > RL_INFLATE_BITS) return -1;
        ++tree->count[lengths[symbol]];
    }
    for (length = 1u; length <= RL_INFLATE_BITS; ++length) {
        left <<= 1;
        left -= tree->count[length];
        if (left < 0) return -1;
    }
    offsets[1] = 0u;
    for (length = 1u; length < RL_INFLATE_BITS; ++length)
        offsets[length + 1u] = offsets[length] + (unsigned)tree->count[length];
    for (symbol = 0u; symbol < total; ++symbol) {
        length = lengths[symbol];
        if (length == 0u) continue;
        tree->symbol[offsets[length]++] = (short)symbol;
    }
    return left;
}

/* Decodes one symbol, reading the input one bit at a time. */
static int rl_inflate_decode(rl_inflate_state *s, const rl_inflate_tree *tree) {
    int code = 0, first = 0, index = 0, length;
    for (length = 1; length <= RL_INFLATE_BITS; ++length) {
        int count, bit = rl_inflate_bits(s, 1u);
        if (bit < 0) return bit;
        code |= bit;
        count = tree->count[length];
        if (code - first < count) return tree->symbol[index + (code - first)];
        index += count;
        first = (first + count) << 1;
        code <<= 1;
    }
    return RL_INFLATE_BAD_DATA;
}

/* Stored (uncompressed) block: skip to the next byte boundary, check the
 * length complement, then copy LEN bytes inside the bounds of both buffers. */
static int rl_inflate_stored(rl_inflate_state *s) {
    unsigned length, inverse;
    s->bit_buffer = 0u;
    s->bit_count = 0u;
    if (s->in_length - s->in_position < 4u) return RL_INFLATE_NO_INPUT;
    length = rl_zip_le16(s->in + s->in_position);
    inverse = rl_zip_le16(s->in + s->in_position + 2u);
    s->in_position += 4u;
    if (inverse != (~length & 0xFFFFu)) return RL_INFLATE_BAD_DATA;
    if (length > s->in_length - s->in_position) return RL_INFLATE_NO_INPUT;
    if (length > s->out_length - s->out_position) return RL_INFLATE_NO_ROOM;
    if (length > 0u) memcpy(s->out + s->out_position, s->in + s->in_position, length);
    s->in_position += length;
    s->out_position += length;
    return RL_INFLATE_OK;
}

/* Decodes literals and length/distance pairs until the end-of-block code. */
static int rl_inflate_codes(rl_inflate_state *s, const rl_inflate_tree *literals,
                            const rl_inflate_tree *distances) {
    for (;;) {
        int symbol = rl_inflate_decode(s, literals);
        if (symbol < 0) return symbol;
        if (symbol < 256) {
            if (s->out_position == s->out_length) return RL_INFLATE_NO_ROOM;
            s->out[s->out_position++] = (unsigned char)symbol;
        } else if (symbol == 256) {
            return RL_INFLATE_OK;
        } else {
            int extra, distance_symbol;
            unsigned length, distance;
            symbol -= 257;
            if (symbol >= 29) return RL_INFLATE_BAD_DATA;
            extra = rl_inflate_bits(s, rl_inflate_length_extra[symbol]);
            if (extra < 0) return extra;
            length = rl_inflate_length_base[symbol] + (unsigned)extra;
            distance_symbol = rl_inflate_decode(s, distances);
            if (distance_symbol < 0) return distance_symbol;
            if (distance_symbol >= RL_INFLATE_DISTANCES) return RL_INFLATE_BAD_DISTANCE;
            extra = rl_inflate_bits(s, rl_inflate_distance_extra[distance_symbol]);
            if (extra < 0) return extra;
            distance = rl_inflate_distance_base[distance_symbol] + (unsigned)extra;
            if (distance > s->out_position) return RL_INFLATE_BAD_DISTANCE;
            if (length > s->out_length - s->out_position) return RL_INFLATE_NO_ROOM;
            while (length-- > 0u) {
                s->out[s->out_position] = s->out[s->out_position - distance];
                ++s->out_position;
            }
        }
    }
}

/* Fixed Huffman block (BTYPE 01): the literal/length and distance codes are
 * defined by the RFC.  The distance tree is built with 32 codes so that it
 * is complete; codes 30 and 31 are rejected while decoding. */
static int rl_inflate_fixed(rl_inflate_state *s) {
    unsigned short lengths[RL_INFLATE_SYMBOLS];
    rl_inflate_tree literal_tree, distance_tree;
    unsigned symbol;
    for (symbol = 0u; symbol < 144u; ++symbol) lengths[symbol] = 8u;
    for (; symbol < 256u; ++symbol) lengths[symbol] = 9u;
    for (; symbol < 280u; ++symbol) lengths[symbol] = 7u;
    for (; symbol < 288u; ++symbol) lengths[symbol] = 8u;
    if (rl_inflate_build(&literal_tree, lengths, 288u) != 0) return RL_INFLATE_BAD_DATA;
    for (symbol = 0u; symbol < 32u; ++symbol) lengths[symbol] = 5u;
    if (rl_inflate_build(&distance_tree, lengths, 32u) != 0) return RL_INFLATE_BAD_DATA;
    return rl_inflate_codes(s, &literal_tree, &distance_tree);
}

/* Dynamic Huffman block (BTYPE 10): read the code length code, the literal
 * and distance code lengths, build both trees and decode the data.  The
 * code length tree must be complete; the data trees may be incomplete only
 * when they contain no more than one code (a single-code distance tree is
 * legal and a tree without codes can never be used). */
static int rl_inflate_dynamic(rl_inflate_state *s) {
    unsigned short lengths[RL_INFLATE_SYMBOLS + RL_INFLATE_DISTANCES];
    rl_inflate_tree code_tree, literal_tree, distance_tree;
    unsigned literal_count, distance_count, code_count, index, total;
    int value, left;
    value = rl_inflate_bits(s, 5u);
    if (value < 0) return value;
    literal_count = (unsigned)value + 257u;
    value = rl_inflate_bits(s, 5u);
    if (value < 0) return value;
    distance_count = (unsigned)value + 1u;
    value = rl_inflate_bits(s, 4u);
    if (value < 0) return value;
    code_count = (unsigned)value + 4u;
    if (literal_count > 286u || distance_count > RL_INFLATE_DISTANCES) return RL_INFLATE_BAD_DATA;
    memset(lengths, 0, sizeof(lengths));
    for (index = 0u; index < code_count; ++index) {
        value = rl_inflate_bits(s, 3u);
        if (value < 0) return value;
        lengths[rl_inflate_code_order[index]] = (unsigned short)value;   /* permuted order */
    }
    left = rl_inflate_build(&code_tree, lengths, RL_INFLATE_CODE_LENGTHS);
    if (left != 0) return RL_INFLATE_BAD_DATA;
    total = literal_count + distance_count;
    index = 0u;
    while (index < total) {
        int symbol = rl_inflate_decode(s, &code_tree);
        unsigned repeat, fill = 0u;
        if (symbol < 0) return symbol;
        if (symbol < 16) {
            lengths[index++] = (unsigned short)symbol;
            continue;
        }
        if (symbol == 16) {
            if (index == 0u) return RL_INFLATE_BAD_DATA;   /* nothing to repeat yet */
            fill = lengths[index - 1u];
            value = rl_inflate_bits(s, 2u);
            repeat = 3u;
        } else if (symbol == 17) {
            value = rl_inflate_bits(s, 3u);
            repeat = 3u;
        } else {
            value = rl_inflate_bits(s, 7u);
            repeat = 11u;
        }
        if (value < 0) return value;
        repeat += (unsigned)value;
        if (repeat > total - index) return RL_INFLATE_BAD_DATA;
        while (repeat-- > 0u) lengths[index++] = (unsigned short)fill;
    }
    if (lengths[256] == 0u) return RL_INFLATE_BAD_DATA;    /* no end-of-block code */
    left = rl_inflate_build(&literal_tree, lengths, literal_count);
    if (left < 0 || (left > 0 && literal_count - (unsigned)literal_tree.count[0] > 1u))
        return RL_INFLATE_BAD_DATA;
    left = rl_inflate_build(&distance_tree, lengths + literal_count, distance_count);
    if (left < 0 || (left > 0 && distance_count - (unsigned)distance_tree.count[0] > 1u))
        return RL_INFLATE_BAD_DATA;
    return rl_inflate_codes(s, &literal_tree, &distance_tree);
}

/* Inflates a complete raw deflate stream.  The output never exceeds
 * out_length bytes and the input is never read past in_length. */
static int rl_inflate(const unsigned char *in, size_t in_length, unsigned char *out,
                      size_t out_length, size_t *produced) {
    rl_inflate_state state;
    int last;
    state.in = in;
    state.in_length = in_length;
    state.in_position = 0u;
    state.bit_buffer = 0u;
    state.bit_count = 0u;
    state.out = out;
    state.out_length = out_length;
    state.out_position = 0u;
    state.steps = 0u;
    /* Work bound: a symbol costs at most 32 bit reads and yields at least one
     * output byte, block headers cost at most 16 reads per input bit. */
    state.max_steps = ((unsigned long long)in_length << 7) + ((unsigned long long)out_length + 16u) * 40u
                    + 1024ull;
    do {
        int kind, result;
        last = rl_inflate_bits(&state, 1u);
        if (last < 0) return last;
        kind = rl_inflate_bits(&state, 2u);
        if (kind < 0) return kind;
        if (kind == 0) result = rl_inflate_stored(&state);
        else if (kind == 1) result = rl_inflate_fixed(&state);
        else if (kind == 2) result = rl_inflate_dynamic(&state);
        else result = RL_INFLATE_BAD_DATA;
        if (result != RL_INFLATE_OK) return result;
    } while (last == 0);
    *produced = state.out_position;
    return RL_INFLATE_OK;
}

/* ------------------------------------------------------------------ */
/* Archive parsing                                                     */
/* ------------------------------------------------------------------ */

rl_zip_limits rl_zip_default_limits(void) {
    rl_zip_limits limits;
    limits.max_entries = RL_ZIP_MAX_ENTRIES;
    limits.max_file_bytes = RL_ZIP_MAX_FILE_BYTES;
    limits.max_total_bytes = RL_ZIP_MAX_TOTAL_BYTES;
    return limits;
}

/* Caller limits can only tighten the hard limits of zip.h. */
static rl_zip_limits rl_zip_clamp(const rl_zip_limits *limits) {
    rl_zip_limits result = rl_zip_default_limits();
    if (!limits) return result;
    if (limits->max_entries < result.max_entries) result.max_entries = limits->max_entries;
    if (limits->max_file_bytes >= 0 && limits->max_file_bytes < result.max_file_bytes)
        result.max_file_bytes = limits->max_file_bytes;
    if (limits->max_total_bytes >= 0 && limits->max_total_bytes < result.max_total_bytes)
        result.max_total_bytes = limits->max_total_bytes;
    return result;
}

/* Walks an extra field.  Returns 1 when it contains a ZIP64 extended
 * information field, 0 when it is clean and -1 when it is malformed. */
static int rl_zip_scan_extra(const unsigned char *extra, size_t length) {
    size_t position = 0u;
    while (position < length) {
        unsigned id, size;
        if (length - position < 4u) return -1;
        id = rl_zip_le16(extra + position);
        size = rl_zip_le16(extra + position + 2u);
        position += 4u;
        if (size > length - position) return -1;
        if (id == RL_ZIP_EXTRA_ZIP64) return 1;
        position += size;
    }
    return 0;
}

/* Parses the archive into a new handle.  *out is always NULL on return;
 * the error record receives the reason when parsing fails. */
static int rl_zip_parse(const unsigned char *data, size_t length, const rl_zip_limits *limits,
                        rl_zip **out, rl_err *e) {
    rl_zip *zip = NULL;
    size_t eocd = 0u, lowest, position, cd_end, i, name_bytes = 0u, running = 0u;
    unsigned total_entries, disk, entries_on_disk;
    unsigned long cd_size, cd_offset;
    unsigned long long total = 0u;
    int found = 0, ok = 0;

    *out = NULL;
    if (!data) return rl_fail(e, RL_E_INVAL, "ZIP archive buffer is NULL");
    if (length > RL_ZIP_MAX_ARCHIVE_BYTES)
        return rl_fail(e, RL_E_OVERFLOW, "ZIP archive is larger than the %lu byte limit",
                       (unsigned long)RL_ZIP_MAX_ARCHIVE_BYTES);
    if (length < RL_ZIP_EOCD_BYTES)
        return rl_fail(e, RL_E_INVAL, "ZIP archive is too small to contain an end of central directory record");

    /* The end of central directory record starts at most 22 + 65535 bytes
     * before the end and its comment must end exactly at the end. */
    lowest = (length - RL_ZIP_EOCD_BYTES > RL_ZIP_COMMENT_MAX)
           ? length - RL_ZIP_EOCD_BYTES - RL_ZIP_COMMENT_MAX : 0u;
    for (position = length - RL_ZIP_EOCD_BYTES; ; --position) {
        if (rl_zip_le32(data + position) == RL_ZIP_SIG_EOCD
            && (size_t)rl_zip_le16(data + position + 20u) == length - position - RL_ZIP_EOCD_BYTES) {
            eocd = position;
            found = 1;
            break;
        }
        if (position == lowest) break;
    }
    if (!found) return rl_fail(e, RL_E_INVAL, "ZIP end of central directory record not found");

    disk = rl_zip_le16(data + eocd + 4u);
    entries_on_disk = rl_zip_le16(data + eocd + 8u);
    total_entries = rl_zip_le16(data + eocd + 10u);
    cd_size = rl_zip_le32(data + eocd + 12u);
    cd_offset = rl_zip_le32(data + eocd + 16u);
    if (rl_zip_le16(data + eocd + 6u) != 0u || disk != 0u || entries_on_disk != total_entries)
        return rl_fail(e, RL_E_INVAL, "ZIP archives spanning several disks are not supported");
    if (total_entries == 0xFFFFu || cd_size == 0xFFFFFFFFu || cd_offset == 0xFFFFFFFFu)
        return rl_fail(e, RL_E_UNSUPPORTED, "ZIP64 archives are not supported");
    if (eocd >= RL_ZIP_LOCATOR64_BYTES && rl_zip_le32(data + eocd - RL_ZIP_LOCATOR64_BYTES) == RL_ZIP_SIG_LOCATOR64)
        return rl_fail(e, RL_E_UNSUPPORTED, "ZIP64 archives are not supported");
    if (eocd >= RL_ZIP_EOCD64_BYTES && rl_zip_le32(data + eocd - RL_ZIP_EOCD64_BYTES) == RL_ZIP_SIG_EOCD64)
        return rl_fail(e, RL_E_UNSUPPORTED, "ZIP64 archives are not supported");
    if (cd_offset > eocd || cd_size > eocd - cd_offset)
        return rl_fail(e, RL_E_INVAL, "ZIP central directory lies outside the archive");
    if (total_entries > limits->max_entries)
        return rl_fail(e, RL_E_OVERFLOW, "ZIP archive has more entries than the %lu entry limit",
                       (unsigned long)limits->max_entries);
    if (cd_size / RL_ZIP_CENTRAL_BYTES < total_entries)
        return rl_fail(e, RL_E_INVAL, "ZIP central directory is too small for its entry count");
    cd_end = (size_t)(cd_offset + cd_size);

    zip = (rl_zip *)calloc(1u, sizeof(*zip));
    if (!zip) return rl_fail(e, RL_E_NOMEM, "Out of memory");
    zip->data = data;
    zip->length = length;
    zip->limits = *limits;
    /* total_entries is bounded by max_entries, so this product cannot overflow.
     * One record is reserved even for an empty archive so that the entry
     * table is never a null pointer after this point. */
    zip->entries = (rl_zip_entry_record *)calloc(total_entries > 0u ? total_entries : 1u, sizeof(rl_zip_entry_record));
    if (!zip->entries) { ok = rl_fail(e, RL_E_NOMEM, "Out of memory"); goto done; }

    position = (size_t)cd_offset;
    for (i = 0u; i < total_entries; ++i) {
        const unsigned char *header;
        rl_zip_entry_record *entry = &zip->entries[i];
        unsigned name_length, extra_length, comment_length, method, flags, disk_start;
        unsigned lh_flags, lh_method, lh_name_length, lh_extra_length;
        uint32_t crc, compressed, uncompressed, attributes, local_offset;
        unsigned long long record_end, local, local_total, data_offset;
        int extra;

        if (RL_ZIP_CENTRAL_BYTES > cd_end - position) {
            ok = rl_fail(e, RL_E_INVAL, "ZIP central directory is truncated");
            goto done;
        }
        header = data + position;
        if (rl_zip_le32(header) != RL_ZIP_SIG_CENTRAL) {
            ok = rl_fail(e, RL_E_INVAL, "ZIP central directory header %lu has an invalid signature",
                         (unsigned long)i);
            goto done;
        }
        flags = rl_zip_le16(header + 8u);
        method = rl_zip_le16(header + 10u);
        crc = rl_zip_le32(header + 16u);
        compressed = rl_zip_le32(header + 20u);
        uncompressed = rl_zip_le32(header + 24u);
        name_length = rl_zip_le16(header + 28u);
        extra_length = rl_zip_le16(header + 30u);
        comment_length = rl_zip_le16(header + 32u);
        disk_start = rl_zip_le16(header + 34u);
        attributes = rl_zip_le32(header + 38u);
        local_offset = rl_zip_le32(header + 42u);
        record_end = (unsigned long long)position + RL_ZIP_CENTRAL_BYTES + name_length + extra_length + comment_length;
        if (record_end > cd_end) {
            ok = rl_fail(e, RL_E_INVAL, "ZIP central directory entry %lu runs past the directory",
                         (unsigned long)i);
            goto done;
        }
        if (disk_start != 0u) {
            ok = rl_fail(e, RL_E_INVAL, "ZIP entry %lu starts on another disk", (unsigned long)i);
            goto done;
        }
        if (name_length == 0u) {
            ok = rl_fail(e, RL_E_INVAL, "ZIP entry %lu has an empty name", (unsigned long)i);
            goto done;
        }
        if (name_length > RL_ZIP_MAX_NAME_BYTES) {
            ok = rl_fail(e, RL_E_OVERFLOW, "ZIP entry %lu has a name longer than %lu bytes", (unsigned long)i,
                         (unsigned long)RL_ZIP_MAX_NAME_BYTES);
            goto done;
        }
        if (compressed == 0xFFFFFFFFu || uncompressed == 0xFFFFFFFFu || local_offset == 0xFFFFFFFFu) {
            ok = rl_fail(e, RL_E_UNSUPPORTED, "ZIP64 archives are not supported");
            goto done;
        }
        extra = rl_zip_scan_extra(header + RL_ZIP_CENTRAL_BYTES + name_length, extra_length);
        if (extra < 0) {
            ok = rl_fail(e, RL_E_INVAL, "ZIP entry %lu has a malformed extra field", (unsigned long)i);
            goto done;
        }
        if (extra > 0) {
            ok = rl_fail(e, RL_E_UNSUPPORTED, "ZIP64 archives are not supported");
            goto done;
        }
        if (memchr(header + RL_ZIP_CENTRAL_BYTES, 0, name_length) != NULL) {
            ok = rl_fail(e, RL_E_INVAL, "ZIP entry %lu has a NUL byte in its name", (unsigned long)i);
            goto done;
        }
        if (uncompressed > (unsigned long long)limits->max_file_bytes) {
            ok = rl_fail(e, RL_E_OVERFLOW, "ZIP entry %lu is larger than the %lu byte per-file limit",
                         (unsigned long)i, (unsigned long)limits->max_file_bytes);
            goto done;
        }
        total += uncompressed;
        if (total > (unsigned long long)limits->max_total_bytes) {
            ok = rl_fail(e, RL_E_OVERFLOW, "ZIP archive expands to more than the %lu byte total limit",
                         (unsigned long)limits->max_total_bytes);
            goto done;
        }

        /* The local header must agree with the central directory. */
        local = local_offset;
        if (local > length || RL_ZIP_LOCAL_BYTES > length - (size_t)local) {
            ok = rl_fail(e, RL_E_INVAL, "ZIP entry %lu has no local header inside the archive",
                         (unsigned long)i);
            goto done;
        }
        header = data + local;
        if (rl_zip_le32(header) != RL_ZIP_SIG_LOCAL) {
            ok = rl_fail(e, RL_E_INVAL, "ZIP entry %lu has an invalid local header signature",
                         (unsigned long)i);
            goto done;
        }
        lh_flags = rl_zip_le16(header + 6u);
        lh_method = rl_zip_le16(header + 8u);
        lh_name_length = rl_zip_le16(header + 26u);
        lh_extra_length = rl_zip_le16(header + 28u);
        local_total = RL_ZIP_LOCAL_BYTES + lh_name_length + lh_extra_length;
        if (local_total > length - (size_t)local) {
            ok = rl_fail(e, RL_E_INVAL, "ZIP entry %lu has a truncated local header", (unsigned long)i);
            goto done;
        }
        if (rl_zip_le32(header + 18u) == 0xFFFFFFFFu || rl_zip_le32(header + 22u) == 0xFFFFFFFFu) {
            ok = rl_fail(e, RL_E_UNSUPPORTED, "ZIP64 archives are not supported");
            goto done;
        }
        if (lh_name_length != name_length
            || memcmp(header + RL_ZIP_LOCAL_BYTES, data + position + RL_ZIP_CENTRAL_BYTES, name_length) != 0) {
            ok = rl_fail(e, RL_E_INVAL, "ZIP entry %lu: local header name differs from the central directory",
                         (unsigned long)i);
            goto done;
        }
        if (lh_method != method) {
            ok = rl_fail(e, RL_E_INVAL, "ZIP entry %lu: local header method differs from the central directory",
                         (unsigned long)i);
            goto done;
        }
        if (!(flags & RL_ZIP_FLAG_DESCRIPTOR) && !(lh_flags & RL_ZIP_FLAG_DESCRIPTOR)
            && (rl_zip_le32(header + 14u) != crc || rl_zip_le32(header + 18u) != compressed
                || rl_zip_le32(header + 22u) != uncompressed)) {
            ok = rl_fail(e, RL_E_INVAL, "ZIP entry %lu: local header sizes or CRC differ from the central directory",
                         (unsigned long)i);
            goto done;
        }
        extra = rl_zip_scan_extra(header + RL_ZIP_LOCAL_BYTES + lh_name_length, lh_extra_length);
        if (extra < 0) {
            ok = rl_fail(e, RL_E_INVAL, "ZIP entry %lu has a malformed local extra field", (unsigned long)i);
            goto done;
        }
        if (extra > 0) {
            ok = rl_fail(e, RL_E_UNSUPPORTED, "ZIP64 archives are not supported");
            goto done;
        }
        data_offset = local + local_total;
        if (data_offset > length || compressed > length - (size_t)data_offset) {
            ok = rl_fail(e, RL_E_INVAL, "ZIP entry %lu has data outside the archive", (unsigned long)i);
            goto done;
        }

        entry->name_offset = position;   /* temporary: the central header position */
        entry->name_length = name_length;
        entry->data_offset = data_offset;
        entry->compressed_size = compressed;
        entry->uncompressed_size = uncompressed;
        entry->crc32 = crc;
        entry->attributes = attributes;
        entry->method = method;
        entry->flags = flags;
        name_bytes += name_length + 1u;
        position = (size_t)record_end;
    }
    if (position != cd_end) {
        ok = rl_fail(e, RL_E_INVAL, "ZIP central directory has trailing data");
        goto done;
    }

    /* Copy the names into one NUL-terminated arena. */
    zip->names = (char *)malloc(name_bytes > 0u ? name_bytes : 1u);
    if (!zip->names) { ok = rl_fail(e, RL_E_NOMEM, "Out of memory"); goto done; }
    for (i = 0u; i < total_entries; ++i) {
        rl_zip_entry_record *entry = &zip->entries[i];
        const unsigned char *name = data + (size_t)entry->name_offset + RL_ZIP_CENTRAL_BYTES;
        memcpy(zip->names + running, name, entry->name_length);
        zip->names[running + entry->name_length] = '\0';
        entry->name_offset = running;
        running += entry->name_length + 1u;
    }
    zip->count = total_entries;
    zip->total_uncompressed = total;
    *out = zip;
    return 1;

done:
    if (zip) {
        free(zip->entries);
        free(zip->names);
        free(zip);
    }
    return ok;
}

rl_zip *rl_zip_open(const unsigned char *data, size_t length, const rl_zip_limits *limits) {
    rl_zip_limits clamped = rl_zip_clamp(limits);
    rl_zip *zip = NULL;
    rl_zip_parse(data, length, &clamped, &zip, NULL);
    return zip;
}

rl_zip *rl_zip_open_memory(const unsigned char *data, size_t length) {
    return rl_zip_open(data, length, NULL);
}

void rl_zip_close(rl_zip *zip) {
    if (!zip) return;
    free(zip->entries);
    free(zip->names);
    free(zip);
}

size_t rl_zip_count(const rl_zip *zip) {
    return zip ? zip->count : 0u;
}

/* ------------------------------------------------------------------ */
/* Entry policy                                                        */
/* ------------------------------------------------------------------ */

/* Validates name[0..length) on a NUL-terminated copy.  Names are taken as
 * stored: only forward slashes separate components, and every component
 * must survive rl_safe_relative_path.  `label` identifies the entry in
 * error messages; the name itself is not echoed because it is untrusted. */
static int rl_zip_name_check(const char *name, size_t length, const char *label, rl_err *e) {
    char copy[RL_ZIP_MAX_NAME_BYTES + 1];
    size_t i, start;
    if (length == 0u) return rl_fail(e, RL_E_INVAL, "ZIP %s has an empty name", label);
    if (length > RL_RELATIVE_PATH_MAX)
        return rl_fail(e, RL_E_INVAL, "ZIP %s has a name longer than %d bytes", label, RL_RELATIVE_PATH_MAX);
    if (!rl_utf8_valid(name, length))
        return rl_fail(e, RL_E_INVAL, "ZIP %s has a name that is not valid UTF-8", label);
    memcpy(copy, name, length);
    copy[length] = '\0';
    if (copy[0] == '/' || copy[0] == '\\')
        return rl_fail(e, RL_E_INVAL, "ZIP %s has an absolute name", label);
    if (length >= 2u && ((copy[0] >= 'A' && copy[0] <= 'Z') || (copy[0] >= 'a' && copy[0] <= 'z'))
        && copy[1] == ':')
        return rl_fail(e, RL_E_INVAL, "ZIP %s has a name that starts with a drive letter", label);
    for (i = 0u; i < length; ++i)
        if (copy[i] == '\\') return rl_fail(e, RL_E_INVAL, "ZIP %s has a name containing a backslash", label);
    start = 0u;
    for (i = 0u; i <= length; ++i) {
        size_t component;
        if (i < length && copy[i] != '/') continue;
        component = i - start;
        if (component == 0u)
            return rl_fail(e, RL_E_INVAL, "ZIP %s has a name with an empty path component", label);
        if ((component == 1u && copy[start] == '.')
            || (component == 2u && copy[start] == '.' && copy[start + 1u] == '.'))
            return rl_fail(e, RL_E_INVAL, "ZIP %s has a name containing a '.' or '..' component", label);
        start = i + 1u;
    }
    if (!rl_safe_relative_path(copy))
        return rl_fail(e, RL_E_INVAL, "ZIP %s has a name that is not a safe relative path", label);
    return 1;
}

int rl_zip_entry(const rl_zip *zip, size_t index, rl_zip_entry_info *info, rl_err *e) {
    const rl_zip_entry_record *entry;
    const char *name;
    unsigned mode;
    size_t length, check_length;
    int is_directory;
    char label[32];

    if (!zip || !info) return rl_fail(e, RL_E_INVAL, "ZIP archive or entry info pointer is NULL");
    if (index >= zip->count)
        return rl_fail(e, RL_E_INVAL, "ZIP entry index %lu is out of range (%lu entries)",
                       (unsigned long)index, (unsigned long)zip->count);
    entry = &zip->entries[index];
    rl_snprintf(label, sizeof(label), "entry %lu", (unsigned long)index);
    name = zip->names + entry->name_offset;
    length = entry->name_length;

    /* Defence in depth: the limits were already enforced while parsing. */
    if (entry->uncompressed_size > (unsigned long long)zip->limits.max_file_bytes)
        return rl_fail(e, RL_E_OVERFLOW, "ZIP entry %s is larger than the per-file limit", name);
    if (zip->total_uncompressed > (unsigned long long)zip->limits.max_total_bytes)
        return rl_fail(e, RL_E_OVERFLOW, "ZIP archive expands beyond the total size limit");
    if (entry->data_offset > zip->length || entry->compressed_size > zip->length - (size_t)entry->data_offset)
        return rl_fail(e, RL_E_INVAL, "ZIP entry %s has data outside the archive", name);

    mode = (entry->attributes >> 16) & RL_ZIP_UNIX_TYPE;
    if (mode == RL_ZIP_UNIX_LINK)
        return rl_fail(e, RL_E_UNSUPPORTED, "ZIP entry %s is a symbolic link", name);
    is_directory = (length > 0u && name[length - 1u] == '/')
                || (entry->attributes & RL_ZIP_DOS_DIRECTORY) != 0u
                || mode == RL_ZIP_UNIX_DIRECTORY;
    if (!is_directory && mode != 0u && mode != RL_ZIP_UNIX_FILE)
        return rl_fail(e, RL_E_UNSUPPORTED, "ZIP entry %s is a special file", name);

    check_length = length;
    if (is_directory && check_length > 0u && name[check_length - 1u] == '/') --check_length;
    if (!rl_zip_name_check(name, check_length, label, e)) return 0;

    if (!is_directory) {
        if (entry->method != 0u && entry->method != 8u)
            return rl_fail(e, RL_E_UNSUPPORTED, "ZIP entry %s uses unsupported compression method %lu",
                           name, (unsigned long)entry->method);
        if ((entry->flags & RL_ZIP_FLAG_ENCRYPTED) != 0u || (entry->flags & RL_ZIP_FLAG_STRONG) != 0u)
            return rl_fail(e, RL_E_UNSUPPORTED, "ZIP entry %s is encrypted", name);
        if ((entry->flags & RL_ZIP_FLAG_MASKED) != 0u)
            return rl_fail(e, RL_E_UNSUPPORTED, "ZIP entry %s has masked header values", name);
    }

    info->name = name;
    info->is_directory = is_directory;
    info->method = (int)entry->method;
    info->crc32 = (unsigned long)entry->crc32;
    info->compressed_size = (long long)entry->compressed_size;
    info->uncompressed_size = (long long)entry->uncompressed_size;
    return 1;
}

/* ------------------------------------------------------------------ */
/* Extraction                                                          */
/* ------------------------------------------------------------------ */

int rl_zip_extract(const rl_zip *zip, size_t index, unsigned char *out, size_t capacity,
                   size_t *out_length, rl_err *e) {
    rl_zip_entry_info info;
    const rl_zip_entry_record *entry;
    unsigned long long size;
    size_t produced = 0u;

    if (out_length) *out_length = 0u;
    if (!rl_zip_entry(zip, index, &info, e)) return 0;
    entry = &zip->entries[index];
    if (info.is_directory)
        return rl_fail(e, RL_E_UNSUPPORTED, "ZIP entry %s is a directory", info.name);
    size = entry->uncompressed_size;
    if (size > (unsigned long long)capacity)
        return rl_fail(e, RL_E_OVERFLOW, "Output buffer is too small for %s (%lu of %lu bytes)",
                       info.name, (unsigned long)size, (unsigned long)capacity);
    if (size > 0u && !out)
        return rl_fail(e, RL_E_INVAL, "Output buffer is NULL for %s", info.name);

    if (entry->method == 0u) {
        if (entry->compressed_size != size)
            return rl_fail(e, RL_E_CHECKSUM, "ZIP entry %s: stored size does not match its declared size",
                           info.name);
        if (size > 0u) memcpy(out, zip->data + (size_t)entry->data_offset, (size_t)size);
        produced = (size_t)size;
    } else {
        int result = rl_inflate(zip->data + (size_t)entry->data_offset, (size_t)entry->compressed_size,
                                out, (size_t)size, &produced);
        if (result == RL_INFLATE_TOO_MANY_STEPS)
            return rl_fail(e, RL_E_OVERFLOW, "ZIP entry %s exceeds the inflate work limit", info.name);
        if (result == RL_INFLATE_NO_ROOM)
            return rl_fail(e, RL_E_CHECKSUM, "ZIP entry %s expands to more than its declared size", info.name);
        if (result != RL_INFLATE_OK)
            return rl_fail(e, RL_E_CHECKSUM, "ZIP entry %s has corrupt deflate data (error %d)",
                           info.name, result);
    }
    if ((unsigned long long)produced != size)
        return rl_fail(e, RL_E_CHECKSUM, "ZIP entry %s expanded to %lu bytes instead of %lu",
                       info.name, (unsigned long)produced, (unsigned long)size);
    if (rl_zip_crc32(out, produced) != entry->crc32)
        return rl_fail(e, RL_E_CHECKSUM, "ZIP entry %s failed its CRC-32 check", info.name);
    if (out_length) *out_length = produced;
    return 1;
}

static int rl_zip_excluded(const rl_zip_extract_options *options, const char *name) {
    size_t i;
    if (!options || !options->exclude) return 0;
    for (i = 0u; i < options->exclude_count; ++i) {
        const char *prefix = options->exclude[i];
        if (prefix && strncmp(name, prefix, strlen(prefix)) == 0) return 1;
    }
    return 0;
}

int rl_zip_extract_tree(const unsigned char *data, size_t length, const char *root,
                        const rl_zip_extract_options *options, size_t *extracted, rl_err *e) {
    rl_zip *zip;
    rl_zip_entry_info info;
    char prefix[RL_FS_PATH_MAX], destination[RL_FS_PATH_MAX], parent[RL_ZIP_MAX_NAME_BYTES + 1];
    size_t root_length, i, count = 0u;
    int ok = 1;

    if (extracted) *extracted = 0u;
    if (!root || !*root) return rl_fail(e, RL_E_INVAL, "Extraction root is empty");
    root_length = strlen(root);
    if (root_length + 2u > sizeof(prefix)) return rl_fail(e, RL_E_INVAL, "Extraction root is too long");
    memcpy(prefix, root, root_length + 1u);
    /* rl_path_join adds a backslash of its own unless the root already ends
     * with a separator, so end the prefix with the platform separator. */
    if (prefix[root_length - 1u] != '\\' && prefix[root_length - 1u] != '/') {
        prefix[root_length++] = RL_ZIP_SEPARATOR;
        prefix[root_length] = '\0';
    }

    zip = rl_zip_open(data, length, NULL);
    if (!zip) return rl_fail(e, RL_E_INVAL, "ZIP archive is malformed, unsupported or over a limit");
    /* Every entry is validated before anything is written. */
    for (i = 0u; i < zip->count; ++i) {
        if (!rl_zip_entry(zip, i, &info, e)) { ok = 0; goto done; }
    }
    if (!rl_fs_mkdir_parents(root, e)) { ok = 0; goto done; }

    for (i = 0u; i < zip->count; ++i) {
        unsigned char *buffer;
        rl_fs_file *file = NULL;
        size_t produced = 0u, size, slash;
        if (!rl_zip_entry(zip, i, &info, e)) { ok = 0; break; }
        if (!info.name) { ok = rl_fail(e, RL_E_INVAL, "ZIP entry %lu has no name", (unsigned long)i); break; }
        if (info.is_directory || rl_zip_excluded(options, info.name)) continue;
        size = (size_t)info.uncompressed_size;   /* bounded by max_file_bytes */
        buffer = (unsigned char *)malloc(size > 0u ? size : 1u);
        if (!buffer) { ok = rl_fail(e, RL_E_NOMEM, "Out of memory while extracting %s", info.name); break; }
        if (!rl_zip_extract(zip, i, buffer, size, &produced, e)) { free(buffer); ok = 0; break; }
        if (!rl_path_join(prefix, info.name, destination, sizeof(destination))) {
            ok = rl_fail(e, RL_E_OVERFLOW, "Destination path is too long for %s", info.name);
            free(buffer);
            break;
        }
        slash = strlen(info.name);
        while (slash > 0u && info.name[slash - 1u] != '/') --slash;
        if (slash > 0u) {
            memcpy(parent, info.name, slash - 1u);
            parent[slash - 1u] = '\0';
            if (!rl_path_join(prefix, parent, destination, sizeof(destination))
                || !rl_fs_mkdir_parents(destination, e)) {
                if (e && e->code == RL_OK)
                    ok = rl_fail(e, RL_E_OVERFLOW, "Destination path is too long for %s", info.name);
                else ok = 0;
                free(buffer);
                break;
            }
            if (!rl_path_join(prefix, info.name, destination, sizeof(destination))) {
                ok = rl_fail(e, RL_E_OVERFLOW, "Destination path is too long for %s", info.name);
                free(buffer);
                break;
            }
        }
        if (!rl_fs_open_write(destination, &file, e)) { free(buffer); ok = 0; break; }
        ok = rl_fs_write(file, buffer, produced, e) && rl_fs_sync(file, e);
        rl_fs_close(file);
        free(buffer);
        if (!ok) break;
        ++count;
    }

done:
    rl_zip_close(zip);
    if (ok && extracted) *extracted = count;
    return ok;
}
