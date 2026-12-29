#include "retrolaunch.h"

#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#include <wincrypt.h>
#endif


int rl_profile_name_valid(const char *name) {
	size_t length;
	size_t i;
	if (!name) return 0;
	length = strlen(name);
	if (length < RL_PROFILE_MIN || length > RL_PROFILE_MAX) return 0;
	for (i = 0u; i < length; ++i)
		if (!((name[i] >= 'A' && name[i] <= 'Z')
		   || (name[i] >= 'a' && name[i] <= 'z')
		   || (name[i] >= '0' && name[i] <= '9')
		   || name[i] == '_')) return 0;
	return 1;
}

int rl_profile_offline_uuid(const char *name, char out[37]) {
	char input[40];
	unsigned char digest[16];
	size_t input_length;
	if (!rl_profile_name_valid(name) || !out) return 0;
	input_length = (size_t)snprintf(input, sizeof(input), "OfflinePlayer:%s", name);
	if (input_length >= sizeof(input)) return 0;
#ifdef _WIN32
	{
		HCRYPTPROV provider = 0;
		HCRYPTHASH hash = 0;
		DWORD digest_size = (DWORD)sizeof(digest);
		if (!CryptAcquireContextA(&provider, NULL, NULL, PROV_RSA_FULL,
		                          CRYPT_VERIFYCONTEXT)) return 0;
		if (!CryptCreateHash(provider, CALG_MD5, 0, 0, &hash)) {
			CryptReleaseContext(provider, 0);
			return 0;
		}
		if (!CryptHashData(hash, (const BYTE *)input, (DWORD)input_length, 0)
		 || !CryptGetHashParam(hash, HP_HASHVAL, digest, &digest_size, 0)) {
			CryptDestroyHash(hash);
			CryptReleaseContext(provider, 0);
			return 0;
		}
		CryptDestroyHash(hash);
		CryptReleaseContext(provider, 0);
	}
#else
	return 0;
#endif
	digest[6] = (unsigned char)((digest[6] & 0x0fu) | 0x30u);
	digest[8] = (unsigned char)((digest[8] & 0x3fu) | 0x80u);
	(void)snprintf(out, 37,
		"%02x%02x%02x%02x-%02x%02x-%02x%02x-%02x%02x-%02x%02x%02x%02x%02x%02x",
		digest[0], digest[1], digest[2], digest[3],
		digest[4], digest[5], digest[6], digest[7],
		digest[8], digest[9], digest[10], digest[11],
		digest[12], digest[13], digest[14], digest[15]);
	return 1;
}
