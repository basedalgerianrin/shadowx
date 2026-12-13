@echo off
reg delete "HKCU\Software\Microsoft\Windows\CurrentVersion\Run" /v ShadowX /f
"%LOCALAPPDATA%\ShadowX\shadowx.exe" stop
