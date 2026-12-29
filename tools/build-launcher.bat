@echo off
setlocal
set "CC=i686-w64-mingw32-gcc"
where "%CC%" >nul 2>nul
if errorlevel 1 (
  echo ERROR: Pinned i686 MinGW-w64 compiler is not on PATH.
  exit /b 1
)
if not exist build mkdir build
"%CC%" -std=c99 -Os -Wall -Wextra -Werror -march=pentium3 -mtune=pentium3 -mno-sse2 -mfpmath=387 -D_WIN32_WINNT=0x0501 -DWINVER=0x0501 -static -mwindows -municode -Wl,--major-subsystem-version,5,--minor-subsystem-version,1 -o build\RetroLaunch.exe src\app\main.c src\profiles\profile.c src\platform\paths.c src\platform\storage_win32.c src\minecraft\metadata.c src\download\hash.c src\java\java.c src\minecraft\rules.c src\platform\log.c -Iinclude -ladvapi32 -lshell32 -lcomctl32 -luser32
if errorlevel 1 exit /b 1
copy /Y resources\RetroLaunch.exe.manifest build\RetroLaunch.exe.manifest >nul
if errorlevel 1 exit /b 1
echo Built build\RetroLaunch.exe; run all verification scripts before distribution.
endlocal
