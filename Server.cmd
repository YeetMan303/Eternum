@echo off
"C:\Program Files\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0Eternum.uproject" /Engine/Maps/Entry -server -log -NoSound -NullRHI -NoLiveCoding %*
