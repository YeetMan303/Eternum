#pragma once
class AFoundry;
class APlayerController;
class AVanguard;
class AVisor;
class UCanvas;
bool PreferencesTick(AFoundry* Editor,APlayerController* PC,float Delta,bool Open);
bool DrawPreferences(AFoundry* Editor,AVisor* H,UCanvas* Surface);
void ApplyPreferences(AVanguard* Unit);
