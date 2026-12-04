; OUI Paint's installer for Windows, which tools/build_setup.sh makes: for the person alone, with no administrator, in
; the folder Check for Updates replaces it in, with a place in the Start menu and a way out in Windows' list of apps.
; Silent with /S. The settings and plugins beside the program stay when it is uninstalled.
Unicode true
!include MUI2.nsh
!include LogicLib.nsh

!define NAME "OUI Paint"
!define UNINSTALL "Software\Microsoft\Windows\CurrentVersion\Uninstall\OUI Paint"

Name "${NAME}"
OutFile "${OUTPUT}"
RequestExecutionLevel user
InstallDir "$LOCALAPPDATA\Programs\oui_paint"
SetCompressor /SOLID lzma
BrandingText " "

!define MUI_ICON "${SOURCE}/icons/app/oui_paint.ico"
!define MUI_UNICON "${SOURCE}/icons/app/oui_paint.ico"
!define MUI_FINISHPAGE_RUN "$INSTDIR\oui_paint.exe"
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"
!insertmacro MUI_LANGUAGE "Spanish"

LangString IN_USE ${LANG_ENGLISH} "${NAME} is open. Close it and try again."
LangString IN_USE ${LANG_SPANISH} "${NAME} está abierto. Ciérralo y vuelve a intentarlo."
LangString DESKTOP ${LANG_ENGLISH} "Desktop shortcut"
LangString DESKTOP ${LANG_SPANISH} "Acceso directo en el escritorio"

Section "${NAME}"
    SectionIn RO
    SetOutPath "$INSTDIR"
    ; One that is running can be renamed, and takes the old one away the next time it starts.
    Delete "$INSTDIR\oui_paint.exe.old"
    ${If} ${FileExists} "$INSTDIR\oui_paint.exe"
        Rename "$INSTDIR\oui_paint.exe" "$INSTDIR\oui_paint.exe.old"
        Delete "$INSTDIR\oui_paint.exe.old"
    ${EndIf}
    File "${PROGRAMS}/oui_paint.exe"
    File "${SOURCE}/LICENSE"
    File "${PROGRAMS}/THIRD_PARTY_NOTICES.txt"
    WriteUninstaller "$INSTDIR\uninstall.exe"
    CreateShortcut "$SMPROGRAMS\OUI Paint.lnk" "$INSTDIR\oui_paint.exe"
    ; No version: Check for Updates brings newer ones without this installer.
    WriteRegStr HKCU "${UNINSTALL}" "DisplayName" "${NAME}"
    WriteRegStr HKCU "${UNINSTALL}" "DisplayIcon" "$INSTDIR\oui_paint.exe"
    WriteRegStr HKCU "${UNINSTALL}" "Publisher" "iganinja"
    WriteRegStr HKCU "${UNINSTALL}" "URLInfoAbout" "https://github.com/iganinja/oui_paint"
    WriteRegStr HKCU "${UNINSTALL}" "InstallLocation" "$INSTDIR"
    WriteRegStr HKCU "${UNINSTALL}" "UninstallString" '"$INSTDIR\uninstall.exe"'
    WriteRegStr HKCU "${UNINSTALL}" "QuietUninstallString" '"$INSTDIR\uninstall.exe" /S'
    WriteRegDWORD HKCU "${UNINSTALL}" "NoModify" 1
    WriteRegDWORD HKCU "${UNINSTALL}" "NoRepair" 1
SectionEnd

Section /o "$(DESKTOP)"
    CreateShortcut "$DESKTOP\OUI Paint.lnk" "$INSTDIR\oui_paint.exe"
SectionEnd

Section "Uninstall"
    ${Do}
        ClearErrors
        Delete "$INSTDIR\oui_paint.exe"
        ${IfNot} ${Errors}
            ${Break}
        ${EndIf}
        MessageBox MB_RETRYCANCEL|MB_ICONEXCLAMATION "$(IN_USE)" /SD IDCANCEL IDRETRY +2
        Abort
    ${Loop}
    Delete "$INSTDIR\oui_paint.exe.old"
    Delete "$INSTDIR\LICENSE"
    Delete "$INSTDIR\THIRD_PARTY_NOTICES.txt"
    Delete "$INSTDIR\uninstall.exe"
    Delete "$SMPROGRAMS\OUI Paint.lnk"
    Delete "$DESKTOP\OUI Paint.lnk"
    ; Only when nothing of the person's is left in it.
    RMDir "$INSTDIR"
    DeleteRegKey HKCU "${UNINSTALL}"
SectionEnd
