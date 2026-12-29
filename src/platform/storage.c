#include "storage.h"
#include "fs.h"
#include "util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int rl_storage_marker_path(const char *root, char *out, size_t capacity) {
    if (!root || strlen(root) >= RL_DATA_ROOT_MAX) return 0;
    return rl_path_join(root, RL_STORAGE_MARKER_RELATIVE, out, capacity);
}

int rl_storage_marker_read(const char *root, rl_storage_mode *mode, rl_err *e) {
    char path[RL_FS_PATH_MAX];
    char text[64];
    size_t length = 0u;
    if (!rl_storage_marker_path(root, path, sizeof(path))) return rl_fail(e, RL_E_OVERFLOW, "Data root path is too long");
    if (!rl_fs_exists(path)) return 0;
    if (!rl_fs_read(path, text, sizeof(text), &length, e)) {
        if (e && e->code == RL_E_OVERFLOW) rl_fail(e, RL_E_METADATA, "Storage marker in %s is invalid", root);
        return -1;
    }
    if (length == 9u && memcmp(text, "portable\n", 9u) == 0) { *mode = RL_STORAGE_PORTABLE; return 1; }
    if (length == 10u && memcmp(text, "installed\n", 10u) == 0) { *mode = RL_STORAGE_INSTALLED; return 1; }
    rl_fail(e, RL_E_METADATA, "Storage marker in %s is invalid", root);
    return -1;
}

int rl_storage_marker_write(const char *root, rl_storage_mode mode, rl_err *e) {
    char path[RL_FS_PATH_MAX];
    char directory[RL_FS_PATH_MAX];
    const char *contents = mode == RL_STORAGE_PORTABLE ? "portable\n" : "installed\n";
    if (mode != RL_STORAGE_PORTABLE && mode != RL_STORAGE_INSTALLED) return rl_fail(e, RL_E_INVAL, "Storage mode is invalid");
    if (!rl_storage_marker_path(root, path, sizeof(path))) return rl_fail(e, RL_E_OVERFLOW, "Data root path is too long");
    if (!rl_path_join(root, "settings", directory, sizeof(directory)) || !rl_fs_mkdir_parents(directory, e)) return 0;
    return rl_fs_write_atomic(path, contents, strlen(contents), e);
}

int rl_storage_marker_remove(const char *root, rl_err *e) {
    char path[RL_FS_PATH_MAX];
    if (!rl_storage_marker_path(root, path, sizeof(path))) return rl_fail(e, RL_E_OVERFLOW, "Data root path is too long");
    if (rl_fs_remove(path)) return 1;
    return rl_fail(e, RL_E_IO, "Could not remove the storage marker in %s", root);
}

int rl_storage_layout_create(const char *root, rl_err *e) {
    static const char *const children[] = {
        "profiles", "settings", "logs", "metadata", "libraries", "assets",
        "versions", "friends", "keys", "worlds", "game"
    };
    char path[RL_FS_PATH_MAX];
    size_t i;
    if (!root || !*root) return rl_fail(e, RL_E_INVAL, "Data root is empty");
    if (!rl_fs_mkdir_parents(root, e)) return 0;
    for (i = 0u; i < sizeof(children) / sizeof(children[0]); ++i) {
        if (!rl_path_join(root, children[i], path, sizeof(path))) return rl_fail(e, RL_E_OVERFLOW, "Data root path is too long");
        if (!rl_fs_mkdir(path, e)) {
            if (e && e->code == RL_E_EXISTS) rl_fail(e, RL_E_EXISTS, "A file named \"%s\" blocks the data directory layout in %s", children[i], root);
            return 0;
        }
    }
    return 1;
}

int rl_storage_writable(const char *root, rl_err *e) {
    char probe[RL_FS_PATH_MAX];
    static const char probe_name[] = "settings/write-test.tmp";
    int ok;
    if (!rl_path_join(root, probe_name, probe, sizeof(probe))) return rl_fail(e, RL_E_OVERFLOW, "Data root path is too long");
    ok = rl_fs_write_atomic(probe, "ok", 2u, e);
    if (ok) (void)rl_fs_remove(probe);
    if (!ok && e && e->code != RL_E_DENIED) rl_fail(e, RL_E_DENIED, "The data directory %s is not writable", root);
    return ok;
}

int rl_storage_select(rl_storage_mode requested, const char *portable_root, const char *installed_root,
                      rl_storage_mode *selected, char *root, size_t root_capacity, rl_err *e) {
    rl_storage_mode portable_mode = RL_STORAGE_AUTO, installed_mode = RL_STORAGE_AUTO;
    int portable_marker, installed_marker;
    rl_storage_mode mode = requested;
    const char *chosen;
    if (!selected || !root || root_capacity == 0u || !portable_root || !installed_root)
        return rl_fail(e, RL_E_INVAL, "Storage selection arguments are invalid");
    if (mode != RL_STORAGE_AUTO && mode != RL_STORAGE_PORTABLE && mode != RL_STORAGE_INSTALLED)
        return rl_fail(e, RL_E_INVAL, "Storage mode is invalid");
    if (mode == RL_STORAGE_AUTO) {
        portable_marker = rl_storage_marker_read(portable_root, &portable_mode, e);
        if (portable_marker < 0) return 0;
        installed_marker = rl_storage_marker_read(installed_root, &installed_mode, e);
        if (installed_marker < 0) return 0;
        if (portable_marker == 1 && installed_marker == 1)
            return rl_fail(e, RL_E_EXISTS, "Both portable and installed data directories are marked as active; choose which one to use.");
        if (portable_marker == 1) mode = RL_STORAGE_PORTABLE;
        else if (installed_marker == 1) mode = RL_STORAGE_INSTALLED;
        else return rl_fail(e, RL_E_NOTFOUND, "No storage mode has been chosen yet");
    }
    chosen = mode == RL_STORAGE_PORTABLE ? portable_root : installed_root;
    if (strlen(chosen) >= root_capacity) return rl_fail(e, RL_E_OVERFLOW, "Data root path is too long");
    strcpy(root, chosen);
    *selected = mode;
    return 1;
}

typedef struct {
    const char *from;
    const char *to;
    long copied;
    int skip_marker;
} rl_migrate_context;

static int rl_migrate_visit(void *ctx, const char *path, const char *name, int is_dir) {
    (void)name;
    rl_migrate_context *migration = (rl_migrate_context *)ctx;
    char relative[RL_RELATIVE_PATH_MAX + 1u];
    char target[RL_FS_PATH_MAX];
    const char *suffix = path + strlen(migration->from);
    rl_err error;
    while (*suffix == '/' || *suffix == '\\') ++suffix;
    if (strlen(suffix) > RL_RELATIVE_PATH_MAX) return 0;
    strcpy(relative, suffix);
    if (!rl_path_join(migration->to, relative, target, sizeof(target))) return 0;
    if (is_dir) {
        if (!rl_fs_mkdir_parents(target, NULL)) return 0;
        /* Recurse: the listing is one directory level deep. */
        if (rl_fs_list(path, rl_migrate_visit, ctx) < 0) { migration->copied = -2; return 0; }
        return migration->copied >= 0;
    }
    if (strcmp(relative, RL_STORAGE_MARKER_RELATIVE) == 0) return 1; /* the marker is rewritten below */
    if (rl_fs_exists(target)) {
        if (rl_fs_files_equal(path, target)) return 1; /* identical: nothing to copy */
        migration->copied = -1;
        return 0; /* conflict: never overwrite user data */
    }
    strcpy(relative, target);
    {
        char *separator = strrchr(relative, '/');
        if (separator) {
            *separator = '\0';
            if (!rl_fs_mkdir_parents(relative, &error)) return 0;
        }
    }
    if (!rl_fs_copy_file(path, target, &error)) { migration->copied = -2; return 0; }
    ++migration->copied;
    return 1;
}

int rl_storage_migrate(const char *from_root, const char *to_root, long *copied, rl_err *e) {
    rl_migrate_context context;
    rl_storage_mode mode = RL_STORAGE_AUTO;
    if (!from_root || !to_root || !copied) return rl_fail(e, RL_E_INVAL, "Migration arguments are invalid");
    if (strcmp(from_root, to_root) == 0) return rl_fail(e, RL_E_INVAL, "Source and destination are the same directory");
    if (rl_storage_marker_read(from_root, &mode, e) != 1) return rl_fail(e, RL_E_NOTFOUND, "The source directory is not an active data directory");
    if (!rl_storage_layout_create(to_root, e)) return 0;
    context.from = from_root;
    context.to = to_root;
    context.copied = 0;
    context.skip_marker = 0;
    if (rl_fs_list(from_root, rl_migrate_visit, &context) < 0) return rl_fail(e, RL_E_IO, "Could not list %s", from_root);
    if (context.copied < 0)
        return rl_fail(e, RL_E_EXISTS, "A different file already exists in the destination; nothing was overwritten or deleted");
    if (!rl_storage_marker_write(to_root, mode, e)) return 0;
    if (!rl_storage_marker_remove(from_root, e)) return 0;
    *copied = context.copied;
    return 1;
}
