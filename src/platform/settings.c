#include "settings.h"
#include "fs.h"
#include "util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void rl_settings_defaults(rl_settings *settings) {
    memset(settings, 0, sizeof(*settings));
    strcpy(settings->language, "en");
}

static int rl_settings_parse(const char *text, rl_settings *s, char *preserved, size_t preserved_capacity) {
    char *copy;
    char *line, *next;
    size_t preserved_used = 0u;
    preserved[0] = '\0';
    copy = (char *)malloc(strlen(text) + 1u);
    if (!copy) return 0;
    strcpy(copy, text);
    line = copy;
    while (line && *line) {
        next = strchr(line, '\n');
        if (next) *next++ = '\0';
        {
            char *equals = strchr(line, '=');
            size_t length = strlen(line);
            if (length > 0u && line[length - 1u] == '\r') line[--length] = '\0';
            if (!equals || equals == line) {
                if (length > 0u && preserved_used + length + 2u < preserved_capacity) {
                    memcpy(preserved + preserved_used, line, length);
                    preserved_used += length;
                    preserved[preserved_used++] = '\n';
                }
            } else {
                *equals = '\0';
                if (strcmp(line, "language") == 0) {
                    if (strcmp(equals + 1, "en") == 0 || strcmp(equals + 1, "ru") == 0) strcpy(s->language, equals + 1);
                } else if (strcmp(line, "show_snapshots") == 0) s->show_snapshots = strcmp(equals + 1, "1") == 0;
                else if (strcmp(line, "show_incompatible") == 0) s->show_incompatible = strcmp(equals + 1, "1") == 0;
                else if (strcmp(line, "heap_mb") == 0) {
                    unsigned long long value = 0u;
                    if (rl_parse_u64(equals + 1, &value) && value <= 65536ull) s->heap_mb = (int)value;
                } else if (strcmp(line, "java") == 0) {
                    if (strlen(equals + 1) < sizeof(s->java_path) && rl_utf8_valid(equals + 1, strlen(equals + 1))
                        && strchr(equals + 1, '"') == NULL) strcpy(s->java_path, equals + 1);
                } else if (preserved_used + length + 2u < preserved_capacity) {
                    memcpy(preserved + preserved_used, line, length);
                    preserved_used += length;
                    preserved[preserved_used++] = '\n';
                }
            }
        }
        line = next;
    }
    free(copy);
    return 1;
}

int rl_settings_load(const char *data_root, rl_settings *settings, rl_err *e) {
    char path[RL_FS_PATH_MAX];
    char *text;
    size_t length = 0u;
    char preserved[4096];
    rl_settings_defaults(settings);
    if (!rl_path_join(data_root, "settings/settings.ini", path, sizeof(path))) return rl_fail(e, RL_E_OVERFLOW, "Settings path is too long");
    if (!rl_fs_exists(path)) return 1;
    text = (char *)malloc(65536u);
    if (!text) return rl_fail(e, RL_E_NOMEM, "Out of memory");
    if (!rl_fs_read(path, text, 65536u, &length, e)) {
        int code = e ? e->code : RL_E_IO;
        free(text);
        if (code == RL_E_OVERFLOW) { /* oversize settings are treated as defaults */ return 1; }
        return 0;
    }
    if (!rl_settings_parse(text, settings, preserved, sizeof(preserved))) { free(text); return rl_fail(e, RL_E_NOMEM, "Out of memory"); }
    free(text);
    return 1;
}

int rl_settings_save(const char *data_root, const rl_settings *settings, rl_err *e) {
    char path[RL_FS_PATH_MAX];
    char directory[RL_FS_PATH_MAX];
    char text[RL_DATA_ROOT_MAX + 512u];
    int written;
    if (!rl_path_join(data_root, "settings/settings.ini", path, sizeof(path))) return rl_fail(e, RL_E_OVERFLOW, "Settings path is too long");
    if (!rl_path_join(data_root, "settings", directory, sizeof(directory)) || !rl_fs_mkdir_parents(directory, e)) return 0;
    written = rl_snprintf(text, sizeof(text),
                       "language=%s\nshow_snapshots=%d\nshow_incompatible=%d\nheap_mb=%d\njava=%s\n",
                       settings->language, settings->show_snapshots ? 1 : 0, settings->show_incompatible ? 1 : 0,
                       settings->heap_mb, settings->java_path);
    if (written < 0 || (size_t)written >= sizeof(text)) return rl_fail(e, RL_E_OVERFLOW, "Settings are too long");
    return rl_fs_write_atomic(path, text, (size_t)written, e);
}
