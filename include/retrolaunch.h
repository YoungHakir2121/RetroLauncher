#ifndef RETROLAUNCH_H
#define RETROLAUNCH_H

/*
 * RetroLaunch public integration header.
 *
 * Conventions used across all modules:
 *  - Internal text and paths are UTF-8. Conversion to UTF-16 happens only at
 *    the Win32 boundary (src/platform, src/java and src/ui).
 *  - Functions that can fail report through an rl_err record when one is
 *    provided (passing NULL is allowed: the error is then only in the return
 *    value). They return 0 on failure and non-zero on success unless the
 *    documentation states otherwise.
 *  - Every buffer length derived from files, metadata, archives or the network
 *    is bounded before it is used for allocation.
 */

#include <stddef.h>

#ifdef _WIN32
#include <windows.h>
#else
typedef unsigned long DWORD;
#endif

#ifdef _WIN32
#define RL_PATH_SEPARATOR_CHAR '\\'
#else
#define RL_PATH_SEPARATOR_CHAR '/'
#endif

#define RL_PROFILE_MAX 16
#define RL_PROFILE_MIN 3
#define RL_RELATIVE_PATH_MAX 240
#define RL_DATA_ROOT_MAX 260
#define RL_ERROR_TEXT 512

/* ------------------------------------------------------------------ */
/* Error reporting                                                     */
/* ------------------------------------------------------------------ */

enum {
    RL_OK = 0,
    RL_E_INVAL = 1,      /* invalid argument or malformed input */
    RL_E_NOMEM = 2,
    RL_E_IO = 3,
    RL_E_DENIED = 4,     /* access denied / read-only location */
    RL_E_NOTFOUND = 5,
    RL_E_EXISTS = 6,     /* conflict with existing data */
    RL_E_CANCELLED = 7,
    RL_E_NETWORK = 8,
    RL_E_TLS = 9,        /* certificate, hostname or protocol failure */
    RL_E_TIMEOUT = 10,
    RL_E_CHECKSUM = 11,  /* downloaded content failed verification */
    RL_E_METADATA = 12,  /* Minecraft metadata is malformed or unsupported */
    RL_E_UNSUPPORTED = 13,
    RL_E_JAVA = 14,      /* no suitable Java runtime */
    RL_E_PROCESS = 15,   /* process could not be started or crashed */
    RL_E_OVERFLOW = 16,  /* bounded buffer or limit exceeded */
    RL_E_CANCEL = 17     /* kept for source compatibility with older callers */
};

typedef struct {
    int code;                 /* RL_* */
    char text[RL_ERROR_TEXT]; /* UTF-8, human readable, never empty when code != 0 */
} rl_err;

/* Returns 0 so callers can write: return rl_fail(e, RL_E_IO, "..."); */
int rl_fail(rl_err *e, int code, const char *fmt, ...);
/* Clears an error record. */
void rl_clear_error(rl_err *e);
/* Static English description for a code. */
const char *rl_error_name(int code);

/* ------------------------------------------------------------------ */
/* Core data types                                                     */
/* ------------------------------------------------------------------ */

typedef struct {
    char name[RL_PROFILE_MAX + 1];
    char uuid[37];
    char version[64];              /* selected Minecraft version id, "" = none */
    char java_path[RL_DATA_ROOT_MAX]; /* explicit Java executable, "" = automatic */
    int heap_mb;                   /* maximum heap, 0 = automatic */
    int width, height;             /* window size, 0 = game default */
} rl_profile;

typedef struct rl_profile_store {
    char data_root[RL_DATA_ROOT_MAX];
    int count;
    rl_profile profiles[64];
    char selected[RL_PROFILE_MAX + 1];
} rl_profile_store;

typedef enum {
    RL_STORAGE_AUTO = 0,
    RL_STORAGE_PORTABLE = 1,
    RL_STORAGE_INSTALLED = 2
} rl_storage_mode;

/* ------------------------------------------------------------------ */
/* Profiles (src/profiles/profile.c)                                   */
/* ------------------------------------------------------------------ */

int rl_profile_name_valid(const char *name);
int rl_profile_offline_uuid(const char *name, char out[37]);
int rl_profile_store_load(const char *data_root, rl_profile_store *store, rl_err *e);
int rl_profile_store_save(const rl_profile_store *store, rl_err *e);
int rl_profile_store_add(rl_profile_store *store, const char *name, rl_err *e);
int rl_profile_store_rename(rl_profile_store *store, const char *old_name,
                            const char *new_name, rl_err *e);
int rl_profile_store_delete(rl_profile_store *store, const char *name, rl_err *e);
int rl_profile_store_select(rl_profile_store *store, const char *name, rl_err *e);
int rl_profile_store_find(const rl_profile_store *store, const char *name);
/* Persists changed settings (version, Java path, heap, window size) of an
 * existing profile. The name cannot be changed through this function. */
int rl_profile_store_update(rl_profile_store *store, const rl_profile *profile, rl_err *e);

/* ------------------------------------------------------------------ */
/* Paths (src/platform/paths.c)                                        */
/* ------------------------------------------------------------------ */

int rl_path_join(const char *root, const char *name, char *out, size_t out_size);
int rl_safe_relative_path(const char *path);
int rl_path_filename(const char *path, const char **name, size_t *length);

/* ------------------------------------------------------------------ */
/* Metadata helpers (src/minecraft)                                    */
/* ------------------------------------------------------------------ */

/* Compatibility wrapper around the real JSON parser: copies the value of a
 * top-level string member into out. Fails on malformed documents. */
int rl_json_string_field(const char *json, const char *key, char *out, size_t out_size);
int rl_metadata_substitute(const char *template_text,
                           const char *client_id, const char *root,
                           const char *assets_root, const char *version_name,
                           const char *main_class, const char *natives_dir,
                           char *out, size_t out_size);
int rl_safe_archive_member(const char *name);

/* ------------------------------------------------------------------ */
/* Hashing (src/download/hash.c)                                       */
/* ------------------------------------------------------------------ */

int rl_sha1(const unsigned char *data, size_t length, char out[41]);

/* ------------------------------------------------------------------ */
/* Java (src/java/java.c)                                              */
/* ------------------------------------------------------------------ */

/* Kept for source compatibility with the original interface. Starts java_exe
 * with command_line (already quoted) in working_directory and writes the
 * process identifier to *process_id. Does not capture output and does not
 * keep the process handle; use rl_process_start for the full pipeline. */
int rl_java_run(const wchar_t *java_exe, const wchar_t *command_line,
                const wchar_t *working_directory, DWORD *process_id);
int rl_windows_arg_quote(const char *argument, char *out, size_t out_size);

/* ------------------------------------------------------------------ */
/* Logging (src/platform/log.c)                                        */
/* ------------------------------------------------------------------ */

int rl_log_write(const char *data_root, const char *line);


#endif
