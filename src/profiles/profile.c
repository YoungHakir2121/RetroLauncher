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

static void rl_md5_transform(uint32_t state[4], const unsigned char block[64]) {
	uint32_t x[16], a, b, c, d, f, g, temp;
	static const uint32_t s[64] = {
		7,12,17,22,7,12,17,22,7,12,17,22,7,12,17,22,
		5,9,14,20,5,9,14,20,5,9,14,20,5,9,14,20,
		4,11,16,23,4,11,16,23,4,11,16,23,4,11,16,23,
		6,10,15,21,6,10,15,21,6,10,15,21,6,10,15,21
	};
	static const uint32_t k[64] = {
		0xd76aa478u,0xe8c7b756u,0x242070dbu,0xc1bdceeeu,0xf57c0fafu,0x4787c62au,0xa8304613u,0xfd469501u,
		0x698098d8u,0x8b44f7afu,0xffff5bb1u,0x895cd7beu,0x6b901122u,0xfd987193u,0xa679438eu,0x49b40821u,
		0xf61e2562u,0xc040b340u,0x265e5a51u,0xe9b6c7aa,0xd62f105du,0x02441453u,0xd8a1e681u,0xe7d3fbc8u,
		0x21e1cde6u,0xc33707d6u,0xf4d50d87u,0x455a14edu,0xa9e3e905u,0xfcefa3f8u,0x676f02d9u,0x8d2a4c8au,
		0xfffa3942u,0x8771f681u,0x6d9d6122u,0xfde5380cu,0xa4beea44u,0x4bdecfa9u,0xf6bb4b60u,0xbebfbc70u,
		0x289b7ec6u,0xeaa127fau,0xd4ef3085u,0x04881d05u,0xd9d4d039u,0xe6db99e5u,0x1fa27cf8u,0xc4ac5665u,
		0xf4292244u,0x432aff97u,0xab9423a7u,0xfc93a039u,0x655b59c3u,0x8f0ccc92u,0xffeff47du,0x85845dd1u,
		0x6fa87e4fu,0xfe2ce6e0u,0xa3014314u,0x4e0811a1u,0xf7537e82u,0xbd3af235u,0x2ad7d2bbu,0xeb86d391u
	};
	size_t i;
	for (i = 0u; i < 16u; ++i)
		x[i] = (uint32_t)block[i*4] | ((uint32_t)block[i*4+1] << 8)
		     | ((uint32_t)block[i*4+2] << 16) | ((uint32_t)block[i*4+3] << 24);
	a=state[0]; b=state[1]; c=state[2]; d=state[3];
	for (i=0u;i<64u;++i) {
		if (i<16u) { f=(b&c)|((~b)&d); g=(uint32_t)i; }
		else if (i<32u) { f=(d&b)|((~d)&c); g=(uint32_t)(5u*i+1u)%16u; }
		else if (i<48u) { f=b^c^d; g=(uint32_t)(3u*i+5u)%16u; }
		else { f=c^(b|(~d)); g=(uint32_t)(7u*i)%16u; }
		temp=d; d=c; c=b;
		f += a+k[i]+x[g];
		f=(f<<s[i])|(f>>(32u-s[i]));
		b += f;
		a=temp;
	}
	state[0]+=a; state[1]+=b; state[2]+=c; state[3]+=d;
}

static int rl_md5(const unsigned char *input, size_t input_length, unsigned char digest[16]) {
	uint32_t state[4]={0x67452301u,0xefcdab89u,0x98badcfeu,0x10325476u};
	unsigned char block[64];
	uint64_t bit_length=(uint64_t)input_length*8u;
	size_t offset=0u, used, i;
	while (input_length-offset>=64u) {
		memcpy(block,input+offset,64u); rl_md5_transform(state,block); offset+=64u;
	}
	used=input_length-offset; memcpy(block,input+offset,used);
	block[used++]=0x80u;
	if (used>56u) {
		memset(block+used,0,64u-used); rl_md5_transform(state,block); used=0u;
	}
	memset(block+used,0,56u-used);
	for(i=0u;i<8u;++i) block[56u+i]=(unsigned char)(bit_length>>(8u*i));
	rl_md5_transform(state,block);
	for(i=0u;i<4u;++i) {
		digest[i]=(unsigned char)(state[0]>>(8u*i));
		digest[4+i]=(unsigned char)(state[1]>>(8u*i));
		digest[8+i]=(unsigned char)(state[2]>>(8u*i));
		digest[12+i]=(unsigned char)(state[3]>>(8u*i));
	}
	return 1;
}

int rl_profile_offline_uuid(const char *name, char out[37]) {
	char input[40];
	unsigned char digest[16];
	size_t input_length;
	if (!rl_profile_name_valid(name) || !out) return 0;
	input_length=(size_t)snprintf(input,sizeof(input),"OfflinePlayer:%s",name);
	if(input_length>=sizeof(input)||!rl_md5((const unsigned char *)input,input_length,digest)) return 0;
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

#ifdef _WIN32
static int rl_profile_store_join(const wchar_t *root, wchar_t *out, size_t capacity) {
	size_t root_length=wcslen(root);
	static const wchar_t suffix[] = L"\\profiles\\profiles.txt";
	size_t suffix_length=sizeof(suffix)/sizeof(suffix[0])-1u;
	if(root_length+suffix_length>=capacity) return 0;
	memcpy(out,root,(root_length+1u)*sizeof(wchar_t));
	if(root_length==0u||out[root_length-1u]!=L'\\') out[root_length++]=L'\\';
	else suffix_length=0u;
	memcpy(out+(root_length), (suffix_length ? suffix+1 : suffix),
	       (wcslen(suffix_length ? suffix+1 : suffix)+1u)*sizeof(wchar_t));
	return 1;
}

int rl_profile_store_load(const wchar_t *data_root, rl_profile_store *store) {
	wchar_t path[RL_DATA_ROOT_MAX];
	HANDLE file;
	char buffer[4096];
	DWORD read=0;
	char *line, *next;
	if(!store||!data_root||wcslen(data_root)>=RL_DATA_ROOT_MAX) return 0;
	wcscpy(store->data_root,data_root); store->count=0; store->selected[0]='\0';
	if(!rl_profile_store_join(data_root,path,RL_DATA_ROOT_MAX)) return 0;
	file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
	if(file==INVALID_HANDLE_VALUE) return GetLastError()==ERROR_FILE_NOT_FOUND ? 1 : 0;
	if(!ReadFile(file,buffer,sizeof(buffer)-1u,&read,NULL)){CloseHandle(file);return 0;}
	CloseHandle(file); buffer[read]='\0';
	line=buffer;
	while(line&&*line&&store->count<64){
		next=strchr(line,'\n'); if(next)*next++='\0';
		if(line[0]=='!'&&line[1]=='='){strncpy(store->selected,line+2,RL_PROFILE_MAX);store->selected[RL_PROFILE_MAX]='\0';}
		else if(line[0]!='#'&&strlen(line)<=RL_PROFILE_MAX&&rl_profile_name_valid(line)){
			strncpy(store->profiles[store->count].name,line,RL_PROFILE_MAX);
			store->profiles[store->count].name[RL_PROFILE_MAX]='\0';
			rl_profile_offline_uuid(line,store->profiles[store->count].uuid);
			store->count++;
		}
		line=next;
	}
	return 1;
}

int rl_profile_store_save(const rl_profile_store *store) {
	wchar_t path[RL_DATA_ROOT_MAX], temp[RL_DATA_ROOT_MAX+16];
	HANDLE file;
	DWORD written;
	char line[80];
	size_t i;
	if(!store||wcslen(store->data_root)>=RL_DATA_ROOT_MAX) return 0;
	if(!rl_profile_store_join(store->data_root,path,RL_DATA_ROOT_MAX)) return 0;
	wcscpy(temp,path); wcscat(temp,L".tmp");
	file=CreateFileW(temp,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
	if(file==INVALID_HANDLE_VALUE)return 0;
	for(i=0;i<(size_t)store->count;++i){
		_snprintf(line,sizeof(line),"%s\n",store->profiles[i].name);
		if(!WriteFile(file,line,(DWORD)strlen(line),(LPDWORD)&written,NULL)||written!=strlen(line)){CloseHandle(file);DeleteFileW(temp);return 0;}
	}
	if(store->selected[0]){
		_snprintf(line,sizeof(line),"!=%s\n",store->selected);
		if(!WriteFile(file,line,(DWORD)strlen(line),(LPDWORD)&written,NULL)||written!=strlen(line)){CloseHandle(file);DeleteFileW(temp);return 0;}
	}
	if(!FlushFileBuffers(file)||!CloseHandle(file)){DeleteFileW(temp);return 0;}
	if(!MoveFileExW(temp,path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){DeleteFileW(temp);return 0;}
	return 1;
}

int rl_profile_store_add(rl_profile_store *store,const char *name){
	size_t i;
	if(!store||!rl_profile_name_valid(name)||store->count>=64)return 0;
	for(i=0;i<(size_t)store->count;++i)if(strcmp(store->profiles[i].name,name)==0)return 0;
	strcpy(store->profiles[store->count].name,name);
	if(!rl_profile_offline_uuid(name,store->profiles[store->count].uuid))return 0;
	store->count++; if(store->selected[0]=='\0')strcpy(store->selected,name);
	return rl_profile_store_save(store);
}
int rl_profile_store_rename(rl_profile_store *store,const char *old_name,const char *new_name){
	size_t i;
	if(!store||!rl_profile_name_valid(new_name))return 0;
	for(i=0;i<(size_t)store->count;++i)if(strcmp(store->profiles[i].name,old_name)==0){
		strcpy(store->profiles[i].name,new_name); rl_profile_offline_uuid(new_name,store->profiles[i].uuid);
		if(strcmp(store->selected,old_name)==0)strcpy(store->selected,new_name);
		return rl_profile_store_save(store);
	}
	return 0;
}
int rl_profile_store_delete(rl_profile_store *store,const char *name){
	size_t i,j;
	if(!store)return 0;
	for(i=0;i<(size_t)store->count;++i)if(strcmp(store->profiles[i].name,name)==0){
		for(j=i;j+1<(size_t)store->count;++j)store->profiles[j]=store->profiles[j+1];
		store->count--;
		if(strcmp(store->selected,name)==0){store->selected[0]='\0';if(store->count)strcpy(store->selected,store->profiles[0].name);}
		return rl_profile_store_save(store);
	}
	return 0;
}
int rl_profile_store_select(rl_profile_store *store,const char *name){
	size_t i;
	if(!store)return 0;
	for(i=0;i<(size_t)store->count;++i)if(strcmp(store->profiles[i].name,name)==0){
		strcpy(store->selected,name);return rl_profile_store_save(store);
	}
	return 0;
}
#endif
