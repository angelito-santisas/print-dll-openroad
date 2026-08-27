@echo off
setlocal

where msbuild.exe >nul 2>nul
if errorlevel 1 (
  echo ERROR: Initialize the Visual Studio Build Tools environment first.
  echo PowerShell command:
  echo   ^& Launch-VsDevShell.ps1 -Arch amd64 -HostArch amd64
  exit /b 1
)

msbuild print64.vcxproj /m /p:Configuration=Release /p:Platform=Win32
if errorlevel 1 exit /b 1

msbuild print64.vcxproj /m /p:Configuration=Release /p:Platform=x64
if errorlevel 1 exit /b 1

echo.
echo Built: bin\x86\print32.dll
echo Built: bin\x64\print64.dll
echo.
echo 32-bit verification:
dumpbin /headers bin\x86\print32.dll | findstr /i "machine x86"
dumpbin /exports bin\x86\print32.dll
echo.
echo 64-bit verification:
dumpbin /headers bin\x64\print64.dll | findstr /i "machine x64"
dumpbin /exports bin\x64\print64.dll

endlocal
