#include "retrolaunch.h"

#ifdef _WIN32
#include <windows.h>
#include <winreg.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static int rl_pe_is_x86(const wchar_t *path) {
	HANDLE file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
	unsigned char dos[64], pe[24];
	DWORD read=0;
	DWORD pe_offset;
	if(file==INVALID_HANDLE_VALUE)return -1;
	if(!ReadFile(file,dos,sizeof(dos),&read,NULL)||read!=sizeof(dos)||dos[0]!='M'||dos[1]!='Z'){CloseHandle(file);return -1;}
	pe_offset=(DWORD)dos[60]|((DWORD)dos[61]<<8)|((DWORD)dos[62]<<16)|((DWORD)dos[63]<<24);
	if(SetFilePointer(file,(LONG)pe_offset,NULL,FILE_BEGIN)==INVALID_SET_FILE_POINTER||!ReadFile(file,pe,sizeof(pe),&read,NULL)||read!=sizeof(pe)||pe[0]!='P'||pe[1]!='E'){CloseHandle(file);return -1;}
	CloseHandle(file);
	return pe[4]==0x4c && pe[5]==0x01 ? 32 : pe[4]==0x64 && pe[5]==0x86 ? 64 : -1;
}

static int rl_copy_runtime(HKEY root, const wchar_t *path, const wchar_t *version,
                           rl_java_runtime *runtime) {
	HKEY key;
	wchar_t java_home[RL_DATA_ROOT_MAX], exe[RL_DATA_ROOT_MAX];
	DWORD size;
	long rc=RegOpenKeyExW(root,path,0,KEY_READ,&key);
	if(rc!=ERROR_SUCCESS)return 0;
	size=sizeof(java_home); rc=RegQueryValueExW(key,L"JavaHome",NULL,NULL,(LPBYTE)java_home,&size);
	if(rc!=ERROR_SUCCESS||size>=sizeof(java_home)){RegCloseKey(key);return 0;}
	_snwprintf(exe,RL_DATA_ROOT_MAX,L"%s\\bin\\java.exe",java_home);
	wcscpy(runtime->path,exe);
	runtime->architecture=rl_pe_is_x86(exe);
	runtime->valid=runtime->architecture>0;
	/* Major version is filled conservatively from the registry key name
	   only as a metadata-confirmed registry fact, not inferred from architecture. */
	runtime->major=(int)_wtoi(version);
	if(runtime->major<1){
		const wchar_t *dot=wcschr(version,L'.');
		runtime->major=dot?(int)_wtoi(version):8;
	}
	RegCloseKey(key);
	return runtime->valid;
}

int rl_java_detect(rl_java_runtime *runtime) {
	static const wchar_t *const roots[]={
		L"SOFTWARE\\JavaSoft\\Java Runtime Environment",
		L"SOFTWARE\\JavaSoft\\Java Development Kit",
		L"SOFTWARE\\Eclipse Adoptium\\JDK",
		L"SOFTWARE\\BellSoft\\Liberica"
	};
	HKEY key;
	DWORD i,j;
	if(!runtime)return 0;
	memset(runtime,0,sizeof(*runtime));
	for(i=0;i<sizeof(roots)/sizeof(roots[0]);++i){
		if(RegOpenKeyExW(HKEY_LOCAL_MACHINE,roots[i],0,KEY_READ,&key)==ERROR_SUCCESS){
			for(j=0;j<64u;++j){
				wchar_t sub[128];DWORD sub_size=sizeof(sub)/sizeof(sub[0]);
				wchar_t path[256];
				if(RegEnumKeyExW(key,j,sub,&sub_size,NULL,NULL,NULL,NULL)!=ERROR_SUCCESS)break;
				_snwprintf(path,256,L"%s\\%s",roots[i],sub);
				if(rl_copy_runtime(HKEY_LOCAL_MACHINE,path,sub,runtime)){RegCloseKey(key);return 1;}
			}
			RegCloseKey(key);
		}
	}
	return 0;
}

int rl_java_run(const wchar_t *java_exe,const wchar_t *command_line,const wchar_t *working_directory,DWORD *process_id){
	STARTUPINFOW startup;PROCESS_INFORMATION process;
	wchar_t executable[RL_DATA_ROOT_MAX];
	wchar_t full_line[32768];
	if(!java_exe||!command_line||process_id)return 0;
	*process_id=0;
	_snwprintf(executable,RL_DATA_ROOT_MAX,L"\"%s\"",java_exe);
	_snwprintf(full_line,32768,L"%s %s",executable,command_line);
	memset(&startup,0,sizeof(startup));startup.cb=sizeof(startup);
	memset(&process,0,sizeof(process));
	if(!CreateProcessW(java_exe,full_line,NULL,NULL,TRUE,CREATE_NO_WINDOW,NULL,working_directory,&startup,&process))return 0;
	*process_id=process.dwProcessId;
	CloseHandle(process.hThread);
	CloseHandle(process.hProcess);
	return 1;
}
#else
int rl_java_detect(rl_java_runtime *runtime){(void)runtime;return 0;}
int rl_java_run(const wchar_t *java_exe,const wchar_t *command_line,const wchar_t *working_directory,DWORD *process_id){(void)java_exe;(void)command_line;(void)working_directory;(void)process_id;return 0;}
#endif
