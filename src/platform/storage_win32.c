#define WIN32_LEAN_AND_MEAN
#include "retrolaunch.h"

#include <shlobj.h>
#include <string.h>

static int rl_wide_append(wchar_t *out, size_t capacity, const wchar_t *part) {
	size_t used = wcslen(out);
	size_t added = wcslen(part);
	if (used + added >= capacity) return 0;
	memcpy(out + used, part, (added + 1u) * sizeof(*out));
	return 1;
}

static int rl_storage_get_root(rl_storage_mode mode, wchar_t *out, size_t capacity) {
	if (!out || capacity == 0u) return 0;
	out[0] = L'\0';
	if (mode == RL_STORAGE_PORTABLE) {
		DWORD length = GetModuleFileNameW(NULL, out, (DWORD)capacity);
		DWORD i;
		if (length == 0u) return 0;
		if (length >= capacity) {
			SetLastError(ERROR_BUFFER_OVERFLOW);
			return 0;
		}
		for (i = length; i > 0u; --i) {
			if (out[i - 1u] == L'\\' || out[i - 1u] == L'/') {
				out[i] = L'\0';
				break;
			}
		}
		if (i == 0u || !rl_wide_append(out, capacity, L"RetroLaunchData")) {
			SetLastError(ERROR_BUFFER_OVERFLOW);
			return 0;
		}
		return 1;
	}
	if (mode == RL_STORAGE_INSTALLED) {
		if (SHGetFolderPathW(NULL, CSIDL_APPDATA | CSIDL_FLAG_CREATE, NULL,
		                     SHGFP_TYPE_CURRENT, out) != S_OK) {
			SetLastError(ERROR_PATH_NOT_FOUND);
			return 0;
		}
		if (!rl_wide_append(out, capacity, L"\\RetroLaunch")) {
			SetLastError(ERROR_BUFFER_OVERFLOW);
			return 0;
		}
		return 1;
	}
	return 0;
}

static int rl_storage_join(const wchar_t *root, const wchar_t *child,
                           wchar_t *out, size_t capacity) {
	size_t root_length = wcslen(root);
	size_t child_length = wcslen(child);
	int separator = root_length > 0u && root[root_length - 1u] != L'\\'
		&& root[root_length - 1u] != L'/';
	if (root_length + (size_t)separator + child_length >= capacity) return 0;
	memcpy(out, root, root_length * sizeof(*out));
	if (separator) out[root_length++] = L'\\';
	memcpy(out + root_length, child, (child_length + 1u) * sizeof(*out));
	return 1;
}

static int rl_ensure_directory(const wchar_t *path, DWORD *error_code) {
	DWORD attributes;
	if (CreateDirectoryW(path, NULL)) return 1;
	*error_code = GetLastError();
	if (*error_code != ERROR_ALREADY_EXISTS) return 0;
	attributes = GetFileAttributesW(path);
	if (attributes == INVALID_FILE_ATTRIBUTES
	 || (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0u) {
		*error_code = attributes == INVALID_FILE_ATTRIBUTES
			? GetLastError() : ERROR_DIRECTORY;
		return 0;
	}
	return 1;
}

static int rl_storage_create_layout(const wchar_t *root, DWORD *error_code) {
	static const wchar_t *const children[] = {
		L"profiles", L"settings", L"logs", L"metadata",
		L"libraries", L"assets", L"versions", L"friends",
		L"keys", L"worlds"
	};
	wchar_t path[MAX_PATH];
	size_t i;
	if (!rl_ensure_directory(root, error_code)) return 0;
	for (i = 0u; i < sizeof(children) / sizeof(children[0]); ++i) {
		if (!rl_storage_join(root, children[i], path,
		                     sizeof(path) / sizeof(path[0]))) {
			*error_code = ERROR_BUFFER_OVERFLOW;
			return 0;
		}
		if (!rl_ensure_directory(path, error_code)) return 0;
	}
	return 1;
}

static int rl_storage_read_marker(const wchar_t *root, rl_storage_mode *mode,
                                  DWORD *error_code) {
	wchar_t path[MAX_PATH];
	char marker[16];
	DWORD bytes_read = 0;
	HANDLE file;
	if (!rl_storage_join(root, L"settings\\storage-mode.ini", path,
	                     sizeof(path) / sizeof(path[0]))) {
		*error_code = ERROR_BUFFER_OVERFLOW;
		return -1;
	}
	file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
	                   FILE_ATTRIBUTE_NORMAL, NULL);
	if (file == INVALID_HANDLE_VALUE) {
		*error_code = GetLastError();
		if (*error_code == ERROR_FILE_NOT_FOUND || *error_code == ERROR_PATH_NOT_FOUND)
			return 0;
		return -1;
	}
	if (!ReadFile(file, marker, sizeof(marker), &bytes_read, NULL)) {
		*error_code = GetLastError();
		CloseHandle(file);
		return -1;
	}
	if (!CloseHandle(file)) {
		*error_code = GetLastError();
		return -1;
	}
	if (bytes_read == 9u && memcmp(marker, "portable\n", 9u) == 0) {
		*mode = RL_STORAGE_PORTABLE;
		return 1;
	}
	if (bytes_read == 10u && memcmp(marker, "installed\n", 10u) == 0) {
		*mode = RL_STORAGE_INSTALLED;
		return 1;
	}
	*error_code = ERROR_INVALID_DATA;
	return -1;
}

static int rl_storage_write_marker(const wchar_t *root, rl_storage_mode mode,
                                   DWORD *error_code) {
	static const char portable[] = "portable\n";
	static const char installed[] = "installed\n";
	const char *contents = mode == RL_STORAGE_PORTABLE ? portable : installed;
	DWORD length = mode == RL_STORAGE_PORTABLE
		? (DWORD)(sizeof(portable) - 1u) : (DWORD)(sizeof(installed) - 1u);
	DWORD bytes_written = 0;
	wchar_t path[MAX_PATH];
	HANDLE file;
	if (!rl_storage_join(root, L"settings\\storage-mode.ini", path,
	                     sizeof(path) / sizeof(path[0]))) {
		*error_code = ERROR_BUFFER_OVERFLOW;
		return 0;
	}
	file = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
	                   FILE_ATTRIBUTE_NORMAL, NULL);
	if (file == INVALID_HANDLE_VALUE) {
		*error_code = GetLastError();
		return 0;
	}
	if (!WriteFile(file, contents, length, &bytes_written, NULL)) {
		*error_code = GetLastError();
		CloseHandle(file);
		return 0;
	}
	if (bytes_written != length) {
		*error_code = ERROR_WRITE_FAULT;
		CloseHandle(file);
		return 0;
	}
	if (!FlushFileBuffers(file)) {
		*error_code = GetLastError();
		CloseHandle(file);
		return 0;
	}
	if (!CloseHandle(file)) {
		*error_code = GetLastError();
		return 0;
	}
	return 1;
}

static int rl_storage_remove_marker(const wchar_t *root, DWORD *error_code) {
	wchar_t path[MAX_PATH];
	if (!rl_storage_join(root, L"settings\\storage-mode.ini", path,
	                     sizeof(path) / sizeof(path[0]))) {
		*error_code = ERROR_BUFFER_OVERFLOW;
		return 0;
	}
	if (DeleteFileW(path)) return 1;
	*error_code = GetLastError();
	return *error_code == ERROR_FILE_NOT_FOUND || *error_code == ERROR_PATH_NOT_FOUND;
}

static rl_storage_mode rl_storage_prompt(void) {
	int result = MessageBoxW(NULL,
		L"Choose where RetroLaunch stores profiles and game files.\n\n"
		L"Yes: Portable data beside RetroLaunch.exe.\n"
		L"No: Current user's AppData folder.\n"
		L"Cancel: Do not start RetroLaunch.",
		L"RetroLaunch storage mode", MB_YESNOCANCEL | MB_ICONQUESTION);
	if (result == IDYES) return RL_STORAGE_PORTABLE;
	if (result == IDNO) return RL_STORAGE_INSTALLED;
	return RL_STORAGE_AUTO;
}

static rl_storage_mode rl_storage_conflict_prompt(void) {
	int result = MessageBoxW(NULL,
		L"Both portable and installed storage markers exist.\n\n"
		L"No data is removed automatically.\n\n"
		L"Yes: Continue with portable data.\n"
		L"No: Continue with installed data.\n"
		L"Cancel: Stop and preserve both locations.",
		L"RetroLaunch storage conflict", MB_YESNOCANCEL | MB_ICONWARNING);
	if (result == IDYES) return RL_STORAGE_PORTABLE;
	if (result == IDNO) return RL_STORAGE_INSTALLED;
	return RL_STORAGE_AUTO;
}

int rl_storage_initialize(rl_storage_mode requested, rl_storage_mode *selected,
                          wchar_t *root, size_t root_capacity, DWORD *error_code) {
	wchar_t portable_root[MAX_PATH];
	wchar_t installed_root[MAX_PATH];
	rl_storage_mode portable_mode = RL_STORAGE_AUTO;
	rl_storage_mode installed_mode = RL_STORAGE_AUTO;
	int portable_marker, installed_marker;
	rl_storage_mode mode = requested;
	if (!selected || !root || root_capacity == 0u || !error_code) return 0;
	*error_code = ERROR_SUCCESS;
	if (mode != RL_STORAGE_AUTO && mode != RL_STORAGE_PORTABLE
	 && mode != RL_STORAGE_INSTALLED) {
		*error_code = ERROR_INVALID_PARAMETER;
		return 0;
	}
	if (!rl_storage_get_root(RL_STORAGE_PORTABLE, portable_root,
	                         sizeof(portable_root) / sizeof(portable_root[0]))) {
		*error_code = GetLastError();
		return 0;
	}
	if (!rl_storage_get_root(RL_STORAGE_INSTALLED, installed_root,
	                         sizeof(installed_root) / sizeof(installed_root[0]))) {
		*error_code = GetLastError();
		return 0;
	}
	if (mode == RL_STORAGE_AUTO) {
		portable_marker = rl_storage_read_marker(portable_root, &portable_mode, error_code);
		if (portable_marker < 0) return 0;
		installed_marker = rl_storage_read_marker(installed_root, &installed_mode, error_code);
		if (installed_marker < 0) return 0;
		if (portable_marker == 1 && installed_marker == 0) mode = RL_STORAGE_PORTABLE;
		else if (installed_marker == 1 && portable_marker == 0) mode = RL_STORAGE_INSTALLED;
		else if (portable_marker == 1 && installed_marker == 1)
			mode = rl_storage_conflict_prompt();
		else mode = rl_storage_prompt();
		if (mode == RL_STORAGE_AUTO) {
			*error_code = ERROR_CANCELLED;
			return 0;
		}
	}
	if (mode == RL_STORAGE_PORTABLE) {
		if (wcslen(portable_root) >= root_capacity) {
			*error_code = ERROR_BUFFER_OVERFLOW;
			return 0;
		}
		memcpy(root, portable_root, (wcslen(portable_root) + 1u) * sizeof(*root));
	} else {
		if (wcslen(installed_root) >= root_capacity) {
			*error_code = ERROR_BUFFER_OVERFLOW;
			return 0;
		}
		memcpy(root, installed_root, (wcslen(installed_root) + 1u) * sizeof(*root));
	}
	if (!rl_storage_create_layout(root, error_code)) return 0;
	if (!rl_storage_write_marker(root, mode, error_code)) return 0;
	*selected = mode;
	return 1;
}
