@echo off
cd /d "%~dp0"
if exist "%~dp0Releases\Windows\Eternum.exe" (
 start "" "%~dp0Releases\Windows\Eternum.exe" %* -windowed -ResX=1440 -ResY=810 -nosplash
 exit /b
)
set "UE=C:\Program Files\Epic Games\UE_5.9\Engine"
if not exist "Binaries\Win64\UnrealEditor-Eternum.dll" (
 call "%UE%\Build\BatchFiles\Build.bat" EternumEditor Win64 Development "-Project=%~dp0Eternum.uproject" -WaitMutex -MaxParallelActions=2 -NoUBA
 if errorlevel 1 (pause & exit /b 1)
)
start "" "%UE%\Binaries\Win64\UnrealEditor.exe" "%~dp0Eternum.uproject" %* -game -windowed -ResX=1440 -ResY=810 -nosplash -NoLiveCoding
