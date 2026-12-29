#include "retrolaunch.h"

#include <stdio.h>
#include <string.h>

#define CHECK(condition) do { if (!(condition)) { fprintf(stderr, "FAIL: %s:%d\n", __FILE__, __LINE__); return 1; } } while (0)

int main(void) {
	char joined[128];

	CHECK(!rl_profile_name_valid(""));
	CHECK(!rl_profile_name_valid("ab"));
	CHECK(!rl_profile_name_valid("bad-name"));
	CHECK(!rl_profile_name_valid("more_than_sixteen!"));
	CHECK(rl_profile_name_valid("Steve"));
	CHECK(rl_profile_name_valid("Steve_123"));
#ifdef _WIN32
	{
		char uuid[37];
		CHECK(rl_profile_offline_uuid("test", uuid));
		CHECK(strcmp(uuid, "530fa97a-357f-3c19-94d3-0c5c65c18fe8") == 0);
	}
#else
	{
		char uuid[37];
		CHECK(!rl_profile_offline_uuid("test", uuid));
	}
#endif

	CHECK(!rl_safe_relative_path("../evil"));
	CHECK(!rl_safe_relative_path("a/../../evil"));
	CHECK(!rl_safe_relative_path("/absolute"));
	CHECK(!rl_safe_relative_path("C:\\evil"));
	CHECK(!rl_safe_relative_path("\\\\server\\share"));
	CHECK(!rl_safe_relative_path("a//b"));
	CHECK(!rl_safe_relative_path("./file"));
	CHECK(!rl_safe_relative_path("file/./child"));
	CHECK(!rl_safe_relative_path("folder/CON.txt"));
	CHECK(!rl_safe_relative_path("folder/com1.log"));
	CHECK(!rl_safe_relative_path("folder/name."));
	CHECK(!rl_safe_relative_path("folder/name "));
	CHECK(!rl_safe_relative_path("folder/na:me"));
	CHECK(rl_safe_relative_path("assets/item.json"));
	{
		char long_path[RL_RELATIVE_PATH_MAX + 2];
		memset(long_path, 'a', sizeof(long_path) - 1u);
		long_path[sizeof(long_path) - 1u] = '\0';
		CHECK(!rl_safe_relative_path(long_path));
	}

	CHECK(rl_path_join("C:\\RetroLaunch", "profiles\\main.json", joined, sizeof(joined)));
	CHECK(strcmp(joined, "C:\\RetroLaunch\\profiles\\main.json") == 0);
	CHECK(!rl_path_join("C:\\RetroLaunch", "..\\evil", joined, sizeof(joined)));

	puts("PASS");
	return 0;
}
