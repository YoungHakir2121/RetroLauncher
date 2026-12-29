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
		CHECK(rl_profile_offline_uuid("test", uuid));
		CHECK(strcmp(uuid, "530fa97a-357f-3c19-94d3-0c5c65c18fe8") == 0);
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
	CHECK(rl_safe_archive_member("assets/item.json"));
	CHECK(!rl_safe_archive_member("../evil"));
	{
		char sha[41];
		CHECK(rl_sha1((const unsigned char *)"abc", 3u, sha));
		CHECK(strcmp(sha, "a9993e364706816aba3e25717850c26c9cd0d89d") == 0);
	}
	{
		const char json[]="{\"id\":\"1.20.4\",\"mainClass\":\"net.minecraft.client.main.Main\"}";
		char value[64];
		CHECK(rl_json_string_field(json,"id",value,sizeof(value)));
		CHECK(strcmp(value,"1.20.4")==0);
		CHECK(!rl_json_string_field(json,"missing",value,sizeof(value)));
	}
	{
		char args[512];
		CHECK(rl_metadata_substitute("--username ${auth_player_name} --gameDir ${game_directory}",
			"Steve","C:\\data","C:\\assets","1.20.4","net.minecraft.client.Main","C:\\natives",
			args,sizeof(args)));
		CHECK(strstr(args,"Steve")!=NULL);
		CHECK(strstr(args,"C:\\data")!=NULL);
	}
	{
		char quoted[256];
		int allowed=0;
		CHECK(rl_windows_arg_quote("C:\\Program Files\\Minecraft",quoted,sizeof(quoted)));
		CHECK(strcmp(quoted,"\"C:\\Program Files\\Minecraft\"")==0);
		CHECK(!rl_windows_arg_quote("bad\narg",quoted,sizeof(quoted)));
		CHECK(rl_minecraft_rules_allow("{\"action\":\"allow\",\"os\":{\"name\":\"windows\"}}","windows","x86",&allowed));
		CHECK(allowed==1);
		CHECK(rl_minecraft_rules_allow("{\"action\":\"disallow\",\"os\":{\"name\":\"windows\"}}","linux","x86",&allowed));
		CHECK(allowed==1);
	}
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
