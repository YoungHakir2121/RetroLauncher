#ifndef RETROLAUNCH_FS_H
#define RETROLAUNCH_FS_H

#include "retrolaunch.h"

#include <stddef.h>

/*
 * Portable, UTF-8 path file I/O. Windows uses Unicode Win32 APIs and converts
 * UTF-8 paths to UTF-16 at the boundary; the host build uses POSIX so that the
 * storage, profile, logging and download logic can run under sanitizers.
 *
 * Paths are absolute or relative UTF-8 strings and must be shorter than
 * RL_FS_PATH_MAX bytes. Directories are created with rl_fs_mkdir_parents.
 */

#define RL_FS_PATH_MAX 1024

typedef struct rl_fs_file rl_fs_file;

typedef int (*rl_fs_visit_fn)(void *ctx, const char *path, const char *name, int is_dir);

/* Returns 1 when the directory exists after the call (created or already
 * present). Returns 0 on failure; e receives the reason when provided. */
int rl_fs_mkdir(const char *path, rl_err *e);
int rl_fs_mkdir_parents(const char *path, rl_err *e);
int rl_fs_exists(const char *path);
int rl_fs_is_dir(const char *path);
int rl_fs_size(const char *path, long long *size);
/* Reads a whole file into buf. Fails (returns 0) when the file is missing,
 * unreadable, or larger than capacity - 1. *length receives the byte count
 * and the buffer is NUL-terminated. */
int rl_fs_read(const char *path, char *buf, size_t capacity, size_t *length, rl_err *e);
/* Atomically replaces path with data: writes a unique temporary file in the
 * same directory, flushes it to disk, then renames it over path. The original
 * file is left untouched when any step fails. */
int rl_fs_write_atomic(const char *path, const void *data, size_t length, rl_err *e);
/* Creates path only if it does not exist. Returns 0 when it already exists. */
int rl_fs_write_exclusive(const char *path, const void *data, size_t length, rl_err *e);

int rl_fs_open_read(const char *path, rl_fs_file **file, rl_err *e);
/* Reads up to capacity bytes; *got is 0 at end of file. */
int rl_fs_read_chunk(rl_fs_file *file, void *buffer, size_t capacity, size_t *got, rl_err *e);
int rl_fs_open_write(const char *path, rl_fs_file **file, rl_err *e);
int rl_fs_open_append(const char *path, rl_fs_file **file, rl_err *e);
int rl_fs_write(rl_fs_file *file, const void *data, size_t length, rl_err *e);
/* Flushes user-space buffers to the operating system. */
int rl_fs_flush(rl_fs_file *file, rl_err *e);
/* Forces the operating system to commit written bytes to the storage device. */
int rl_fs_sync(rl_fs_file *file, rl_err *e);
void rl_fs_close(rl_fs_file *file);

/* Returns 1 when the path no longer exists afterwards (removed or absent). */
int rl_fs_remove(const char *path);
/* Renames from over to, replacing an existing destination atomically. */
int rl_fs_rename(const char *from, const char *to, rl_err *e);
/* Deletes a directory tree. Returns 0 if anything could not be removed. */
int rl_fs_remove_tree(const char *path);
int rl_fs_copy_file(const char *from, const char *to, rl_err *e);
/* Copies a directory tree. Existing destination files are kept; when a file
 * exists at the destination with different contents the copy fails with
 * RL_E_EXISTS and nothing is deleted. */
int rl_fs_copy_tree(const char *from, const char *to, rl_err *e);
/* Lists one directory level. visit returns non-zero to continue. Returns the
 * number of entries visited or -1 on error. */
int rl_fs_list(const char *dir, rl_fs_visit_fn visit, void *ctx);
/* Returns 1 when two files have identical contents. */
int rl_fs_files_equal(const char *a, const char *b);

#endif
