#ifndef RETROLAUNCH_H
#define RETROLAUNCH_H

#include <stddef.h>
#include <wchar.h>

#ifdef _WIN32
#include <windows.h>
#endif

#define RL_PROFILE_MAX 16
#define RL_PROFILE_MIN 3
#define RL_ERROR_TEXT 256
#define RL_RELATIVE_PATH_MAX 240

typedef struct {
	char name[RL_PROFILE_MAX + 1];
	char uuid[37];
} rl_profile;

typedef enum {
	RL_STORAGE_AUTO = 0,
	RL_STORAGE_PORTABLE = 1,
	RL_STORAGE_INSTALLED = 2
} rl_storage_mode;

int rl_profile_name_valid(const char *name);
int rl_profile_offline_uuid(const char *name, char out[37]);
int rl_path_join(const char *root, const char *name, char *out, size_t out_size);
int rl_safe_relative_path(const char *path);

#ifdef _WIN32
int rl_storage_initialize(rl_storage_mode requested, rl_storage_mode *selected,
                          wchar_t *root, size_t root_capacity, DWORD *error_code);
#endif

#endif
