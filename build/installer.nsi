Unicode true
ManifestDPIAware true
Name "PalmPlay"
OutFile "${OUTFILE}"
InstallDir "$LOCALAPPDATA\Programs\PalmPlay"
InstallDirRegKey HKCU "Software\PalmPlay" "InstallLocation"
RequestExecutionLevel user
SetCompressor /SOLID lzma
SetCompressorDictSize 64
ShowInstDetails show
ShowUninstDetails show
VIProductVersion "1.0.10.0"
VIAddVersionKey /LANG=2052 "ProductName" "PalmPlay"
VIAddVersionKey /LANG=2052 "FileDescription" "PalmPlay Windows Installer"
VIAddVersionKey /LANG=2052 "FileVersion" "1.0.10.0"
VIAddVersionKey /LANG=2052 "ProductVersion" "1.0.10"
VIAddVersionKey /LANG=2052 "LegalCopyright" "PalmPlay"
!include "MUI2.nsh"
!include "LogicLib.nsh"
!include "x64.nsh"
!include "WinVer.nsh"

!define MUI_ICON "${ICONFILE}"
!define MUI_UNICON "${ICONFILE}"
!define MUI_ABORTWARNING
!define MUI_FINISHPAGE_RUN "$INSTDIR\PalmPlay.exe"
!define MUI_FINISHPAGE_RUN_TEXT "启动 PalmPlay"
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "SimpChinese"

Function .onInit
  StrCpy $INSTDIR "$LOCALAPPDATA\Programs\PalmPlay"
  StrCpy $INSTDIR "$LOCALAPPDATA\Programs\PalmPlay"
  ${IfNot} ${RunningX64}
    MessageBox MB_ICONSTOP "此安装包需要 64 位 Windows。"
    Abort
  ${EndIf}
  ${IfNot} ${AtLeastWin10}
    MessageBox MB_ICONSTOP "此安装包需要 Windows 10 或更新版本。"
    Abort
  ${EndIf}
FunctionEnd

Section "PalmPlay" Core
  SetShellVarContext current
  SetOutPath "$INSTDIR"
  File /r "${DISTDIR}\*"
  WriteRegStr HKCU "Software\PalmPlay" "InstallLocation" "$INSTDIR"
  WriteUninstaller "$INSTDIR\Uninstall.exe"
  CreateDirectory "$SMPROGRAMS\PalmPlay"
  CreateShortcut "$SMPROGRAMS\PalmPlay\PalmPlay.lnk" "$INSTDIR\PalmPlay.exe" "" "$INSTDIR\resources\app\build\palmplay.ico"
  CreateShortcut "$SMPROGRAMS\PalmPlay\卸载 PalmPlay.lnk" "$INSTDIR\Uninstall.exe"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\PalmPlay" "DisplayName" "PalmPlay"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\PalmPlay" "DisplayVersion" "1.0.10"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\PalmPlay" "DisplayIcon" "$INSTDIR\resources\app\build\palmplay.ico"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\PalmPlay" "Publisher" "PalmPlay"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\PalmPlay" "UninstallString" '$\"$INSTDIR\Uninstall.exe$\"'
  WriteRegDWORD HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\PalmPlay" "NoModify" 1
  WriteRegDWORD HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\PalmPlay" "NoRepair" 1
SectionEnd

Section "Uninstall"
  SetShellVarContext current
  Delete "$SMPROGRAMS\PalmPlay\PalmPlay.lnk"
  Delete "$SMPROGRAMS\PalmPlay\卸载 PalmPlay.lnk"
  RMDir "$SMPROGRAMS\PalmPlay"
  DeleteRegKey HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\PalmPlay"
  DeleteRegKey HKCU "Software\PalmPlay"
  RMDir /r "$INSTDIR\resources"
  RMDir /r "$INSTDIR\locales"
  Delete "$INSTDIR\*.dll"
  Delete "$INSTDIR\*.pak"
  Delete "$INSTDIR\*.bin"
  Delete "$INSTDIR\*.json"
  Delete "$INSTDIR\*.dat"
  Delete "$INSTDIR\version"
  Delete "$INSTDIR\LICENSE"
  Delete "$INSTDIR\LICENSES.chromium.html"
  Delete "$INSTDIR\PalmPlay.exe"
  Delete "$INSTDIR\Uninstall.exe"
  RMDir "$INSTDIR"
SectionEnd
