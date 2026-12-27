Unicode true
!include MUI2.nsh
!include WinVer.nsh
!include x64.nsh
!include FileFunc.nsh
!include LogicLib.nsh
!define N "Pantallazos"
!searchparse /file version.h '#define VER_STR "' V '"'
!define UK "Software\Microsoft\Windows\CurrentVersion\Uninstall\${N}"
Name "${N}"
OutFile "Instalar-Pantallazos.exe"
InstallDir "$LOCALAPPDATA\Programs\${N}"
InstallDirRegKey HKCU "${UK}" "InstallLocation"
RequestExecutionLevel user
SetCompressor /SOLID lzma
ManifestDPIAware true
BrandingText "${N} ${V}"
VIProductVersion "${V}.0"
VIAddVersionKey /LANG=3082 "ProductName" "${N}"
VIAddVersionKey /LANG=3082 "FileDescription" "Instalador de ${N}"
VIAddVersionKey /LANG=3082 "FileVersion" "${V}"
VIAddVersionKey /LANG=3082 "LegalCopyright" ""
!define MUI_ICON "app.ico"
!define MUI_UNICON "app.ico"
!define MUI_COMPONENTSPAGE_NODESC
!define MUI_BGCOLOR "0C0B0A"
!define MUI_TEXTCOLOR "FAFAF9"
!define MUI_WELCOMEFINISHPAGE_BITMAP "lateral.bmp"
!define MUI_FINISHPAGE_RUN
!define MUI_FINISHPAGE_RUN_FUNCTION Abrir
!define MUI_FINISHPAGE_RUN_TEXT "Abrir Pantallazos ahora"
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "Spanish"
Var Actualiza
Var Mostrar
Function Abrir
  Exec '"$INSTDIR\Pantallazos.exe"'
FunctionEnd
Function .onInit
  ${GetParameters} $0
  ClearErrors
  ${GetOptions} $0 "/UPDATE" $1
  ${IfNot} ${Errors}
    StrCpy $Actualiza 1
  ${EndIf}
  ClearErrors
  ${GetOptions} $0 "/ABRIR" $1
  ${IfNot} ${Errors}
    StrCpy $Mostrar 1
  ${EndIf}
  ${IfNot} ${RunningX64}
  ${OrIfNot} ${AtLeastWin10}
    MessageBox MB_ICONSTOP "Pantallazos necesita Windows 10 u 11 de 64 bits." /SD IDOK
    Abort
  ${EndIf}
FunctionEnd
Section "Pantallazos (necesario)"
  SectionIn RO
  SetOutPath "$INSTDIR"
  ${If} ${FileExists} "$INSTDIR\Pantallazos.exe"
    ExecWait '"$INSTDIR\Pantallazos.exe" --salir'
  ${EndIf}
  ; espera a que Windows suelte el archivo antes de reemplazarlo
  StrCpy $0 0
  ${DoWhile} ${FileExists} "$INSTDIR\Pantallazos.exe"
    ClearErrors
    Delete "$INSTDIR\Pantallazos.exe"
    ${If} ${Errors}
      IntOp $0 $0 + 1
      ${If} $0 > 40
        ${ExitDo}
      ${EndIf}
      Sleep 250
    ${EndIf}
  ${Loop}
  File "Pantallazos.exe"
  File "Licencias.txt"
  WriteUninstaller "$INSTDIR\Desinstalar.exe"
  CreateShortcut "$SMPROGRAMS\${N}.lnk" "$INSTDIR\Pantallazos.exe"
  WriteRegStr HKCU "${UK}" "DisplayName" "${N}"
  WriteRegStr HKCU "${UK}" "DisplayVersion" "${V}"
  WriteRegStr HKCU "${UK}" "DisplayIcon" "$INSTDIR\Pantallazos.exe"
  WriteRegStr HKCU "${UK}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKCU "${UK}" "UninstallString" '"$INSTDIR\Desinstalar.exe"'
  WriteRegStr HKCU "${UK}" "QuietUninstallString" '"$INSTDIR\Desinstalar.exe" /S'
  WriteRegDWORD HKCU "${UK}" "EstimatedSize" 1800
  WriteRegDWORD HKCU "${UK}" "NoModify" 1
  WriteRegDWORD HKCU "${UK}" "NoRepair" 1
SectionEnd
Section "Acceso directo en el escritorio"
  ${If} $Actualiza != 1
    CreateShortcut "$DESKTOP\${N}.lnk" "$INSTDIR\Pantallazos.exe"
  ${EndIf}
SectionEnd
Section "-reabrir"
  ${If} $Actualiza == 1
    ${If} $Mostrar == 1
      Exec '"$INSTDIR\Pantallazos.exe" --actualizado'
    ${Else}
      Exec '"$INSTDIR\Pantallazos.exe" --actualizado --bandeja'
    ${EndIf}
  ${EndIf}
SectionEnd
Section "Uninstall"
  ExecWait '"$INSTDIR\Pantallazos.exe" --salir'
  Delete "$INSTDIR\Pantallazos.exe"
  Delete "$INSTDIR\Desinstalar.exe"
  Delete "$INSTDIR\Licencias.txt"
  Delete "$LOCALAPPDATA\Pantallazos\actualizacion\Instalar-Pantallazos-*"
  RMDir "$LOCALAPPDATA\Pantallazos\actualizacion"
  RMDir "$LOCALAPPDATA\Pantallazos"
  RMDir "$INSTDIR"
  Delete "$SMPROGRAMS\${N}.lnk"
  Delete "$DESKTOP\${N}.lnk"
  Delete "$APPDATA\Pantallazos\config.ini"
  RMDir "$APPDATA\Pantallazos"
  DeleteRegValue HKCU "Software\Microsoft\Windows\CurrentVersion\Run" "${N}"
  DeleteRegKey HKCU "${UK}"
SectionEnd
