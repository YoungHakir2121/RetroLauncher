#include "json.h"

#include <float.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32) && !defined(_UCRT)
/* MinGW-w64 redirects strtod to its own decimal conversion library, which is
 * distributed as object code containing tzcnt encodings that the Pentium III
 * instruction audit rejects. MSVCRT, the C runtime Windows XP ships, exports
 * strtod as well; bind to that one. The number text handed to strtod has
 * already been validated against the JSON grammar, so MSVCRT's extensions
 * (hexadecimal floats, INF/NAN words) are unreachable, and non-finite results
 * are rejected by the caller. */
#undef strtod
double __cdecl strtod(const char *nptr, char **endptr);
#endif

typedef struct {
    unsigned char type;
    unsigned char is_int;
    long long integer;
    double number;
    long text;   /* arena offset of the string value, or -1 */
    long length; /* string length in bytes */
    long key;    /* arena offset of the object-member key, or -1 */
    long key_length;
    long first, last, next, prev;
} rl_json_node;

struct rl_json_doc {
    rl_json_node *nodes;
    size_t node_count;
    size_t node_capacity;
    char *arena;
    size_t arena_length;
    size_t arena_capacity;
    rl_json_limits limits;
    rl_json_ref root;
};

typedef struct {
    const char *text;
    size_t length;
    size_t position;
    int failed; /* 0 ok, 1 syntax, 2 limit, 3 memory */
} rl_parser;

static void rl_skip_ws(rl_parser *p) {
    while (p->position < p->length) {
        char c = p->text[p->position];
        if (c != ' ' && c != '\t' && c != '\n' && c != '\r') break;
        ++p->position;
    }
}

static int rl_arena_reserve(rl_json_doc *doc, size_t extra) {
    if (doc->arena_length + extra <= doc->arena_capacity) return 1;
    {
        size_t needed = doc->arena_length + extra;
        size_t capacity = doc->arena_capacity ? doc->arena_capacity : 1024u;
        char *grown;
        if (capacity > doc->limits.max_string_bytes) capacity = doc->limits.max_string_bytes;
        while (capacity < needed) {
            if (capacity > doc->limits.max_string_bytes / 2u) { capacity = needed; break; }
            capacity *= 2u;
        }
        if (capacity > doc->limits.max_string_bytes) return 0;
        grown = (char *)realloc(doc->arena, capacity);
        if (!grown) return 0;
        doc->arena = grown;
        doc->arena_capacity = capacity;
    }
    return 1;
}

static int rl_arena_put(rl_json_doc *doc, const char *data, size_t length, long *offset) {
    if (!rl_arena_reserve(doc, length)) return 0;
    *offset = (long)doc->arena_length;
    if (length) memcpy(doc->arena + doc->arena_length, data, length);
    doc->arena_length += length;
    return 1;
}

static rl_json_ref rl_node_new(rl_json_doc *doc, rl_json_type type) {
    rl_json_node *node;
    if (doc->node_count >= doc->limits.max_nodes) return RL_JSON_NONE;
    if (doc->node_count == doc->node_capacity) {
        size_t capacity = doc->node_capacity ? doc->node_capacity * 2u : 256u;
        rl_json_node *grown;
        if (capacity > doc->limits.max_nodes) capacity = doc->limits.max_nodes;
        grown = (rl_json_node *)realloc(doc->nodes, capacity * sizeof(*grown));
        if (!grown) return RL_JSON_NONE;
        doc->nodes = grown;
        doc->node_capacity = capacity;
    }
    node = &doc->nodes[doc->node_count];
    memset(node, 0, sizeof(*node));
    node->type = (unsigned char)type;
    node->text = -1;
    node->key = -1;
    node->first = RL_JSON_NONE;
    node->last = RL_JSON_NONE;
    node->next = RL_JSON_NONE;
    node->prev = RL_JSON_NONE;
    return (rl_json_ref)doc->node_count++;
}

static void rl_node_link(rl_json_doc *doc, rl_json_ref parent, rl_json_ref child) {
    rl_json_node *p = &doc->nodes[parent];
    rl_json_node *c = &doc->nodes[child];
    c->prev = p->last;
    if (p->last != RL_JSON_NONE) doc->nodes[p->last].next = child;
    else p->first = child;
    p->last = child;
}

/* Decodes one UTF-8 sequence. Returns 1 on success. */
static int rl_utf8_decode(const char *s, size_t available, unsigned *cp, size_t *used) {
    unsigned char c = (unsigned char)s[0];
    size_t extra;
    unsigned value, lowest;
    size_t i;
    if (c < 0x80u) { *cp = c; *used = 1u; return 1; }
    if (c >= 0xC2u && c <= 0xDFu) { value = c & 0x1Fu; extra = 1u; lowest = 0x80u; }
    else if (c >= 0xE0u && c <= 0xEFu) { value = c & 0x0Fu; extra = 2u; lowest = 0x800u; }
    else if (c >= 0xF0u && c <= 0xF4u) { value = c & 0x07u; extra = 3u; lowest = 0x10000u; }
    else return 0;
    if (available < extra + 1u) return 0;
    for (i = 1u; i <= extra; ++i) {
        unsigned char cc = (unsigned char)s[i];
        if ((cc & 0xC0u) != 0x80u) return 0;
        value = (value << 6) | (cc & 0x3Fu);
    }
    if (value < lowest || value > 0x10FFFFu || (value >= 0xD800u && value <= 0xDFFFu)) return 0;
    *cp = value;
    *used = extra + 1u;
    return 1;
}

static int rl_utf8_encode(unsigned cp, char out[4]) {
    if (cp < 0x80u) { out[0] = (char)cp; return 1; }
    if (cp < 0x800u) {
        out[0] = (char)(0xC0u | (cp >> 6));
        out[1] = (char)(0x80u | (cp & 0x3Fu));
        return 2;
    }
    if (cp < 0x10000u) {
        out[0] = (char)(0xE0u | (cp >> 12));
        out[1] = (char)(0x80u | ((cp >> 6) & 0x3Fu));
        out[2] = (char)(0x80u | (cp & 0x3Fu));
        return 3;
    }
    out[0] = (char)(0xF0u | (cp >> 18));
    out[1] = (char)(0x80u | ((cp >> 12) & 0x3Fu));
    out[2] = (char)(0x80u | ((cp >> 6) & 0x3Fu));
    out[3] = (char)(0x80u | (cp & 0x3Fu));
    return 4;
}

static int rl_hex4(const char *s, unsigned *value) {
    unsigned result = 0u;
    size_t i;
    for (i = 0u; i < 4u; ++i) {
        char c = s[i];
        unsigned digit;
        if (c >= '0' && c <= '9') digit = (unsigned)(c - '0');
        else if (c >= 'a' && c <= 'f') digit = (unsigned)(c - 'a') + 10u;
        else if (c >= 'A' && c <= 'F') digit = (unsigned)(c - 'A') + 10u;
        else return 0;
        result = result * 16u + digit;
    }
    *value = result;
    return 1;
}

static int rl_parse_string(rl_parser *p, rl_json_doc *doc, long *offset, long *length) {
    size_t start_offset;
    long scratch_offset = 0;
    if (!rl_arena_reserve(doc, 1u)) { p->failed = 2; return 0; }
    start_offset = doc->arena_length;
    ++p->position; /* opening quote */
    for (;;) {
        if (p->position >= p->length) { p->failed = 1; return 0; }
        {
            char c = p->text[p->position];
            if (c == '"') { ++p->position; break; }
            if ((unsigned char)c < 0x20u) { p->failed = 1; return 0; }
            if (c == '\\') {
                char decoded[4];
                int count = 1;
                if (p->position + 1u >= p->length) { p->failed = 1; return 0; }
                switch (p->text[p->position + 1u]) {
                case '"': decoded[0] = '"'; break;
                case '\\': decoded[0] = '\\'; break;
                case '/': decoded[0] = '/'; break;
                case 'b': decoded[0] = '\b'; break;
                case 'f': decoded[0] = '\f'; break;
                case 'n': decoded[0] = '\n'; break;
                case 'r': decoded[0] = '\r'; break;
                case 't': decoded[0] = '\t'; break;
                case 'u': {
                    unsigned cp;
                    if (p->position + 6u > p->length || !rl_hex4(p->text + p->position + 2u, &cp)) { p->failed = 1; return 0; }
                    if (cp >= 0xD800u && cp <= 0xDBFFu) {
                        unsigned low;
                        if (p->position + 12u > p->length || p->text[p->position + 6u] != '\\'
                            || p->text[p->position + 7u] != 'u'
                            || !rl_hex4(p->text + p->position + 8u, &low)
                            || low < 0xDC00u || low > 0xDFFFu) { p->failed = 1; return 0; }
                        cp = 0x10000u + ((cp - 0xD800u) << 10) + (low - 0xDC00u);
                        p->position += 6u;
                    } else if (cp >= 0xDC00u && cp <= 0xDFFFu) {
                        p->failed = 1;
                        return 0;
                    }
                    count = rl_utf8_encode(cp, decoded);
                    p->position += 4u;
                    break;
                }
                default: p->failed = 1; return 0;
                }
                if (!rl_arena_put(doc, decoded, (size_t)count, &scratch_offset)) { p->failed = 2; return 0; }
                p->position += 2u;
                continue;
            }
            {
                /* Raw UTF-8 sequence. */
                const char *s = p->text + p->position;
                unsigned cp;
                size_t used;
                long written;
                if (!rl_utf8_decode(s, p->length - p->position, &cp, &used)) { p->failed = 1; return 0; }
                if (!rl_arena_put(doc, s, used, &written)) { p->failed = 2; return 0; }
                p->position += used;
            }
        }
    }
    /* Strings are length-delimited and additionally NUL-terminated so callers
       can use strlen/strcmp safely. */
    if (!rl_arena_reserve(doc, 1u)) { p->failed = 2; return 0; }
    doc->arena[doc->arena_length++] = '\0';
    *offset = (long)start_offset;
    *length = (long)(doc->arena_length - start_offset - 1u);
    return 1;
}

static int rl_parse_number(rl_parser *p, rl_json_doc *doc, rl_json_ref *out) {
    size_t start = p->position;
    size_t end;
    int negative = 0, is_int = 1;
    unsigned long long magnitude = 0u;
    int overflow = 0;
    rl_json_ref ref;
    if (p->position < p->length && p->text[p->position] == '-') { negative = 1; ++p->position; }
    if (p->position >= p->length) { p->failed = 1; return 0; }
    if (p->text[p->position] == '0') ++p->position;
    else if (p->text[p->position] >= '1' && p->text[p->position] <= '9') {
        while (p->position < p->length && p->text[p->position] >= '0' && p->text[p->position] <= '9') {
            unsigned digit = (unsigned)(p->text[p->position] - '0');
            if (magnitude > (0xFFFFFFFFFFFFFFFFull - digit) / 10u) overflow = 1;
            else magnitude = magnitude * 10u + digit;
            ++p->position;
        }
    } else { p->failed = 1; return 0; }
    if (p->position < p->length && p->text[p->position] == '.') {
        is_int = 0;
        ++p->position;
        if (p->position >= p->length || p->text[p->position] < '0' || p->text[p->position] > '9') { p->failed = 1; return 0; }
        while (p->position < p->length && p->text[p->position] >= '0' && p->text[p->position] <= '9') ++p->position;
    }
    if (p->position < p->length && (p->text[p->position] == 'e' || p->text[p->position] == 'E')) {
        is_int = 0;
        ++p->position;
        if (p->position < p->length && (p->text[p->position] == '+' || p->text[p->position] == '-')) ++p->position;
        if (p->position >= p->length || p->text[p->position] < '0' || p->text[p->position] > '9') { p->failed = 1; return 0; }
        while (p->position < p->length && p->text[p->position] >= '0' && p->text[p->position] <= '9') ++p->position;
    }
    end = p->position;
    ref = rl_node_new(doc, RL_JSON_NUMBER);
    if (ref == RL_JSON_NONE) { p->failed = doc->node_count >= doc->limits.max_nodes ? 2 : 3; return 0; }
    {
        char buffer[64];
        rl_json_node *node = &doc->nodes[ref];
        double value = 0.0;
        size_t length = end - start;
        if (length >= sizeof(buffer)) { p->failed = 1; return 0; }
        memcpy(buffer, p->text + start, length);
        buffer[length] = '\0';
        value = strtod(buffer, NULL);
        /* A grammatically valid number whose magnitude does not fit in a
           finite double cannot be represented; reject it instead of carrying
           an infinity through the application. */
        if (value > DBL_MAX || value < -DBL_MAX) { p->failed = 1; return 0; }
        if (overflow) is_int = 0;
        if (is_int) {
            if (negative) {
                if (magnitude > 0x8000000000000000ull) is_int = 0;
                else node->integer = magnitude == 0x8000000000000000ull ? (-0x7FFFFFFFFFFFFFFFll - 1) : -(long long)magnitude;
            } else {
                if (magnitude > 0x7FFFFFFFFFFFFFFFull) is_int = 0;
                else node->integer = (long long)magnitude;
            }
        }
        node->is_int = (unsigned char)is_int;
        node->number = value;
    }
    *out = ref;
    return 1;
}

static int rl_parse_value(rl_parser *p, rl_json_doc *doc, size_t depth, rl_json_ref *out);

/* Compares two member keys of an object node. */
static int rl_key_cmp(const rl_json_doc *doc, rl_json_ref a, rl_json_ref b) {
    const rl_json_node *na = &doc->nodes[a];
    const rl_json_node *nb = &doc->nodes[b];
    size_t common = na->key_length < nb->key_length ? (size_t)na->key_length : (size_t)nb->key_length;
    int cmp = memcmp(doc->arena + na->key, doc->arena + nb->key, common);
    if (cmp == 0) cmp = na->key_length < nb->key_length ? -1 : na->key_length > nb->key_length ? 1 : 0;
    return cmp;
}

/* Rejects objects with duplicate keys by merge-sorting an index of their
   members. Asset indexes hold several thousand members, so O(n log n) keeps
   the check fast on a Pentium III. */
static int rl_check_duplicate_keys(rl_json_doc *doc, rl_json_ref object) {
    size_t count = 0u, i, width;
    rl_json_ref *items, *scratch;
    rl_json_ref ref;
    for (ref = doc->nodes[object].first; ref != RL_JSON_NONE; ref = doc->nodes[ref].next) ++count;
    if (count < 2u) return 1;
    items = (rl_json_ref *)malloc(count * sizeof(*items));
    scratch = (rl_json_ref *)malloc(count * sizeof(*scratch));
    if (!items || !scratch) { free(items); free(scratch); return 0; }
    i = 0u;
    for (ref = doc->nodes[object].first; ref != RL_JSON_NONE; ref = doc->nodes[ref].next) items[i++] = ref;
    for (width = 1u; width < count; width *= 2u) {
        size_t start;
        for (start = 0u; start < count; start += 2u * width) {
            size_t mid = start + width < count ? start + width : count;
            size_t end = start + 2u * width < count ? start + 2u * width : count;
            size_t left = start, right = mid, out = start;
            int duplicates = 0;
            while (left < mid && right < end) {
                int cmp = rl_key_cmp(doc, items[left], items[right]);
                if (cmp == 0) { duplicates = 1; break; }
                scratch[out++] = cmp < 0 ? items[left++] : items[right++];
            }
            if (duplicates) { free(items); free(scratch); return 0; }
            while (left < mid) scratch[out++] = items[left++];
            while (right < end) scratch[out++] = items[right++];
        }
        memcpy(items, scratch, count * sizeof(*items));
    }
    free(items);
    free(scratch);
    return 1;
}

static int rl_parse_value(rl_parser *p, rl_json_doc *doc, size_t depth, rl_json_ref *out) {
    rl_json_ref ref = RL_JSON_NONE;
    rl_skip_ws(p);
    if (p->position >= p->length) { p->failed = 1; return 0; }
    if (depth > doc->limits.max_depth) { p->failed = 2; return 0; }
    switch (p->text[p->position]) {
    case '{': {
        ++p->position;
        ref = rl_node_new(doc, RL_JSON_OBJECT);
        if (ref == RL_JSON_NONE) { p->failed = doc->node_count >= doc->limits.max_nodes ? 2 : 3; return 0; }
        rl_skip_ws(p);
        if (p->position < p->length && p->text[p->position] == '}') { ++p->position; break; }
        for (;;) {
            long key = -1, key_length = 0;
            rl_json_ref member;
            rl_skip_ws(p);
            if (p->position >= p->length || p->text[p->position] != '"') { p->failed = 1; goto fail; }
            if (!rl_parse_string(p, doc, &key, &key_length)) goto fail;
            rl_skip_ws(p);
            if (p->position >= p->length || p->text[p->position] != ':') { p->failed = 1; goto fail; }
            ++p->position;
            if (!rl_parse_value(p, doc, depth + 1u, &member)) goto fail;
            doc->nodes[member].key = key;
            doc->nodes[member].key_length = key_length;
            rl_node_link(doc, ref, member);
            rl_skip_ws(p);
            if (p->position >= p->length) { p->failed = 1; goto fail; }
            if (p->text[p->position] == ',') { ++p->position; continue; }
            if (p->text[p->position] == '}') { ++p->position; break; }
            p->failed = 1;
            goto fail;
        }
        if (!rl_check_duplicate_keys(doc, ref)) { p->failed = 1; goto fail; }
        break;
    }
    case '[': {
        ++p->position;
        ref = rl_node_new(doc, RL_JSON_ARRAY);
        if (ref == RL_JSON_NONE) { p->failed = doc->node_count >= doc->limits.max_nodes ? 2 : 3; return 0; }
        rl_skip_ws(p);
        if (p->position < p->length && p->text[p->position] == ']') { ++p->position; break; }
        for (;;) {
            rl_json_ref item;
            if (!rl_parse_value(p, doc, depth + 1u, &item)) goto fail;
            rl_node_link(doc, ref, item);
            rl_skip_ws(p);
            if (p->position >= p->length) { p->failed = 1; goto fail; }
            if (p->text[p->position] == ',') { ++p->position; continue; }
            if (p->text[p->position] == ']') { ++p->position; break; }
            p->failed = 1;
            goto fail;
        }
        break;
    }
    case '"': {
        long offset = -1, length = 0;
        ref = rl_node_new(doc, RL_JSON_STRING);
        if (ref == RL_JSON_NONE) { p->failed = doc->node_count >= doc->limits.max_nodes ? 2 : 3; return 0; }
        if (!rl_parse_string(p, doc, &offset, &length)) goto fail;
        doc->nodes[ref].text = offset;
        doc->nodes[ref].length = length;
        break;
    }
    case 't':
        if (p->length - p->position < 4u || memcmp(p->text + p->position, "true", 4u) != 0) { p->failed = 1; return 0; }
        p->position += 4u;
        ref = rl_node_new(doc, RL_JSON_BOOL);
        if (ref == RL_JSON_NONE) { p->failed = 3; return 0; }
        doc->nodes[ref].integer = 1;
        break;
    case 'f':
        if (p->length - p->position < 5u || memcmp(p->text + p->position, "false", 5u) != 0) { p->failed = 1; return 0; }
        p->position += 5u;
        ref = rl_node_new(doc, RL_JSON_BOOL);
        if (ref == RL_JSON_NONE) { p->failed = 3; return 0; }
        break;
    case 'n':
        if (p->length - p->position < 4u || memcmp(p->text + p->position, "null", 4u) != 0) { p->failed = 1; return 0; }
        p->position += 4u;
        ref = rl_node_new(doc, RL_JSON_NULL);
        if (ref == RL_JSON_NONE) { p->failed = 3; return 0; }
        break;
    default:
        if (!rl_parse_number(p, doc, &ref)) return 0;
        break;
    }
    *out = ref;
    return 1;
fail:
    return 0;
}

rl_json_doc *rl_json_parse_limited(const char *text, size_t length, const rl_json_limits *limits) {
    rl_json_doc *doc;
    rl_parser parser;
    if (!text && length) return NULL;
    doc = (rl_json_doc *)calloc(1u, sizeof(*doc));
    if (!doc) return NULL;
    doc->limits.max_input_bytes = limits ? limits->max_input_bytes : RL_JSON_DEFAULT_INPUT;
    doc->limits.max_nodes = limits ? limits->max_nodes : RL_JSON_DEFAULT_NODES;
    doc->limits.max_string_bytes = limits ? limits->max_string_bytes : RL_JSON_DEFAULT_STRINGS;
    doc->limits.max_depth = limits ? limits->max_depth : RL_JSON_DEFAULT_DEPTH;
    if (doc->limits.max_nodes == 0u || doc->limits.max_depth == 0u || doc->limits.max_string_bytes == 0u
        || doc->limits.max_input_bytes == 0u) { free(doc); return NULL; }
    if (length > doc->limits.max_input_bytes) { free(doc); return NULL; }
    parser.text = text;
    parser.length = length;
    parser.position = 0u;
    parser.failed = 0;
    if (!rl_parse_value(&parser, doc, 0u, &doc->root)) {
        rl_json_free(doc);
        return NULL;
    }
    rl_skip_ws(&parser);
    if (parser.position != parser.length) { rl_json_free(doc); return NULL; }
    if (doc->root == RL_JSON_NONE) { rl_json_free(doc); return NULL; }
    return doc;
}

rl_json_doc *rl_json_parse(const char *text, size_t length) {
    return rl_json_parse_limited(text, length, NULL);
}

void rl_json_free(rl_json_doc *doc) {
    if (!doc) return;
    free(doc->nodes);
    free(doc->arena);
    free(doc);
}

rl_json_ref rl_json_root(const rl_json_doc *doc) { return doc ? doc->root : RL_JSON_NONE; }

static const rl_json_node *rl_node(const rl_json_doc *doc, rl_json_ref ref) {
    if (!doc || ref < 0 || (size_t)ref >= doc->node_count) return NULL;
    return &doc->nodes[ref];
}

rl_json_type rl_json_kind(const rl_json_doc *doc, rl_json_ref ref) {
    const rl_json_node *node = rl_node(doc, ref);
    return node ? (rl_json_type)node->type : RL_JSON_MISSING;
}

int rl_json_is(const rl_json_doc *doc, rl_json_ref ref, rl_json_type type) {
    return rl_json_kind(doc, ref) == type;
}

const char *rl_json_string(const rl_json_doc *doc, rl_json_ref ref, size_t *length) {
    const rl_json_node *node = rl_node(doc, ref);
    if (!node || node->type != RL_JSON_STRING) return NULL;
    if (length) *length = (size_t)node->length;
    return doc->arena + node->text;
}

int rl_json_int(const rl_json_doc *doc, rl_json_ref ref, long long *out) {
    const rl_json_node *node = rl_node(doc, ref);
    if (!node || node->type != RL_JSON_NUMBER || !node->is_int || !out) return 0;
    *out = node->integer;
    return 1;
}

int rl_json_double(const rl_json_doc *doc, rl_json_ref ref, double *out) {
    const rl_json_node *node = rl_node(doc, ref);
    if (!node || node->type != RL_JSON_NUMBER || !out) return 0;
    *out = node->number;
    return 1;
}

int rl_json_bool(const rl_json_doc *doc, rl_json_ref ref, int *out) {
    const rl_json_node *node = rl_node(doc, ref);
    if (!node || node->type != RL_JSON_BOOL || !out) return 0;
    *out = node->integer != 0;
    return 1;
}

size_t rl_json_count(const rl_json_doc *doc, rl_json_ref ref) {
    const rl_json_node *node = rl_node(doc, ref);
    size_t count = 0u;
    rl_json_ref child;
    if (!node || (node->type != RL_JSON_ARRAY && node->type != RL_JSON_OBJECT)) return 0u;
    for (child = node->first; child != RL_JSON_NONE; child = doc->nodes[child].next) ++count;
    return 0u + count;
}

rl_json_ref rl_json_item(const rl_json_doc *doc, rl_json_ref array, size_t index) {
    const rl_json_node *node = rl_node(doc, array);
    rl_json_ref child;
    size_t i = 0u;
    if (!node || node->type != RL_JSON_ARRAY) return RL_JSON_NONE;
    for (child = node->first; child != RL_JSON_NONE; child = doc->nodes[child].next, ++i)
        if (i == index) return child;
    return RL_JSON_NONE;
}

rl_json_ref rl_json_member(const rl_json_doc *doc, rl_json_ref object, size_t index) {
    const rl_json_node *node = rl_node(doc, object);
    rl_json_ref child;
    size_t i = 0u;
    if (!node || node->type != RL_JSON_OBJECT) return RL_JSON_NONE;
    for (child = node->first; child != RL_JSON_NONE; child = doc->nodes[child].next, ++i)
        if (i == index) return child;
    return RL_JSON_NONE;
}

const char *rl_json_key(const rl_json_doc *doc, rl_json_ref object, size_t index, size_t *length) {
    const rl_json_node *node = rl_node(doc, object);
    rl_json_ref child;
    size_t i = 0u;
    if (!node || node->type != RL_JSON_OBJECT) return NULL;
    for (child = node->first; child != RL_JSON_NONE; child = doc->nodes[child].next, ++i) {
        if (i == index) {
            if (length) *length = (size_t)doc->nodes[child].key_length;
            return doc->arena + doc->nodes[child].key;
        }
    }
    return NULL;
}

rl_json_ref rl_json_get(const rl_json_doc *doc, rl_json_ref object, const char *key) {
    const rl_json_node *node = rl_node(doc, object);
    rl_json_ref child;
    size_t key_length;
    if (!node || node->type != RL_JSON_OBJECT || !key) return RL_JSON_NONE;
    key_length = strlen(key);
    for (child = node->first; child != RL_JSON_NONE; child = doc->nodes[child].next) {
        const rl_json_node *member = &doc->nodes[child];
        if ((size_t)member->key_length == key_length
            && memcmp(doc->arena + member->key, key, key_length) == 0) return child;
    }
    return RL_JSON_NONE;
}

int rl_json_get_string(const rl_json_doc *doc, rl_json_ref object, const char *key,
                       const char **out, size_t *length) {
    rl_json_ref ref = rl_json_get(doc, object, key);
    const char *value;
    if (ref == RL_JSON_NONE || !out) return 0;
    value = rl_json_string(doc, ref, length);
    if (!value) return 0;
    *out = value;
    return 1;
}

int rl_json_get_int(const rl_json_doc *doc, rl_json_ref object, const char *key, long long *out) {
    rl_json_ref ref = rl_json_get(doc, object, key);
    if (ref == RL_JSON_NONE) return 0;
    return rl_json_int(doc, ref, out);
}
