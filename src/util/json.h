#ifndef RETROLAUNCH_JSON_H
#define RETROLAUNCH_JSON_H

#include <stddef.h>

/*
 * Bounded DOM JSON parser (RFC 8259).
 *
 * The document is parsed into a flat node table plus a string arena, so no
 * structure is ever allocated from an untrusted declared length. Every limit
 * below is enforced while parsing; exceeding one is an error, never a silent
 * truncation. Malformed input, duplicate object keys, invalid UTF-8, lone
 * surrogates and control characters in strings are rejected.
 */

typedef enum {
    RL_JSON_MISSING = 0,   /* no node (returned for invalid references) */
    RL_JSON_NULL,
    RL_JSON_BOOL,
    RL_JSON_NUMBER,
    RL_JSON_STRING,
    RL_JSON_ARRAY,
    RL_JSON_OBJECT
} rl_json_type;

typedef struct rl_json_doc rl_json_doc;

/* Index into the node table. RL_JSON_NONE means "no such node". */
typedef long rl_json_ref;
#define RL_JSON_NONE ((rl_json_ref)-1)

typedef struct {
    size_t max_input_bytes;   /* document size; default 8 MiB */
    size_t max_nodes;         /* default 400000 */
    size_t max_string_bytes;  /* decoded strings + keys; default 16 MiB */
    size_t max_depth;         /* default 64 */
} rl_json_limits;

#define RL_JSON_DEFAULT_INPUT (8u * 1024u * 1024u)
#define RL_JSON_DEFAULT_NODES 400000u
#define RL_JSON_DEFAULT_STRINGS (16u * 1024u * 1024u)
#define RL_JSON_DEFAULT_DEPTH 64u

/* Returns NULL when the document is malformed or exceeds a limit. */
rl_json_doc *rl_json_parse(const char *text, size_t length);
rl_json_doc *rl_json_parse_limited(const char *text, size_t length, const rl_json_limits *limits);
void rl_json_free(rl_json_doc *doc);

rl_json_ref rl_json_root(const rl_json_doc *doc);
rl_json_type rl_json_kind(const rl_json_doc *doc, rl_json_ref ref);
int rl_json_is(const rl_json_doc *doc, rl_json_ref ref, rl_json_type type);

/* NULL when the node is not a string. *length may be NULL. */
const char *rl_json_string(const rl_json_doc *doc, rl_json_ref ref, size_t *length);
/* Succeed only for numbers that are integral and fit in a long long. */
int rl_json_int(const rl_json_doc *doc, rl_json_ref ref, long long *out);
int rl_json_double(const rl_json_doc *doc, rl_json_ref ref, double *out);
int rl_json_bool(const rl_json_doc *doc, rl_json_ref ref, int *out);

/* Number of array items or object members; 0 for other types. */
size_t rl_json_count(const rl_json_doc *doc, rl_json_ref ref);
/* Array item; RL_JSON_NONE when out of range. */
rl_json_ref rl_json_item(const rl_json_doc *doc, rl_json_ref array, size_t index);
/* Object member value; RL_JSON_NONE when out of range. */
rl_json_ref rl_json_member(const rl_json_doc *doc, rl_json_ref object, size_t index);
/* Key of member index; NULL when out of range. */
const char *rl_json_key(const rl_json_doc *doc, rl_json_ref object, size_t index, size_t *length);
/* Member value by key; RL_JSON_NONE when absent or when object is not an object. */
rl_json_ref rl_json_get(const rl_json_doc *doc, rl_json_ref object, const char *key);

int rl_json_get_string(const rl_json_doc *doc, rl_json_ref object, const char *key,
                       const char **out, size_t *length);
int rl_json_get_int(const rl_json_doc *doc, rl_json_ref object, const char *key, long long *out);

#endif
