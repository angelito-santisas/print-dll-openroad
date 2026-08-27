@echo off
setlocal

where msbuild.exe >nul 2>nul
if errorlevel 1 (
  echo ERROR: Run this file from an x64 Native Tools Command Prompt for Visual Studio 2022.
  exit /b 1
)

msbuild print64.vcxproj /m /p:Configuration=Release /p:Platform=x64
if errorlevel 1 exit /b 1

echo.
echo Built: bin\x64\print64.dll
echo.
dumpbin /headers bin\x64\print64.dll | findstr /i "machine x64"
dumpbin /exports bin\x64\print64.dll

endlocal

