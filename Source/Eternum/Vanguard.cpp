#include "Slayer.h"
#include "SignalAudio.h"
#include "FluxMovement.h"
#include "FluxCombat.h"
#include "FluxRules.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/DamageEvents.h"
#include "Net/UnrealNetwork.h"
#include "Engine/World.h"
#include "UnrealClient.h"
#include "Components/SkeletalMeshComponent.h"
extern void RunTrial(AVanguard* Unit,float Delta);
extern void RunRange(AVanguard* Unit,float Delta);

void AVanguard::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const {
 Super::GetLifetimeReplicatedProps(OutLifetimeProps);
 DOREPLIFETIME(AVanguard,HP); DOREPLIFETIME(AVanguard,SuitCode); DOREPLIFETIME(AVanguard,Brand);
 DOREPLIFETIME(AVanguard,Shield);
 DOREPLIFETIME(AVanguard,HurtAt);
 DOREPLIFETIME(AVanguard,OriginHit);
}

void AVanguard::PostInitializeComponents(){
 Super::PostInitializeComponents();
 if(!HasAuthority())return;
 const ASlayerMode* Tuning=GetDefault<ASlayerMode>();
 HP=Tuning->MaxHealth; Shield=LastShield=Tuning->MaxShield;
}

void AVanguard::OnRep_Shield(float Old){
 if(Old>0&&Shield<=0&&Combat)Combat->OnShieldBroken.Broadcast();
}

void AVanguard::Tick(float D){
 Super::Tick(D);
 auto* S=GetWorld()->GetGameState<ARoundState>();
 auto* P=GetPlayerState<ARoster>();
 if(!P||!S)return;
 auto* Move=CastChecked<UFluxMovement>(GetCharacterMovement());
 if(HasAuthority()&&S->Live()){
  auto* G=GetWorld()->GetAuthGameMode<ASlayerMode>();
  if(G){
   const float Since=S->GetServerWorldTimeSeconds()-HurtAt;
   const bool Blocked=G->BlockSprintRecharge&&Move->IsSprinting();
   Shield=FluxRules::Regen(Shield,G->MaxShield,G->ShieldRate,D,Since,G->ShieldDelay,Blocked);
   HP=FluxRules::Regen(HP,G->MaxHealth,G->HealthRate,D,Since,G->ShieldDelay,Blocked);
  }
  if(GetActorLocation().Z < -900){TakeDamage(9999,FDamageEvent(),nullptr,nullptr);return;}
 }
 LoadSuit(); if(GetNetMode()==NM_DedicatedServer)return;
 auto* PC=Cast<APlayerController>(GetController());
 if(PC&&IsLocallyControlled()&&S->Live()){Controls(D,PC);RunTrial(this,D);RunRange(this,D);}
 if(Painted!=P->Team*16+Combat->WeaponId)Paint(P->Team);
 Animate(D);
 // Analytic critically damped impulse. Each round adds velocity without a frame-rate dependency.
 const float Decay=FMath::Exp(-28.f*D),B=KickV+28*Kick;
 Kick=(Kick+B*D)*Decay; KickV=(KickV-28*B*D)*Decay;
 Inspect=FMath::Max(0.f,Inspect-D*.8f);
 if(!IsLocallyControlled()||!IsPlayerControlled())return;
 if(LastShield>0&&Shield<=0)SignalAudio::Play(this,SignalAudio::Fracture);
 if(LastShield<GetDefault<ASlayerMode>()->MaxShield&&Shield>=GetDefault<ASlayerMode>()->MaxShield)SignalAudio::Play(this,SignalAudio::Recharge);
 LastShield=Shield;
 if(!PC)return;
 float T=GetWorld()->GetTimeSeconds();
 const bool Air=Move->IsFalling();
 if(WasAir&&!Air){Touch=1;SignalAudio::Play(this,SignalAudio::Land);}
 WasAir=Air; Touch*=FMath::Exp(-10*D);
 const FVector V=GetActorTransform().InverseTransformVectorNoScale(GetVelocity());
 float Speed=FMath::Min(1.f,(float)V.Size2D()/720);
 float Link=Zoom&&!Combat->bReloading&&!Move->IsAimingPound()?1:0;
 Lean=FMath::Lerp(Lean,Link,1-FMath::Exp(-18*D));
 const float Fov=FMath::Lerp(FieldOfView+(Move->IsSprinting()?4:0)+(Move->IsDiving()?9:0),Combat->WeaponId==3?28.f:66.f,Lean);
 Cam->SetFieldOfView(FMath::FInterpTo(Cam->FieldOfView,Fov,D,21));
 Cam->SetRelativeLocation(FVector(0,0,FMath::FInterpTo((float)Cam->GetRelativeLocation().Z,BaseEyeHeight,D,19)-Touch*.7));
 const FRotator Look=PC->GetControlRotation(),Diff=(Look-LastLook).GetNormalized();
 LastLook=Look;
 LagX=FMath::Clamp(LagX*(1-FMath::Min(1.f,13*D))-(float)Diff.Yaw*.13f,-2.f,2.f);
 LagY=FMath::Clamp(LagY*(1-FMath::Min(1.f,15*D))-(float)Diff.Pitch*.12f,-1.5f,1.5f);
 Gait+=D*Speed*12;
 WalkWeight=FMath::Lerp(WalkWeight,Air?0.f:Speed,1-FMath::Exp(-12*D)); float Bob=WalkWeight*(1-.8f*Lean);
 float Sway=FMath::Sin(Gait)*Bob;
 float Draw=FMath::Clamp(1-(T-SwitchTime)*4,0.f,1.f);
 float Lower=Move->IsSprinting()&&!Zoom&&Kick<.1f?1:0;
 if(Move->IsAimingPound()||Move->IsDiving())Lower=1.6f;
 LowerWeight=FMath::Lerp(LowerWeight,Lower,1-FMath::Exp(-16*D)); Lower=LowerWeight;
 IdlePhase=FMath::Fmod(IdlePhase+D*2.55f,2.f*PI);
 const float Breath=(1-WalkWeight)*(1-.85f*Lean)*(1-Draw);
 const bool Burst=Combat->WeaponId==0;
 RollKick*=FMath::Exp(-16.f*D);
 float Wave=FMath::Sin(PI*Inspect);
 float Punch=Kick*(1-.42f*Lean);
 FVector Offset(-2.8*Punch-4*Draw,Sway*.58+LagX*.4,.12*FMath::Sin(T*2)+.55*Bob*FMath::Cos(Gait*2)-4*Draw-3*Lower-1.5*Touch-FMath::Clamp(V.Z/430.,-1.5,1.5));
 Offset+=FVector(-.7*Punch,.21*FMath::Sin(IdlePhase*.5f)*Breath,.17*FMath::Cos(IdlePhase)*Breath);
 const bool Sidearm=Combat->WeaponId==1 || Combat->WeaponId==9;
 // Move both hands and the sidearm as one rigid grip. Rotate about the wrist
 // so the trigger finger stays registered as the muzzle lifts.
 if(Sidearm){
  const float Hip=1-Lean;
  Offset+=FVector(-9+3*Lean,14*Hip-5*Lean,-7+4.3*Lean-3.1*Punch);
 }else Offset+=FVector(4,-5,-1.5)*Lean;
 Rig->SetRelativeLocation(FMath::Lerp(Rig->GetRelativeLocation(),Offset,1-FMath::Exp(-47*D)));
 FRotator Pose(2.8*Punch-10*Draw-7*Lower+LagY,-12*Lower-10*Wave+LagX, -24*Wave-12*Draw+5*Lower+Sway-V.Y*.004);
 if(Sidearm){
  Pose.Yaw-=9*(1-Lean);
  Pose.Pitch+=5.5f*Punch;
  Pose.Roll+=4*(1-Lean)+1.4f*Punch;
 }
 if(Burst){
  Pose.Pitch+=.83*Punch+.12*FMath::Cos(IdlePhase)*Breath;
  Pose.Yaw+=RollKick*.35+.11*FMath::Sin(IdlePhase*.5f)*Breath;
  Pose.Roll+=RollKick+Sway*.28;
 }
 Rig->SetRelativeRotation(FMath::Lerp(Rig->GetRelativeRotation(),Pose,1-FMath::Exp(-39*D)));
#if !UE_BUILD_SHIPPING
 if(FParse::Param(FCommandLine::Get(),TEXT("ViewTrial"))&&GetNetMode()==NM_Standalone){
  static int Stage=0;
  if(Stage==0&&T>2.2){
   for(FName Socket:{FName("weapon_r"),FName("hand_r"),FName("hand_l"),FName("head")}){
    FTransform F=Arms->GetSocketTransform(Socket).GetRelativeTransform(Cam->GetComponentTransform());
    UE_LOG(LogTemp,Display,TEXT("Sight %s %s"),*Socket.ToString(),*F.ToString());
   }
   UE_LOG(LogTemp,Display,TEXT("Sight muzzle %s"),*Gun->GetSocketTransform(TEXT("Muzzle")).GetRelativeTransform(Cam->GetComponentTransform()).ToString());
   FScreenshotRequest::RequestScreenshot(false);Stage++;
  }
  if(Stage==1&&S->Live()){Combat->StartFire();Combat->StopFire();Stage++;}
  if(Stage==2&&T>4.65f){FScreenshotRequest::RequestScreenshot(false);Stage++;}
  if(Stage==3&&T>5.f){Combat->Reload();Stage++;}
  if(Stage==4&&T>5.65f){FScreenshotRequest::RequestScreenshot(false);Stage++;}
  if(Stage==5&&T>7.2f){Combat->Swap();Stage++;}
  if(Stage==6&&T>8.f){FScreenshotRequest::RequestScreenshot(false);Stage++;}
  if(Stage==7&&T>8.45f){Combat->StartFire();Combat->StopFire();Stage++;}
  if(Stage==8&&T>8.52f){FScreenshotRequest::RequestScreenshot(false);Stage++;}
  if(Stage==9&&T>8.9f){Combat->StartFire();Combat->StopFire();Stage++;}
  if(Stage==10&&T>9.35f){
   UE_LOG(LogTemp,Display,TEXT("Pistol trial id=%d rounds remaining=%d"),Combat->WeaponId,Combat->Ammo);
   FScreenshotRequest::RequestScreenshot(false);Stage++;
  }
  if(T>10.f)FPlatformMisc::RequestExit(false);
 }
#endif
}
float AVanguard::TakeDamage(float D,const FDamageEvent& E,AController* By,AActor* Cause){
 auto* S=GetWorld()->GetGameState<ARoundState>();
 auto* G=GetWorld()->GetAuthGameMode<ASlayerMode>();
 auto* Victim=GetPlayerState<ARoster>();
 auto* Killer=By?By->GetPlayerState<ARoster>():nullptr;
 if(!G||!Victim||!S||!S->Live()||HP<=0||D<=0)return 0;
 if(Killer&&Killer!=Victim&&Killer->Team==Victim->Team&&!G->FriendlyFire)return 0;
 HurtAt=S->GetServerWorldTimeSeconds();
 OriginHit=Cause?Cause->GetActorLocation():GetActorLocation();
 const FluxRules::FDamageResult Result=FluxRules::ResolveDamage(Shield,HP,D,
  E.DamageTypeClass==UFluxHeadDamage::StaticClass(),G->MaxHealth);
 D=Result.Dealt; Shield=Result.Shield; HP=Result.Health;
 if(Result.bShieldBroke&&Combat)Combat->OnShieldBroken.Broadcast();
 if(Result.bKilled){
  if(Combat){Combat->DropCarried();Combat->Eliminated();}
  Victim->Deaths++;
  Victim->ReturnAt=HurtAt+G->RespawnDelay;
  G->Danger.Add(GetActorLocation(),HurtAt);
  if(Killer&&Killer->Team!=Victim->Team){
   Killer->Kills++;
   (Killer->Team?S->Blue:S->Red)++;
  }
  S->FeedAt=HurtAt;
  S->Feed=(Killer?Killer->GetPlayerName():FString(TEXT("NEXUS")))+TEXT("   /   ")+Victim->GetPlayerName();
  UE_LOG(LogTemp,Display,TEXT("Eternum elimination %s score %d-%d"),*S->Feed,S->Red,S->Blue);
  if(Controller)Controller->UnPossess();
  // Destroying now could close the actor channel before clients get Eliminated().
  SetLifeSpan(1.f);
  ForceNetUpdate();
 }
 return D;
}



