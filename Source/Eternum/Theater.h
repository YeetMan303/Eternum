#pragma once
class AFoundry;
class APlayerController;
class AVisor;
class UCanvas;
bool TheaterTick(AFoundry* Editor,APlayerController* PC,float Delta);
bool DrawTheater(AFoundry* Editor,AVisor* HUD,UCanvas* Surface);
void TheaterFlush(AFoundry* Editor);

bool InTheater();
