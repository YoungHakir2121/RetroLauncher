#include "retrolaunch.h"

#ifdef _WIN32
#include <windows.h>
#include <stdio.h>

int rl_log_write(const wchar_t *data_root, const wchar_t *line) {
	wchar_t path[RL_DATA_ROOT_MAX];
	wchar_t temp[RL_DATA_ROOT_MAX+16];
	HANDLE file;
	char utf8[1025];
	DWORD written;
	int length;
	size_t root_length;
	if(!data_root||!line||wcslen(line)>1024u)return 0;
	root_length=wcslen(data_root);
	if(root_length+32u>=RL_DATA_ROOT_MAX)return 0;
	wcscpy(path,data_root);
	if(path[root_length-1u]!=L'\\')wcscat(path,L"\\");
	wcscat(path,L"logs\\RetroLaunch.log");
	wcscpy(temp,path);wcscat(temp,L".tmp");
	length=WideCharToMultiByte(CP_UTF8,0,line,-1,utf8,sizeof(utf8)-1,NULL,NULL);
	if(length<=0)return 0;
	file=CreateFileW(temp,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,
	                 FILE_ATTRIBUTE_NORMAL,NULL);
	if(file==INVALID_HANDLE_VALUE)return 0;
	if(!WriteFile(file,utf8,(DWORD)(length-1),&written,NULL)
	   ||written!=(DWORD)(length-1)){CloseHandle(file);DeleteFileW(temp);return 0;}
	if(!WriteFile(file,"\r\n",2,&written,NULL)||written!=2){
		CloseHandle(file);DeleteFileW(temp);return 0;
	}
	if(!FlushFileBuffers(file)||!CloseHandle(file)){DeleteFileW(temp);return 0;}
	if(!MoveFileExW(temp,path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){
		DeleteFileW(temp);return 0;
	}
	return 1;
}
#else
int rl_log_write(const wchar_t *data_root,const wchar_t *line){
	(void)data_root;(void)line;return 0;
}
#endif
