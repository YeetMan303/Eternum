@echo off
cd /d "%~dp0"
call "C:\Program Files\Epic Games\UE_5.9\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun -project="%~dp0Eternum.uproject" -target=Eternum -platform=Win64 -clientconfig=Development -build -cook -map=/Engine/Maps/Entry -stage -pak -archive -archivedirectory="E:\Unreal Projects\Eternum\Releases" -noP4 -unattended -utf8output -UbtArgs="-NoUBA -MaxParallelActions=2"
exit /b %errorlevel%
