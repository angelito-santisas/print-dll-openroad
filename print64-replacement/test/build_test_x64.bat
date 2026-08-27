@echo off
setlocal

where cl.exe >nul 2>nul
if errorlevel 1 (
  echo ERROR: Run this file from an x64 Native Tools Command Prompt for Visual Studio 2022.
  exit /b 1
)

if not exist ..\bin\x64\print64.dll (
  echo ERROR: Build print64.dll first with ..\build_x64.bat.
  exit /b 1
)

cl.exe /nologo /W4 /O2 /MT test_print64.c /link /out:test_print64.exe
if errorlevel 1 exit /b 1

copy /y ..\bin\x64\print64.dll . >nul
echo Built: test_print64.exe

endlocal

