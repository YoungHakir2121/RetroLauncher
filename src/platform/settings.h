#ifndef RETROLAUNCH_SETTINGS_H
#define RETROLAUNCH_SETTINGS_H

#include "retrolaunch.h"

/*
 * Global launcher settings stored in <data_root>/settings/settings.ini as
 * UTF-8 "key=value" lines. Unknown keys are preserved on save; invalid values
 * fall back to defaults. Writes are atomic.
 */

typedef struct {
    char language[8];        /* "en" or "ru" */
    int show_snapshots;
    int show_incompatible;   /* show versions whose requirements cannot be confirmed */
    char java_path[RL_DATA_ROOT_MAX]; /* global Java override, "" = automatic */
    int heap_mb;             /* 0 = automatic (profile value wins when set) */
} rl_settings;

void rl_settings_defaults(rl_settings *settings);
int rl_settings_load(const char *data_root, rl_settings *settings, rl_err *e);
int rl_settings_save(const char *data_root, const rl_settings *settings, rl_err *e);

#endif
