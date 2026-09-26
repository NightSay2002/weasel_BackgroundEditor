# -*- coding: utf-8 -*-
Unicode true
!include MUI2.nsh
!include FileFunc.nsh
!include x64.nsh
!include WinVer.nsh

!ifndef PACKAGE_DIR
!error "PACKAGE_DIR is required"
!endif
!ifndef RELEASE_VERSION
!error "RELEASE_VERSION is required"
!endif
Name "小狼毫 Background Editor ${RELEASE_VERSION}"
OutFile "${OUTPUT_EXE}"
RequestExecutionLevel user
SetCompressor lzma
SetDatablockOptimize on
ShowInstDetails show
!define MUI_ICON "..\resource\weasel.ico"
!insertmacro MUI_PAGE_INSTFILES
!define MUI_FINISHPAGE_TITLE "安裝完成"
!define MUI_FINISHPAGE_TEXT "從開始功能表開啟 Weasel Background Editor → 外觀設定。$\r$\n$\r$\n請重新開啟正在使用輸入法的應用程式，讓新版元件生效。"
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_LANGUAGE "TradChinese"
VIProductVersion "0.1.0.0"
VIAddVersionKey "ProductName" "Weasel Background Editor"
VIAddVersionKey "FileDescription" "Weasel Background Editor Setup"
VIAddVersionKey "FileVersion" "${RELEASE_VERSION}"
VIAddVersionKey "LegalCopyright" "GPL-3.0; Rime / Weasel contributors"
Var RunMode

Function .onInit
  StrCpy $RunMode "Install"
  ${GetParameters} $0
  ClearErrors
  ${GetOptions} $0 "/VERIFYONLY" $1
  ${IfNot} ${Errors}
    StrCpy $RunMode "Validate"
    SetSilent silent
  ${EndIf}
  ${IfNot} ${AtLeastWin10}
    MessageBox MB_ICONSTOP "需要 Windows 10 / 11 x64。"
    SetErrorLevel 1
    Quit
  ${EndIf}
  ${IfNot} ${IsNativeAMD64}
    MessageBox MB_ICONSTOP "本安裝包適用於 Intel / AMD 64 位元 Windows，尚不支援 ARM64 或 32 位元系統。"
    SetErrorLevel 1
    Quit
  ${EndIf}
FunctionEnd

Section
  InitPluginsDir
  SetOutPath "$PLUGINSDIR\package"
  File /r /x redist "${PACKAGE_DIR}\*"
  SetOutPath "$PLUGINSDIR\package\redist"
  SetCompress off
  File "${PACKAGE_DIR}\redist\*.exe"
  SetCompress auto
  DetailPrint "正在驗證檔案並安裝；過程中需要一次管理員確認。"
  nsExec::ExecToStack '"$WINDIR\Sysnative\WindowsPowerShell\v1.0\powershell.exe" -NoProfile -ExecutionPolicy RemoteSigned -File "$PLUGINSDIR\package\install.ps1" -Mode $RunMode'
  Pop $0
  Pop $1
  ${If} $RunMode == "Validate"
    FileOpen $2 "$TEMP\Weasel-BackgroundEditor-package-check.log" w
    FileWrite $2 "Exit: $0$\r$\n$1"
    FileClose $2
  ${EndIf}
  DetailPrint "$1"
  ${If} $0 != 0
    SetErrorLevel 1
    IfSilent +2
    MessageBox MB_ICONSTOP "安裝未完成。請先關閉外觀設定，再重新執行。$\r$\n詳細記錄：%LOCALAPPDATA%\WeaselBackgroundEditor\install.log$\r$\n$\r$\n$1"
    Abort
  ${EndIf}
  DetailPrint "完成。個人詞庫、圖片與配置均保留。"
SectionEnd
