#ifndef RETROLAUNCH_H
#define RETROLAUNCH_H

#include <stddef.h>
#include <wchar.h>

#ifdef _WIN32
#include <windows.h>
#else
typedef unsigned long DWORD;
#endif

#define RL_PROFILE_MAX 16
#define RL_PROFILE_MIN 3
#define RL_ERROR_TEXT 256
#define RL_RELATIVE_PATH_MAX 240
#define RL_DATA_ROOT_MAX 260

typedef struct {
	char name[RL_PROFILE_MAX + 1];
	char uuid[37];
} rl_profile;

typedef struct rl_profile_store {
	wchar_t data_root[RL_DATA_ROOT_MAX];
	int count;
	rl_profile profiles[64];
	char selected[RL_PROFILE_MAX + 1];
} rl_profile_store;

typedef enum {
	RL_STORAGE_AUTO = 0,
	RL_STORAGE_PORTABLE = 1,
	RL_STORAGE_INSTALLED = 2
} rl_storage_mode;

int rl_profile_name_valid(const char *name);
int rl_profile_offline_uuid(const char *name, char out[37]);
int rl_path_join(const char *root, const char *name, char *out, size_t out_size);
int rl_safe_relative_path(const char *path);
int rl_profile_store_load(const wchar_t *data_root, rl_profile_store *store);
int rl_profile_store_save(const rl_profile_store *store);
int rl_profile_store_add(rl_profile_store *store, const char *name);
int rl_profile_store_rename(rl_profile_store *store, const char *old_name, const char *new_name);
int rl_profile_store_delete(rl_profile_store *store, const char *name);
int rl_profile_store_select(rl_profile_store *store, const char *name);

int rl_json_string_field(const char *json, const char *key,
                         char *out, size_t out_size);
int rl_metadata_substitute(const char *template_text,
                           const char *client_id, const char *root,
                           const char *assets_root, const char *version_name,
                           const char *main_class, const char *natives_dir,
                           char *out, size_t out_size);
int rl_safe_archive_member(const char *name);
int rl_sha1(const unsigned char *data, size_t length, char out[41]);
typedef struct {
	wchar_t path[RL_DATA_ROOT_MAX];
	int major;
	int architecture;
	int valid;
} rl_java_runtime;
int rl_java_detect(rl_java_runtime *runtime);
int rl_java_run(const wchar_t *java_exe, const wchar_t *command_line,
                const wchar_t *working_directory, DWORD *process_id);
int rl_windows_arg_quote(const char *argument, char *out, size_t out_size);
int rl_minecraft_rules_allow(const char *rules_json,
                             const char *os_name, const char *arch,
                             int *allowed);
int rl_log_write(const wchar_t *data_root, const wchar_t *line);

#ifdef _WIN32
int rl_storage_initialize(rl_storage_mode requested, rl_storage_mode *selected,
                          wchar_t *root, size_t root_capacity, DWORD *error_code);
#endif

#endif
