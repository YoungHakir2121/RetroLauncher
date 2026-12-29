!ifndef VERSION
!define VERSION "1.0.0"
!endif

Unicode true
Name "RetroLaunch"
OutFile "..\dist\RetroLaunch-Setup-${VERSION}.exe"
InstallDir "$LOCALAPPDATA\Programs\RetroLaunch"
RequestExecutionLevel user
SetCompressor /SOLID lzma

Page directory
Page instfiles
Section "RetroLaunch"
  SetOutPath "$INSTDIR"
  File "..\build\RetroLaunch.exe"
  File "..\resources\RetroLaunch.exe.manifest"
  WriteUninstaller "$INSTDIR\Uninstall.exe"
  CreateDirectory "$SMPROGRAMS\RetroLaunch"
  CreateShortCut "$SMPROGRAMS\RetroLaunch\RetroLaunch.lnk" "$INSTDIR\RetroLaunch.exe"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\RetroLaunch" "DisplayName" "RetroLaunch"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\RetroLaunch" "DisplayVersion" "${VERSION}"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\RetroLaunch" "UninstallString" "$INSTDIR\Uninstall.exe"
SectionEnd

Section "Desktop shortcut"
  CreateShortCut "$DESKTOP\RetroLaunch.lnk" "$INSTDIR\RetroLaunch.exe"
SectionEnd

Section "Uninstall"
  MessageBox MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2 \
    "Remove RetroLaunch profiles, keys, worlds, and downloaded game data?$\n$\nYes removes user data. No keeps data (recommended)." \
    /SD IDNO IDYES remove_data
  Goto finish_files
remove_data:
  RMDir /r "$LOCALAPPDATA\RetroLaunch"
finish_files:
  Delete "$INSTDIR\RetroLaunch.exe"
  Delete "$INSTDIR\RetroLaunch.exe.manifest"
  Delete "$INSTDIR\Uninstall.exe"
  RMDir "$INSTDIR"
  Delete "$SMPROGRAMS\RetroLaunch\RetroLaunch.lnk"
  RMDir "$SMPROGRAMS\RetroLaunch"
  Delete "$DESKTOP\RetroLaunch.lnk"
  DeleteRegKey HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\RetroLaunch"
SectionEnd
