@echo off
setlocal
set "SCJ6_ROOT=%~dp0."
set "SCJ6_IME=%~dp0out\ime"
set "SCJ6_RELEASE=%SCJ6_IME%\release"
if not defined WIX_BIN set "WIX_BIN=%~dp0out\wix314"
if not exist "%WIX_BIN%\candle.exe" (
    echo Set WIX_BIN to the WiX Toolset 3.14.1 binaries directory.
    exit /b 2
)
if not exist "%WIX_BIN%\light.exe" exit /b 2
if not exist "%SCJ6_IME%\x64\scj6.dll" exit /b 2
if not exist "%SCJ6_IME%\x86\scj6.dll" exit /b 2
if not exist "%SCJ6_RELEASE%" mkdir "%SCJ6_RELEASE%"
if not exist "%SCJ6_RELEASE%" exit /b 1

"%WIX_BIN%\candle.exe" -nologo -arch x64 "-dSourceRoot=%SCJ6_ROOT%" "-dImeOutput=%SCJ6_IME%" -out "%SCJ6_RELEASE%\scj6.wixobj" "%~dp0scj6.wxs"
if errorlevel 1 exit /b 1
"%WIX_BIN%\light.exe" -nologo -wx -ext "%WIX_BIN%\WixUIExtension.dll" -cultures:zh-hk -loc "%~dp0scj6-zh-hk.wxl" -out "%SCJ6_RELEASE%\SCJ6-1.3.1-x64.msi" "%SCJ6_RELEASE%\scj6.wixobj"
exit /b %errorlevel%
