#include "retrolaunch.h"

#include <ctype.h>
#include <string.h>

static int rl_match_os(const char *rules, const char *os_name) {
	const char *p=strstr(rules,"\"os\"");
	if(!p)return 1;
	p=strchr(p,':');
	if(!p)return -1;
	p++;
	while(*p==' '||*p=='\t')p++;
	if(*p!='{')return -1;
	p=strchr(p,'\"');
	if(!p)return -1;
	p=strchr(p+1,':');
	if(!p)return -1;
	p++;
	while(*p==' '||*p=='\t')p++;
	if(*p!='\"')return -1;
	p=strchr(p,'\"');
	if(!p)return -1;
	p++;
	if(!os_name)return -1;
	if(strncmp(p,os_name,strlen(os_name))==0
	   && (p[strlen(os_name)]=='\"'||p[strlen(os_name)]=='\\'))return 1;
	if(strncmp(p,"unknown",7u)==0)return -1;
	return 0;
}

static int rl_match_arch(const char *rules, const char *arch) {
	const char *p=strstr(rules,"\"arch\"");
	if(!p)return 1;
	p=strchr(p,':');
	if(!p)return -1;
	p++;
	while(*p==' '||*p=='\t')p++;
	if(*p!='{')return -1;
	p=strchr(p,'\"');
	if(!p)return -1;
	p=strchr(p+1,':');
	if(!p)return -1;
	p++;
	while(*p==' '||*p=='\t')p++;
	if(*p!='\"')return -1;
	p=strchr(p,'\"');
	if(!p)return -1;
	p++;
	if(!arch)return -1;
	if(strncmp(p,arch,strlen(arch))==0
	   && (p[strlen(arch)]=='\"'||p[strlen(arch)]=='\\'))return 1;
	if(strncmp(p,"unknown",7u)==0)return -1;
	return 0;
}

int rl_minecraft_rules_allow(const char *rules_json,
                             const char *os_name, const char *arch,
                             int *allowed) {
	const char *p;
	int action_allow;
	int os_match, arch_match;
	if(!rules_json||!allowed)return 0;
	p=strstr(rules_json,"\"action\"");
	if(!p)return -1;
	p=strchr(p,':');
	if(!p)return -1;
	p=strchr(p,'\"');
	if(!p)return -1;
	p++;
	if(strncmp(p,"allow",5u)==0)action_allow=1;
	else if(strncmp(p,"disallow",8u)==0)action_allow=0;
	else return -1;
	os_match=rl_match_os(rules_json,os_name);
	arch_match=rl_match_arch(rules_json,arch);
	if(os_match<0||arch_match<0)return -1;
	*allowed=os_match&&arch_match?action_allow:!action_allow;
	return 1;
}

int rl_windows_arg_quote(const char *argument, char *out, size_t out_size) {
	size_t i, used=0u;
	if(!argument||!out||out_size==0u)return 0;
	if(argument[0]=='\0'){
		if(out_size<3u)return 0;
		memcpy(out,"\"\"",3u);return 1;
	}
	for(i=0u;argument[i]!='\0';++i)
		if(argument[i]=='\r'||argument[i]=='\n'||argument[i]=='\0')return 0;
	if(!argument||used>=out_size)return 0;
	if(strpbrk(argument," \t\"")==NULL){
		size_t length=strlen(argument);
		if(length>=out_size)return 0;
		memcpy(out,argument,length+1u);return 1;
	}
	if(used+1u>=out_size)return 0;
	out[used++]='\"';
	{
		size_t slash=0u;
		for(i=0u;argument[i]!='\0';++i){
			if(argument[i]=='\\'){
				slash++;
			}else{
				if(argument[i]=='\"'){
					while(slash>0u){if(used+2u>=out_size)return 0;out[used++]='\\';out[used++]='\\';slash--;}
					if(used+2u>=out_size)return 0;
					out[used++]='\\';out[used++]='\"';
				}else{
					while(slash>0u){if(used+1u>=out_size)return 0;out[used++]='\\';slash--;}
					if(used+1u>=out_size)return 0;
					out[used++]=argument[i];
				}
			}
		}
		while(slash>0u){if(used+2u>=out_size)return 0;out[used++]='\\';out[used++]='\\';slash--;}
	}
	if(used+2u>=out_size)return 0;
	out[used++]='\"';out[used]='\0';
	return 1;
}
