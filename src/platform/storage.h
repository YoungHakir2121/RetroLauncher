#ifndef RETROLAUNCH_STORAGE_H
#define RETROLAUNCH_STORAGE_H

#include "retrolaunch.h"

/*
 * Portable storage core shared by the Windows application and host tests.
 *
 * A data root is claimed by a marker file settings/storage-mode.ini whose
 * content is exactly "portable\n" or "installed\n". The application never
 * switches roots silently: when both markers exist the user must choose, and
 * when a requested root is not writable the failure is reported.
 */

/* Marker file contents. */
#define RL_STORAGE_MARKER_RELATIVE "settings/storage-mode.ini"

typedef enum {
    RL_STORAGE_MARKER_NONE = 0,
    RL_STORAGE_MARKER_PRESENT = 1,
    RL_STORAGE_MARKER_INVALID = -1
} rl_storage_marker_state;

/* Reads the marker under root. Returns 1 when a valid marker was found,
 * 0 when none exists, -1 when the marker is unreadable or malformed. */
int rl_storage_marker_read(const char *root, rl_storage_mode *mode, rl_err *e);
/* Atomically writes the marker (creates settings/ first). */
int rl_storage_marker_write(const char *root, rl_storage_mode mode, rl_err *e);
int rl_storage_marker_remove(const char *root, rl_err *e);

/* Creates the standard directory layout under root. */
int rl_storage_layout_create(const char *root, rl_err *e);

/* Decides which root to use. requested may be RL_STORAGE_AUTO. Returns 0 with
 * RL_E_EXISTS when both markers exist and no explicit mode was requested. */
int rl_storage_select(rl_storage_mode requested, const char *portable_root, const char *installed_root,
                      rl_storage_mode *selected, char *root, size_t root_capacity, rl_err *e);

/* Tests that a directory can be created and written to. */
int rl_storage_writable(const char *root, rl_err *e);

/* Copies all user data from one root to another without deleting anything,
 * then moves the marker to the destination. The source keeps its files as a
 * backup and loses its marker. Returns the number of files copied. */
int rl_storage_migrate(const char *from_root, const char *to_root, long *copied, rl_err *e);

#endif
