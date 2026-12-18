#pragma once
class AActor;
namespace SignalAudio {
 enum ECue { Pulse, Impact, Fracture, Recharge, Blast, Reload, Switch, Melee, Throw, Boost, Land };
 void Play(AActor* Source,ECue Cue,int Style=0);
}
