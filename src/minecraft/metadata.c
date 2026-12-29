#include "retrolaunch.h"

#include <stdio.h>
#include <string.h>

int rl_json_string_field(const char *json, const char *key,
                         char *out, size_t out_size) {
	char needle[160];
	const char *p;
	size_t key_length, value_length, i;
	if(!json||!key||!out||out_size==0u)return 0;
	key_length=strlen(key);
	if(key_length==0u||key_length>120u)return 0;
	needle[0]='\"';
	memcpy(needle+1u,key,key_length);
	needle[key_length+1u]='\"';
	needle[key_length+2u]='\0';
	p=strstr(json,needle);
	if(!p)return 0;
	p=strchr(p+key_length+2u,':');
	if(!p)return 0;
	p++;
	while(*p==' '||*p=='\t'||*p=='\r'||*p=='\n')p++;
	if(*p!='\"')return 0;
	p++; value_length=0u;
	while(*p&&*p!='\"'){
		if(*p=='\\'){p++;if(!*p)return 0;}
		if(value_length>=out_size-1u||value_length>=8192u)return 0;
		if(*p=='\\'){
			p++;
			continue;
		}
		out[value_length++]=(char)*p++;
	}
	if(*p!='\"')return 0;
	out[value_length]='\0';
	/* Reject control characters after decoding. */
	for(i=0u;i<value_length;++i)if((unsigned char)out[i]<32u)return 0;
	return 1;
}

static int rl_append(char *out,size_t out_size,size_t *used,const char *text){
	size_t length=strlen(text);
	if(length>*used||length>out_size-*used-1u)return 0;
	memcpy(out+*used,text,length+1u); *used+=length; out[*used]='\0'; return 1;
}

int rl_metadata_substitute(const char *template_text,
                           const char *client_id, const char *root,
                           const char *assets_root, const char *version_name,
                           const char *main_class, const char *natives_dir,
                           char *out, size_t out_size) {
	const char *p=template_text;
	size_t used=0u;
	if(!template_text||!out||out_size==0u)return 0;
	out[0]='\0';
	while(*p){
		if(p[0]=='$'&&p[1]=='{'){
			const char *end=strchr(p+2,'}');
			char key[96];
			size_t key_length;
			if(!end)return 0;
			key_length=(size_t)(end-p-2);
			if(key_length==0u||key_length>=sizeof(key))return 0;
			memcpy(key,p+2,key_length);key[key_length]='\0';
			if(strcmp(key,"auth_player_name")==0) {
				if(!client_id||!rl_append(out,out_size,&used,client_id))return 0;
			} else if(strcmp(key,"game_directory")==0) {
				if(!root||!rl_append(out,out_size,&used,root))return 0;
			} else if(strcmp(key,"assets_root")==0) {
				if(!assets_root||!rl_append(out,out_size,&used,assets_root))return 0;
			} else if(strcmp(key,"assets_index_name")==0) {
				if(!version_name||!rl_append(out,out_size,&used,version_name))return 0;
			} else if(strcmp(key,"version_name")==0) {
				if(!version_name||!rl_append(out,out_size,&used,version_name))return 0;
			} else if(strcmp(key,"main_class")==0) {
				if(!main_class||!rl_append(out,out_size,&used,main_class))return 0;
			} else if(strcmp(key,"natives_directory")==0) {
				if(!natives_dir||!rl_append(out,out_size,&used,natives_dir))return 0;
			} else if(strcmp(key,"auth_uuid")==0) {
				char uuid[37];
				if(!client_id||!rl_profile_offline_uuid(client_id,uuid))return 0;
				if(!rl_append(out,out_size,&used,uuid))return 0;
			} else if(strcmp(key,"auth_access_token")==0) {
				if(!rl_append(out,out_size,&used,"offline"))return 0;
			} else if(strcmp(key,"user_type")==0) {
				if(!rl_append(out,out_size,&used,"legacy"))return 0;
			} else if(strcmp(key,"user_properties")==0) {
				if(!rl_append(out,out_size,&used,"{}"))return 0;
			} else return 0;
			p=end+1;
		} else {
			if(used+1u>=out_size)return 0;
			out[used++]=(char)*p++;
			out[used]='\0';
		}
	}
	return 1;
}

int rl_safe_archive_member(const char *name) {
	return rl_safe_relative_path(name);
}
