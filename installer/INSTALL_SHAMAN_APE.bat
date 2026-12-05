@echo off
title SHAMAN APE - install plug-ins
net session >nul 2>&1
if %errorlevel% neq 0 (
  echo.
  echo  Please close this window, then RIGHT-CLICK this file and choose "Run as administrator".
  echo.
  pause
  exit /b 1
)
set "DEST=%CommonProgramFiles%\VST3"
set COUNT=0
echo.
echo  Installing SHAMAN APE plug-ins into: %DEST%
echo.
for /d %%D in ("%~dp0*.vst3") do (
  echo  - %%~nxD
  xcopy "%%D" "%DEST%\%%~nxD\" /E /I /Y /Q >nul
  set /a COUNT+=1 >nul
)
echo.
if %COUNT%==0 (
  echo  NOTHING WAS INSTALLED: no .vst3 folders were found next to this file.
  echo  You must run this file from the build download "SHAMAN-APE-Suite-Windows-VST3"
  echo  ^(the zip from GitHub - Actions - Artifacts^), not from the source code.
) else (
  echo  Done. Open Ableton Live, go to Preferences - Plug-ins and press "Rescan".
)
echo.
pause
