#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commctrl.h>
#include <stdio.h>
#include "retrolaunch.h"

#define IDC_PROFILE_LIST 1001
#define IDC_PROFILE_NAME 1002
#define IDC_PROFILE_ADD 1003
#define IDC_PROFILE_RENAME 1004
#define IDC_PROFILE_DELETE 1005
#define IDC_VERSION_LIST 1006
#define IDC_JAVA_PATH 1007
#define IDC_PLAY 1008
#define IDC_LOG 1009
#define IDC_FRIENDS_STATUS 1010

static rl_profile_store profile_store;
static wchar_t storage_root[RL_DATA_ROOT_MAX];
static rl_java_runtime java_runtime;

static void rl_append_log(HWND log, const wchar_t *text) {
	int length = GetWindowTextLengthW(log);
	SendMessageW(log, EM_SETSEL, (WPARAM)length, (LPARAM)length);
	SendMessageW(log, EM_REPLACESEL, FALSE, (LPARAM)text);
	SendMessageW(log, EM_REPLACESEL, FALSE, (LPARAM)L"\r\n");
}

static void rl_refresh_profiles(HWND window) {
	HWND list=GetDlgItem(window,IDC_PROFILE_LIST);
	SendMessageW(list,LB_RESETCONTENT,0,0);
	for(int i=0;i<profile_store.count;++i){
		wchar_t name[RL_PROFILE_MAX+1];
		MultiByteToWideChar(CP_UTF8,0,profile_store.profiles[i].name,-1,name,RL_PROFILE_MAX+1);
		SendMessageW(list,LB_ADDSTRING,0,(LPARAM)name);
		if(strcmp(profile_store.selected,profile_store.profiles[i].name)==0)
			SendMessageW(list,LB_SETCURSEL,i,0);
	}
}

static void rl_set_profile_selection(HWND window) {
	HWND list=GetDlgItem(window,IDC_PROFILE_LIST);
	int index=(int)SendMessageW(list,LB_GETCURSEL,0,0);
	if(index>=0&&index<profile_store.count){
		rl_profile_store_select(&profile_store,profile_store.profiles[index].name);
		HWND log=GetDlgItem(window,IDC_LOG);
		wchar_t text[160];
		_snwprintf(text,160,L"Selected profile: %S",profile_store.selected);
		rl_append_log(log,text);
	}
}

static LRESULT CALLBACK rl_window_proc(HWND window,UINT message,WPARAM wparam,LPARAM lparam) {
	switch(message){
	case WM_CREATE: {
		InitCommonControls();
		CreateWindowW(L"STATIC",L"Profiles",WS_CHILD|WS_VISIBLE,16,12,120,18,window,NULL,NULL,NULL);
		CreateWindowW(L"LISTBOX",NULL,WS_CHILD|WS_VISIBLE|WS_BORDER|LBS_NOTIFY|WS_VSCROLL,
			16,34,180,180,window,(HMENU)IDC_PROFILE_LIST,NULL,NULL);
		CreateWindowW(L"EDIT",L"",WS_CHILD|WS_VISIBLE|WS_BORDER|ES_AUTOHSCROLL,
			16,224,180,24,window,(HMENU)IDC_PROFILE_NAME,NULL,NULL);
		CreateWindowW(L"BUTTON",L"Add",WS_CHILD|WS_VISIBLE|BS_PUSHBUTTON,
			16,254,54,26,window,(HMENU)IDC_PROFILE_ADD,NULL,NULL);
		CreateWindowW(L"BUTTON",L"Rename",WS_CHILD|WS_VISIBLE|BS_PUSHBUTTON,
			78,254,70,26,window,(HMENU)IDC_PROFILE_RENAME,NULL,NULL);
		CreateWindowW(L"BUTTON",L"Delete",WS_CHILD|WS_VISIBLE|BS_PUSHBUTTON,
			156,254,40,26,window,(HMENU)IDC_PROFILE_DELETE,NULL,NULL);

		CreateWindowW(L"STATIC",L"Minecraft version",WS_CHILD|WS_VISIBLE,212,12,180,18,window,NULL,NULL,NULL);
		HWND versions=CreateWindowW(L"COMBOBOX",NULL,WS_CHILD|WS_VISIBLE|WS_BORDER|CBS_DROPDOWNLIST|WS_VSCROLL,
			212,34,260,120,window,(HMENU)IDC_VERSION_LIST,NULL,NULL);
		SendMessageW(versions,CB_ADDSTRING,0,(LPARAM)L"Manifest unavailable: offline cache not configured");
		SendMessageW(versions,CB_SETCURSEL,0,0);
		CreateWindowW(L"STATIC",L"Java runtime",WS_CHILD|WS_VISIBLE,212,76,180,18,window,NULL,NULL,NULL);
		CreateWindowW(L"EDIT",java_runtime.valid?java_runtime.path:L"No compatible runtime discovered",
			WS_CHILD|WS_VISIBLE|WS_BORDER|ES_AUTOHSCROLL,212,98,260,24,window,(HMENU)IDC_JAVA_PATH,NULL,NULL);
		CreateWindowW(L"BUTTON",L"Play",WS_CHILD|WS_VISIBLE|BS_DEFPUSHBUTTON,
			212,132,260,36,window,(HMENU)IDC_PLAY,NULL,NULL);
		CreateWindowW(L"STATIC",L"Friends / F2F",WS_CHILD|WS_VISIBLE,212,188,260,18,window,NULL,NULL,NULL);
		CreateWindowW(L"STATIC",L"Blocked: audited XP-compatible Noise/KCP/TLS dependencies are not pinned.",
			WS_CHILD|WS_VISIBLE|SS_LEFT,212,210,260,48,window,(HMENU)IDC_FRIENDS_STATUS,NULL,NULL);

		CreateWindowW(L"STATIC",L"Diagnostics",WS_CHILD|WS_VISIBLE,488,12,280,18,window,NULL,NULL,NULL);
		CreateWindowW(L"EDIT",L"",WS_CHILD|WS_VISIBLE|WS_BORDER|ES_MULTILINE|ES_AUTOVSCROLL|ES_READONLY|WS_VSCROLL,
			488,34,280,300,window,(HMENU)IDC_LOG,NULL,NULL);
		rl_refresh_profiles(window);
		return 0;
	}
	case WM_LBUTTONDOWN:
		break;
	case WM_COMMAND: {
		int id=LOWORD(wparam);
		HWND log=GetDlgItem(window,IDC_LOG);
		if(id==IDC_PROFILE_ADD||id==IDC_PROFILE_RENAME||id==IDC_PROFILE_DELETE){
			wchar_t wide[RL_PROFILE_MAX+1]; char name[RL_PROFILE_MAX+1];
			GetDlgItemTextW(window,IDC_PROFILE_NAME,wide,RL_PROFILE_MAX+1);
			WideCharToMultiByte(CP_UTF8,0,wide,-1,name,RL_PROFILE_MAX+1,NULL,NULL);name[RL_PROFILE_MAX]='\0';
			if(id==IDC_PROFILE_ADD&&!rl_profile_store_add(&profile_store,name))rl_append_log(log,L"Could not add profile: use 3-16 letters, digits, or underscores.");
			if(id==IDC_PROFILE_RENAME){
				int index=(int)SendDlgItemMessageW(window,IDC_PROFILE_LIST,LB_GETCURSEL,0,0);
				if(index>=0&&index<profile_store.count&&!rl_profile_store_rename(&profile_store,profile_store.profiles[index].name,name))
					rl_append_log(log,L"Could not rename profile.");
			}
			if(id==IDC_PROFILE_DELETE){
				int index=(int)SendDlgItemMessageW(window,IDC_PROFILE_LIST,LB_GETCURSEL,0,0);
				if(index>=0&&index<profile_store.count&&!rl_profile_store_delete(&profile_store,profile_store.profiles[index].name))
					rl_append_log(log,L"Could not delete profile.");
			}
			rl_refresh_profiles(window);
		}else if(id==IDC_PROFILE_LIST&&HIWORD(wparam)==LBN_SELCHANGE)rl_set_profile_selection(window);
		else if(id==IDC_PLAY){
			if(!java_runtime.valid)rl_append_log(log,L"Play unavailable: no compatible Java runtime was discovered.");
			else if(profile_store.selected[0]=='\0')rl_append_log(log,L"Play unavailable: create and select a profile.");
			else rl_append_log(log,L"Play unavailable: Minecraft metadata and verified download cache are not configured.");
		}
		return 0;
	}
	case WM_DESTROY:PostQuitMessage(0);return 0;
	case WM_PAINT:{
		PAINTSTRUCT ps;HDC dc=BeginPaint(window,&ps);EndPaint(window,&ps);return 0;
	}
	default:return DefWindowProcW(window,message,wparam,lparam);
	}
}

int WINAPI wWinMain(HINSTANCE instance,HINSTANCE previous,PWSTR command_line,int show_command){
	rl_storage_mode selected;
	DWORD storage_error=0;
	WNDCLASSW wc={0};
	HWND window;MSG message;
	int result;
	(void)previous;(void)command_line;
	if(!rl_storage_initialize(RL_STORAGE_AUTO,&selected,storage_root,RL_DATA_ROOT_MAX,&storage_error)){
		if(storage_error!=ERROR_CANCELLED)MessageBoxW(NULL,L"RetroLaunch could not initialize its data directory.",L"RetroLaunch",MB_OK|MB_ICONERROR);
		return storage_error==ERROR_CANCELLED?0:1;
	}
	profile_store.data_root[0]=L'\0';
	if(!rl_profile_store_load(storage_root,&profile_store)){
		MessageBoxW(NULL,L"RetroLaunch could not read the profile store.",L"RetroLaunch",MB_OK|MB_ICONERROR);
		return 1;
	}
	rl_java_detect(&java_runtime);
	wc.lpfnWndProc=rl_window_proc;wc.hInstance=instance;wc.hIcon=LoadIconW(NULL,IDI_APPLICATION);
	wc.hCursor=LoadCursorW(NULL,IDC_ARROW);wc.hbrBackground=(HBRUSH)(COLOR_WINDOW+1);wc.lpszClassName=L"RetroLaunchMainWindow";
	if(!RegisterClassW(&wc)){MessageBoxW(NULL,L"Could not register the application window.",L"RetroLaunch",MB_OK|MB_ICONERROR);return 1;}
	window=CreateWindowExW(0,L"RetroLaunchMainWindow",selected==RL_STORAGE_PORTABLE?L"RetroLaunch (Portable)":L"RetroLaunch (Installed)",
		WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX,CW_USEDEFAULT,CW_USEDEFAULT,800,380,NULL,NULL,instance,NULL);
	if(!window)return 1;
	ShowWindow(window,show_command);UpdateWindow(window);
	while((result=GetMessageW(&message,NULL,0,0))>0){TranslateMessage(&message);DispatchMessageW(&message);}
	return result==-1?1:(int)message.wParam;
}
