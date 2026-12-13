@echo off
setlocal
pushd "%~dp0" || exit /b 1
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul || goto :fail
set OUT=%LOCALAPPDATA%\ShadowX
if not exist "%OUT%\obj\test" mkdir "%OUT%\obj\test"
if not exist "%OUT%\obj\app" mkdir "%OUT%\obj\app"
set FLAGS=/nologo /std:c++17 /EHsc /W4 /O2 /utf-8 /DUNICODE /D_UNICODE /DNOMINMAX

cl %FLAGS% /Fo"%OUT%\obj\test\\" /Fe"%OUT%\tests.exe" tests\*.cpp src\core\*.cpp || goto :fail
"%OUT%\tests.exe" || goto :fail

if not exist src\main.cpp goto :done
cl %FLAGS% /Fo"%OUT%\obj\app\\" /Fe"%OUT%\shadowx.exe" src\main.cpp src\core\*.cpp src\win\*.cpp || goto :fail
link /nologo /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup /OUT:"%OUT%\shadowxw.exe" "%OUT%\obj\app\*.obj" || goto :fail
if exist games.txt copy /y games.txt "%OUT%\games.txt" >nul

:done
popd
echo BUILD OK
exit /b 0
:fail
popd
echo BUILD FAILED
exit /b 1
