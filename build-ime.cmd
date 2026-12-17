@echo off
setlocal
if /i "%~1"=="x64" goto arch_ok
if /i "%~1"=="x86" goto arch_ok
echo Usage: build-ime.cmd x64 or x86
exit /b 2

:arch_ok
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" exit /b 3
for /f "usebackq delims=" %%I in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "SCJ6_VS=%%I"
if not defined SCJ6_VS exit /b 3
call "%SCJ6_VS%\VC\Auxiliary\Build\vcvarsall.bat" %~1
if errorlevel 1 exit /b 1

set "SCJ6_OUT=%~dp0out\ime\%~1"
if not exist "%SCJ6_OUT%" mkdir "%SCJ6_OUT%"
if not exist "%SCJ6_OUT%" exit /b 1
python "%~dp0compile-map.py" "%~dp0scj6.cin" "%SCJ6_OUT%\scj6-index.inc"
if errorlevel 1 exit /b 1
python "%~dp0make-icon.py" "%SCJ6_OUT%\scj6.ico"
if errorlevel 1 exit /b 1
rc /nologo /i "%SCJ6_OUT%" /fo "%SCJ6_OUT%\scj6.res" "%~dp0scj6.rc"
if errorlevel 1 exit /b 1
cl /nologo /std:c++20 /W4 /WX /EHsc /MT /LD /DUNICODE /D_UNICODE /DNOMINMAX /I"%SCJ6_OUT%" /Fo"%SCJ6_OUT%\\" "%~dp0scj6-tsf.cpp" "%~dp0candidate-window.cpp" "%~dp0typing-engine.cpp" "%SCJ6_OUT%\scj6.res" /link /DEF:"%~dp0scj6.def" /OUT:"%SCJ6_OUT%\scj6.dll" /IMPLIB:"%SCJ6_OUT%\scj6.lib" uuid.lib user32.lib oleaut32.lib ole32.lib gdi32.lib comctl32.lib advapi32.lib uiautomationcore.lib
if errorlevel 1 exit /b 1
if /i not "%~1"=="x64" exit /b 0
rc /nologo /i "%SCJ6_OUT%" /fo "%SCJ6_OUT%\brand.res" "%~dp0brand.rc"
if errorlevel 1 exit /b 1
link /nologo /dll /noentry /machine:x64 /out:"%SCJ6_OUT%\SCJ6-Tray.dll" "%SCJ6_OUT%\brand.res"
if errorlevel 1 exit /b 1

rc /nologo /fo "%SCJ6_OUT%\settings.res" "%~dp0settings.rc"
if errorlevel 1 exit /b 1
cl /nologo /std:c++20 /W4 /WX /EHsc /MT /DUNICODE /D_UNICODE /DNOMINMAX /Fo"%SCJ6_OUT%\settings.obj" /Fe"%SCJ6_OUT%\SCJ6Settings.exe" "%~dp0settings.cpp" "%SCJ6_OUT%\settings.res" /link /SUBSYSTEM:WINDOWS user32.lib advapi32.lib shell32.lib
if errorlevel 1 exit /b 1
cl /nologo /std:c++20 /W4 /WX /EHsc /MT /LD /DUNICODE /D_UNICODE /DNOMINMAX /Fo"%SCJ6_OUT%\profile-actions.obj" "%~dp0profile-actions.cpp" /link /DEF:"%~dp0profile-actions.def" /OUT:"%SCJ6_OUT%\SCJ6ProfileActions.dll" /IMPLIB:"%SCJ6_OUT%\SCJ6ProfileActions.lib" uuid.lib ole32.lib msi.lib
exit /b %errorlevel%
