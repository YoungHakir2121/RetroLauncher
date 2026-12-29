#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "retrolaunch.h"

static const wchar_t rl_window_class[] = L"RetroLaunchMainWindow";

static LRESULT CALLBACK rl_window_proc(HWND window, UINT message,
                                       WPARAM wparam, LPARAM lparam) {
	(void)lparam;
	switch (message) {
	case WM_DESTROY:
		PostQuitMessage(0);
		return 0;
	case WM_PAINT: {
		PAINTSTRUCT paint;
		HDC dc = BeginPaint(window, &paint);
		const wchar_t text[] = L"RetroLaunch";
		TextOutW(dc, 16, 16, text, (int)(sizeof(text) / sizeof(text[0]) - 1));
		EndPaint(window, &paint);
		return 0;
	}
	default:
		return DefWindowProcW(window, message, wparam, lparam);
	}
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE previous, PWSTR command_line,
                    int show_command) {
	WNDCLASSW window_class;
	HWND window;
	MSG message;
	int result;
	rl_storage_mode storage_mode;
	wchar_t data_root[MAX_PATH];
	DWORD storage_error;
	(void)previous;
	(void)command_line;

	if (!rl_storage_initialize(RL_STORAGE_AUTO, &storage_mode, data_root,
	                           sizeof(data_root) / sizeof(data_root[0]),
	                           &storage_error)) {
		wchar_t message_text[160];
		if (storage_error == ERROR_CANCELLED) return 0;
		(void)wsprintfW(message_text,
			L"RetroLaunch could not access its data directory (Windows error %lu).",
			(unsigned long)storage_error);
		MessageBoxW(NULL, message_text, L"RetroLaunch", MB_OK | MB_ICONERROR);
		return 1;
	}
	ZeroMemory(&window_class, sizeof(window_class));
	window_class.lpfnWndProc = rl_window_proc;
	window_class.hInstance = instance;
	window_class.hIcon = LoadIconW(NULL, IDI_APPLICATION);
	window_class.hCursor = LoadCursorW(NULL, IDC_ARROW);
	window_class.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
	window_class.lpszClassName = rl_window_class;
	if (!RegisterClassW(&window_class)) {
		MessageBoxW(NULL, L"Could not register the application window.",
		            L"RetroLaunch", MB_OK | MB_ICONERROR);
		return 1;
	}

	window = CreateWindowExW(0, rl_window_class,
	                         storage_mode == RL_STORAGE_PORTABLE
	                         ? L"RetroLaunch (Portable)" : L"RetroLaunch (Installed)",
	                         WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
	                         640, 420, NULL, NULL, instance, NULL);
	if (!window) {
		MessageBoxW(NULL, L"Could not create the application window.",
		            L"RetroLaunch", MB_OK | MB_ICONERROR);
		return 1;
	}
	ShowWindow(window, show_command);
	UpdateWindow(window);
	while ((result = (int)GetMessageW(&message, NULL, 0, 0)) > 0) {
		TranslateMessage(&message);
		DispatchMessageW(&message);
	}
	if (result == -1) {
		MessageBoxW(window, L"The application message loop failed.",
		            L"RetroLaunch", MB_OK | MB_ICONERROR);
		return 1;
	}
	return (int)message.wParam;
}
