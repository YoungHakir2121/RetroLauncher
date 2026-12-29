#include "retrolaunch.h"

#include <string.h>

#ifdef _WIN32
#define RL_PATH_SEPARATOR '\\'
#else
#define RL_PATH_SEPARATOR '/'
#endif

static int rl_component_is_reserved(const char *start, size_t length) {
	static const char *const names[] = {"CON", "PRN", "AUX", "NUL"};
	size_t stem_length = 0u;
	size_t i;
	char stem[5];
	while (stem_length < length && start[stem_length] != '.') ++stem_length;
	if (stem_length == 0u || stem_length > 4u) return 0;
	for (i = 0; i < stem_length; ++i) {
		char c = start[i];
		stem[i] = (c >= 'a' && c <= 'z') ? (char)(c - 'a' + 'A') : c;
	}
	stem[stem_length] = '\0';
	for (i = 0; i < sizeof(names) / sizeof(names[0]); ++i)
		if (strcmp(stem, names[i]) == 0) return 1;
	return (stem_length == 4u
	     && ((memcmp(stem, "COM", 3u) == 0) || (memcmp(stem, "LPT", 3u) == 0))
	     && stem[3] >= '1' && stem[3] <= '9');
}

int rl_safe_relative_path(const char *path) {
	size_t length, component_start, i;
	if (!path || path[0] == '\0') return 0;
	length = strlen(path);
	if (length > RL_RELATIVE_PATH_MAX) return 0;
	if (path[0] == '/' || path[0] == '\\') return 0;
	if (strlen(path) >= 2u
	 && (((path[0] >= 'A' && path[0] <= 'Z')
	   || (path[0] >= 'a' && path[0] <= 'z')) && path[1] == ':'))
		return 0;
	component_start = 0u;
	for (i = 0u; i <= length; ++i) {
		unsigned char c = (unsigned char)path[i];
		if (c != '\0' && c != '/' && c != '\\') {
			if (c < 32u || c == ':' || c == '"' || c == '<' || c == '>'
			 || c == '|' || c == '?' || c == '*') return 0;
			continue;
		}
		{
			size_t component_length = i - component_start;
			if (component_length == 0u || component_length > 128u) return 0;
			if ((component_length == 1u && path[component_start] == '.')
			 || (component_length == 2u && path[component_start] == '.'
			  && path[component_start + 1u] == '.')) return 0;
			if (path[i - 1u] == '.' || path[i - 1u] == ' ') return 0;
			if (rl_component_is_reserved(path + component_start, component_length))
				return 0;
		}
		component_start = i + 1u;
	}
	return 1;
}

int rl_path_join(const char *root, const char *name, char *out, size_t out_size) {
	size_t root_length, name_length;
	if (!root || !name || !out || out_size == 0u) return 0;
	if (!rl_safe_relative_path(name)) return 0;
	root_length = strlen(root);
	name_length = strlen(name);
	if (root_length >= out_size || name_length >= out_size) return 0;
	if (name_length > out_size - root_length - 1u) return 0;
	if (root_length > 0u && root[root_length - 1u] != '\\'
	 && root[root_length - 1u] != '/') {
		if (name_length > out_size - root_length - 2u) return 0;
	}
	memcpy(out, root, root_length);
	if (root_length > 0u && out[root_length - 1u] != '\\' && out[root_length - 1u] != '/')
		out[root_length++] = RL_PATH_SEPARATOR;
	memcpy(out + root_length, name, name_length + 1u);
	return 1;
}
