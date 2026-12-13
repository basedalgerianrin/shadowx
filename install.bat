@echo off
if not exist "%LOCALAPPDATA%\ShadowX\shadowxw.exe" (echo Run build.bat first. & exit /b 1)
reg add "HKCU\Software\Microsoft\Windows\CurrentVersion\Run" /v ShadowX /t REG_SZ /d "\"%LOCALAPPDATA%\ShadowX\shadowxw.exe\" run" /f || exit /b 1
start "" "%LOCALAPPDATA%\ShadowX\shadowxw.exe" run
echo Installed. ShadowX starts when you log in.
