#include "Slayer.h"
#include "Foundry.h"
#include "Nexus.h"
#include "FluxCombat.h"
#include "FluxMovement.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "Fonts/SlateFontInfo.h"
#include "CanvasItem.h"
#include "GlobalRenderResources.h"
#include "Engine/Engine.h"
#include "Engine/NetConnection.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"

void AVisor::DrawHUD()
{
    Super::DrawHUD();
    if (!PlayerOwner || !Canvas || DrawFoundry(this,Canvas)) return;
    ARoundState* Round=GetWorld()->GetGameState<ARoundState>();
    ARoster* Self=PlayerOwner->GetPlayerState<ARoster>();
    if (!Self || !Round) return;
    AVanguard* Pawn=Cast<AVanguard>(PlayerOwner->GetPawn());
    const float Now=Round->GetServerWorldTimeSeconds();
    const float S=FMath::Max(.01f,FMath::Min(Canvas->SizeX/1280.f,Canvas->SizeY/720.f));
    const float W=Canvas->SizeX/S, H=Canvas->SizeY/S, X=W/2, Y=H/2;
    const FLinearColor White(.96f,1,1), Frost(.14f,.91f,.94f), Faint(.53f,.71f,.82f), Gold(1,.59f,.14f);
    const FLinearColor Teams[]={FLinearColor(1,.12f,.095f),FLinearColor(.12f,.49f,1)};

    const FLinearColor Panel(.003f,.011f,.023f,.83f), Rail(.095f,.16f,.21f,.85f);
    const float LocalTime=GetWorld()->GetTimeSeconds();
    auto Box=[&](float U,float V,float Width,float Height,FLinearColor C)
    { DrawRect(C,U*S,V*S,Width*S,Height*S); };
    // Canvas line primitives ignore alpha. A reused strip keeps the glow, hairline
    // edges and fades translucent even at a fractional HUD scale.
    FCanvasTriangleItem Strip(FVector2D::ZeroVector,FVector2D::ZeroVector,FVector2D::ZeroVector,GWhiteTexture);
    Strip.BlendMode=SE_BLEND_Translucent;
    Strip.TriangleList.SetNum(6);
    auto Line=[&](float U,float V,float A,float B,FLinearColor C,float T=1.5f)
    {
        if(C.A<=0 || T<=0) return;
        const FVector2D P(U*S,V*S), Q(A*S,B*S);
        const FVector2D N=FVector2D(V-B,A-U).GetSafeNormal();
        const float R=FMath::Max(.06f,(T*S-.92f)*.5f);
        const float Off[]={-R-.92f,-R,R,R+.92f};
        const auto Transparent=C.CopyWithNewOpacity(0);
        C.A*=FMath::Min(T*S,1.f);
        for(int i=0;i<3;++i)
        {
            const FVector2D L=N*Off[i], M=N*Off[i+1];
            auto& F=Strip.TriangleList[i*2];
            auto& G=Strip.TriangleList[i*2+1];
            F.V0_Pos=G.V0_Pos=P+L; F.V1_Pos=Q+L;
            F.V2_Pos=G.V1_Pos=Q+M; G.V2_Pos=P+M;
            F.V0_Color=F.V1_Color=G.V0_Color=i==0?Transparent:C;
            F.V2_Color=G.V1_Color=G.V2_Color=i==2?Transparent:C;
        }
        Canvas->DrawItem(Strip);
    };
    struct FVisorText : FCanvasTextItem
    {
        using FCanvasTextItem::FCanvasTextItem;
        using FCanvasTextItem::GetTextSize;
    };
    auto Label=[&](const FString& Text,float U,float V,float Scale,FLinearColor C,float Align=.5f)
    {
        if(Text.IsEmpty() || C.A<=0) return;
        // Rasterize glyphs at display resolution instead of magnifying the default bitmap.
        const float Size=FMath::Max(6.f,FMath::RoundToFloat(10.3f*Scale*S));
        const FSlateFontInfo Font(GEngine->GetMediumFont(),Size,Scale>=1.1f?FName("Bold"):FName("Regular"));
        FVisorText Item(FVector2D::ZeroVector,FText::FromString(Text),Font,C);
        const FVector2D Extent=Item.GetTextSize(1.f);
        Item.Position=FVector2D(FMath::RoundToFloat(U*S-Align*Extent.X),FMath::RoundToFloat(V*S-Extent.Y*.5f));
        if(C.R+C.G+C.B>.1f)Item.EnableShadow(FLinearColor(0,0,0,.72f*C.A),FVector2D(0,1));
        Canvas->DrawItem(Item);
    };

    auto Arc=[&](float Radius,float StartDeg,float SpanDeg,FLinearColor C,float Thickness,int32 Segments)
    {
        FVector2D Last;
        for (int i=0;i<=Segments;++i)
        {
            const float A=FMath::DegreesToRadians(StartDeg+SpanDeg*i/Segments);
            const FVector2D Pt(X+Radius*FMath::Cos(A),Y+Radius*FMath::Sin(A));
            if (i) Line(Last.X,Last.Y,Pt.X,Pt.Y,C,Thickness);
            Last=Pt;
        }
    };
    auto Pulse=[&](float Stamp,float Duration)
    {
        return FMath::Clamp(1.f-(LocalTime-Stamp)/Duration,0.f,1.f);
    };
    using P2 = FVector2D;
    const FLinearColor Cyan(.21f,.79f,1), Ice(.52f,.93f,1), Hot(1,.255f,.105f);
    const FLinearColor Rim(.21f,.65f,.91f,.57f), Ink(.002f,.009f,.022f,.87f);
    // Draw in 1280 x 720 safe-area units. All panels are convex, with translucent edge falloff.
    auto Hull=[&](const TArray<P2>& Points,FLinearColor Fill,FLinearColor Edge,float Thickness=1.f)
    {
        P2 Center(0,0);
        for (P2 A:Points) Center+=A;
        Center/=Points.Num();
        TArray<FCanvasUVTri> Fan;
        if (Fill.A>0) Fan.Reserve(Points.Num());
        for (int32 I=0;I<Points.Num();++I)
        {
            P2 A=Points[I],B=Points[(I+1)%Points.Num()];
            if (Fill.A>0)
            {
                FCanvasUVTri& T=Fan.AddDefaulted_GetRef();
                T.V0_Pos=Center*S; T.V1_Pos=A*S; T.V2_Pos=B*S;
                T.V0_UV=T.V1_UV=T.V2_UV=P2::ZeroVector;
                T.V0_Color=Fill;
                T.V1_Color=T.V2_Color=Fill.CopyWithNewOpacity(Fill.A*.84f);
            }
        }
        if (Fan.Num()){
            FCanvasTriangleItem Patch(Fan,GWhiteTexture);
            Patch.BlendMode=SE_BLEND_Translucent;
            Canvas->DrawItem(Patch);
        }
        if (Edge.A>0) for (int32 I=0;I<Points.Num();++I)
        {
            P2 A=Points[I],B=Points[(I+1)%Points.Num()];
            Line(A.X,A.Y,B.X,B.Y,Edge,Thickness);
        }
    };
    const auto Clear=FLinearColor::Transparent;
    auto Hex=[&](float U,float V,float RX,float RY,float Cut,FLinearColor Fill,FLinearColor Edge,float T=1.f)
    {
        Hull({{U-RX,V},{U-RX+Cut,V-RY},{U+RX-Cut,V-RY},{U+RX,V},{U+RX-Cut,V+RY},{U-RX+Cut,V+RY}},Fill,Edge,T);
    };
    auto Glow=[&](float U,float V,float A,float B,FLinearColor Color,float T=1.f)
    {
        Line(U,V,A,B,Color.CopyWithNewOpacity(Color.A*.065f),T+7);
        Line(U,V,A,B,Color.CopyWithNewOpacity(Color.A*.145f),T+3);
        Line(U,V,A,B,Color,T);
    };
    auto Disc=[&](float U,float V,float R,FLinearColor Fill,FLinearColor Edge,int N=16)
    {
        TArray<P2> Ring; Ring.Reserve(N);
        for(int i=0;i<N;++i)
        {
            const float Angle=2.f*PI*i/N;
            Ring.Add(P2(U+R*FMath::Cos(Angle),V+R*FMath::Sin(Angle)));
        }
        Hull(Ring,Fill,Edge);
    };
    auto Pips=[&](float U,float V,float Width,float Height,float Ratio,int N,FLinearColor Color)
    {
        float Step=(Width-Height*.7f)/N;
        for(int i=0;i<N;++i)
        {
            float A=U+Step*i,B=A+Step-2,C=.7f*Height;
            float T=FMath::Clamp(Ratio*N-i,0.f,1.f);
            Hull({{A,V+Height},{A+C,V},{B+C,V},{B,V+Height}},Rail,Clear);
            if(T>0)
            {
                B=A+T*(Step-2);
                Hull({{A,V+Height},{A+C,V},{B+C,V},{B,V+Height}},Color,Clear);
                Line(A+C,V,B+C,V,White.CopyWithNewOpacity(.68f),1);
            }
        }
    };
    // Mirrored visor edges frame the world without obstructing the sight picture.
    for(int Sign:{-1,1})
    {
        auto Stroke=[&](float U,float V,float A,float B,FLinearColor Color,float T=1.f)
        {Line(X+U*Sign,V,X+A*Sign,B,Color,T);};
        Stroke(136,37,144,32,Ice,1.6f);
        Stroke(144,32,216,32,Cyan);
        Stroke(216,32,240,13,Ice);
        Stroke(240,13,352,13,Ice);
        Stroke(352,13,371,29,Cyan);
        Stroke(371,29,X,0,Rim);
        Stroke(0,H-21,52,H-21,Rim);
        Stroke(52,H-21,66,H-36,Rim);
        Stroke(66,H-36,83,H-36,Gold);
        Stroke(83,H-36,95,H-52,Gold);
        Stroke(95,H-52,122,H-52,Rim);
        Stroke(82,H-112,143,H-32,Ice,1.5f);
        Stroke(143,H-32,243,H-27,Ice,1.3f);
        Stroke(243,H-27,255,H-15,Cyan);
        Stroke(255,H-15,344,H-12,Rim);
        Stroke(344,H-12,367,H-30,Cyan);
        Stroke(367,H-30,X-144,H-20,Rim);
        Stroke(X-144,H-20,X-128,H-31,Cyan);
        Stroke(X-128,H-31,X,H-11,Rim);
    }
    Hull({{X-199,0},{X+199,0},{X+136,37},{X-136,37}},Ink,Clear);
    Glow(X-137,37,X+137,37,Ice,2);
    Label(TEXT("E  T  E  R  N  U  M"),X,17,1.39f,Ice);
    Label(TEXT("ARENA   /   NEXUS"),40,32,.94f,White,0);
    if (Pawn) Label(ANexus::LocationName(Pawn->GetActorLocation()).ToUpper(),40,48,.91f,Ice,0);
    int32 RosterCount=0;
    for (APlayerState* Entry : Round->PlayerArray)
        if (auto* R=Cast<ARoster>(Entry)) if (R->Team==Self->Team) ++RosterCount;
    Label(FString::Printf(TEXT("FIRETEAM  [%d]"),RosterCount),W-57,33,.95f,White,1);
    const float Ping=Self->GetPingInMilliseconds();
    for (int i=0;i<4;++i) Box(W-46+5*i,39-4*(i+1),3,4*(i+1),Ping<200-i*45?Cyan:Rail);
    if (Pawn && Pawn->Combat)
    {
        UFluxCombat* Combat=Pawn->Combat;
        const int Id=Combat->WeaponId;
        auto* Move=Cast<UFluxMovement>(Pawn->GetCharacterMovement());
        const bool Diving=Move && Move->IsAimingPound();
        const bool Scoped=Pawn->Zoom && Id==3 && !Diving;
        const float Fov=FMath::Clamp(Pawn->Cam->FieldOfView,10.f,165.f);
        if (!Scoped && !Diving) DrawPads(this);
        if (Scoped)
        {
            // The clear aperture stays centred on the actual sight ray at every aspect ratio.
            const FLinearColor Glass(.003f,.013f,.024f,.80f);
            const float R=278;
            Box(0,0,W,Y-R,Glass);
            Box(0,Y+R,W,Y-R,Glass);
            for (int i=0;i<139;++i)
            {
                const float V=4*i-R;
                const float Half=FMath::Sqrt(R*R-(V+2)*(V+2));
                Box(0,Y+V,X-Half,4,Glass);
                Box(X+Half,Y+V,X-Half,4,Glass);
            }
            Arc(R,0,360,Panel,6,120);
            for (int i=0;i<4;++i) Arc(R,7+i*90,76,Frost.CopyWithNewOpacity(.62f),1.6f,24);
            const auto GlassInk=Frost.CopyWithNewOpacity(.72f);
            for (int Sign : {-1,1})
            {
                Line(X+Sign*24,Y,X+Sign*274,Y,Panel,2);
                Line(X+Sign*24,Y,X+Sign*274,Y,GlassInk,1);
                Line(X,Y+Sign*23,X,Y+Sign*259,Panel,1.3f);
                for (int i=1;i<=12;++i)
                {
                    const float U=X+Sign*i*21, Tick=(i%4==0) ? 9 : 3;
                    Line(U,Y-Tick,U,Y+Tick,GlassInk,1.4f);
                }
            }
            for (int i=2;i<=6;++i)
                Line(X-13+i,Y+i*21,X+13-i,Y+i*21,GlassInk,1.4f);
            Label(TEXT("ZENITH"),X-303,Y-16,1,Frost,1);
            Label(FString::Printf(TEXT("%.1fx"),FMath::Tan(FMath::DegreesToRadians(Pawn->FieldOfView*.5f))/
                FMath::Tan(FMath::DegreesToRadians(Fov*.5f))),X+303,Y-16,1,White,0);
        }
        for (TActorIterator<AVanguard> It(GetWorld());It;++It)
        {
            if (*It==Pawn) continue;
            const ARoster* FriendState=It->GetPlayerState<ARoster>();
            if (!FriendState || FriendState->Team!=Self->Team) continue;
            FVector2D Pixel;
            if (!PlayerOwner->ProjectWorldLocationToScreen(It->GetActorLocation()+FVector(0,0,125),Pixel,true)) continue;
            const float U=Pixel.X/S, V=Pixel.Y/S;
            if (FMath::Abs(U-X)<38 && FMath::Abs(V-Y)<38) continue;
            if (Scoped && FMath::Square(U-X)+FMath::Square(V-Y)>67000) continue;
            if (V<104 || V>H-160 || U<50 || U>W-50) continue;
            Label(FriendState->GetPlayerName().Left(13),U,V-12,1.f,Cyan);
            Hull({{U-8,V},{U+8,V},{U,V+8}},Cyan,Clear);
        }

        const float Hurt=1.f-FMath::Clamp((Now-Pawn->HurtAt)/1.1f,0.f,1.f);
        const bool Broken=Pawn->Shield<=0;
        const float Alert=.74f+.26f*FMath::Sin(LocalTime*8);
        const FLinearColor Warning(1,.13f,.055f);
        if (Hurt>0)
        {
            const auto Delta=(Pawn->OriginHit-Pawn->GetActorLocation()).Rotation().Yaw-PlayerOwner->GetControlRotation().Yaw;
            const float A=float(Delta)-90;
            const FLinearColor Warn=Warning.CopyWithNewOpacity(Hurt);
            Arc(93,A-17,34,Panel.CopyWithNewOpacity(.5f*Hurt),8,14);
            Arc(93,A-17,34,Warn,4,14);
            Arc(98,A-4,8,Warn,3,5);
        }
        if (Broken || Hurt>0)
        {
            const float Edge=Broken ? .32f*Alert+.35f*Hurt : .22f*Hurt;
            const FLinearColor EdgeHue=Broken ? Warning : Frost;
            for (int i=0;i<14;++i)
            {
                const auto Tint=EdgeHue.CopyWithNewOpacity(Edge*FMath::Square(1-i/14.f));
                Box(0,i*3,W,3,Tint);
                Box(0,H-3-i*3,W,3,Tint);
                Box(i*4,42,4,H-84,Tint);
                Box(W-4-i*4,42,4,H-84,Tint);
            }
        }
        // Use the same body and head volumes as the authoritative hitscan.
        const FVector Eye=Pawn->GetPawnViewLocation();
        const FVector Aim=PlayerOwner->GetControlRotation().Vector();
        double Nearest=20000.;
        FCollisionQueryParams AimQuery(SCENE_QUERY_STAT(ReticleAim),false,Pawn);
        for(TActorIterator<AVanguard> It(GetWorld());It;++It)AimQuery.AddIgnoredActor(*It);
        FHitResult Obstruction;
        if(GetWorld()->LineTraceSingleByChannel(Obstruction,Eye,Eye+Aim*Nearest,ECC_Visibility,AimQuery))
            Nearest=Obstruction.Distance;
        bool EnemyAim=false,HeadAim=false;
        auto RaySphere=[&](FVector Center,float Radius,double& Limit){
            FVector Offset=Center-Eye;
            const double Along=Offset|Aim;
            const double Disc=Radius*Radius-(Offset-Aim*Along).SizeSquared();
            if(Disc<0)return false;
            const double Root=FMath::Sqrt(Disc);
            if(Along+Root<0 || Along-Root>=Limit)return false;
            Limit=FMath::Max(0.,Along-Root);return true;
        };
        for(TActorIterator<AVanguard> It(GetWorld());It;++It){
            if(*It==Pawn || It->HP<=0)continue;
            const ARoster* Other=It->GetPlayerState<ARoster>();
            if(!Other)continue;
            const FVector C=It->GetActorLocation();
            const float Half=It->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
            const float Radius=FMath::Min(31.f,Half*.48f);
            bool IsEnemy=Other->Team!=Self->Team;
            for(int J=0;J<=4;J++){
                const double Z=FMath::Lerp(-Half+Radius,Half-Radius-28.f,J*.25f);
                if(RaySphere(C+FVector(0,0,Z),Radius,Nearest)){EnemyAim=IsEnemy;HeadAim=false;}
            }
            if(RaySphere(C+FVector(0,0,Half-25),18,Nearest)){EnemyAim=IsEnemy;HeadAim=IsEnemy;}
        }
        const float Hit=Pulse(Combat->LastHitTime,.30f);
        const float Kill=Pulse(Combat->LastKillTime,.68f);
        const float Head=Pulse(Combat->LastHeadTime,.23f);
        const float Crack=Pulse(Combat->LastBreakTime,.38f);
        const float Charge=FMath::Clamp(Combat->ChargeAlpha(),0.f,1.f);
        const float Kick=FMath::Clamp(Pawn->Kick,0.f,1.f);
        const float Focus=FMath::Clamp(Fov/FMath::Max(1.f,Pawn->FieldOfView),.63f,1.f);
        const float Gap=8*Focus+Kick*3;
        auto Mark=[&](float U,float V,float A,float B,FLinearColor Ink,float T=1.6f)
        {
            if(EnemyAim)Ink=Warning;
            Line(X+U,Y+V,X+A,Y+B,Panel.CopyWithNewOpacity(.62f),T+1.5f);
            Line(X+U,Y+V,X+A,Y+B,Ink,T);
        };
        auto Bow=[&](float Radius,float Angle,float Span,FLinearColor Ink)
        {
            if(EnemyAim)Ink=Warning;
            Arc(Radius,Angle,Span,Panel.CopyWithNewOpacity(.61f),3.2f,14);
            Arc(Radius,Angle,Span,Ink,1.7f,14);
        };
        auto Reticle=[&]()
        {
            // Only the outside marks react to recoil. The centre stays on the aiming ray.
            for (int D : {-1,1})
            {
                const float G=D*Gap;
                switch (Id)
                {
                case 0:
                {
                    const float R=21*Focus+Kick*2.8f;
                    for(int J:{-1,1}) Bow(R,D*90+J*45-31,62,Ice);
                    Mark(D*(R-4),0,D*(R+5),0,Ice,1.1f);
                    Mark(0,D*(R-4),0,D*(R+5),Ice,1.1f);
                    Mark(D*6,0,D*10,0,Ice,1);
                    break;
                }
                case 1:
                {
                    const float R=11*Focus+Kick*4;
                    Bow(R,D*90+53,74,Ice);
                    Mark(D*(R+2),0,D*(R+6),0,Ice,1.2f);
                    Mark(D*4,R+4,0,R+1,White,1.2f);
                    break;
                }
                case 2:
                    Bow(Gap+6,D*90-56,112,White);
                    Mark(G+D*4,0,G+D*11,0,Frost);
                    break;
                case 3:
                    Mark(G,0,D*22,0,White,1.2f);
                    Mark(0,G,0,D*22,White,1.2f);
                    break;
                case 4:
                {
                    const float Cone=FMath::Clamp(X*.105f/FMath::Tan(FMath::DegreesToRadians(.5f*Fov)),20.f,160.f);
                    for (int T : {-1,1}) Bow(Cone,D*90+T*45-26,52,White);
                    Mark(D*6,0,D*11,0,White);
                    break;
                }
                case 5:
                    for (int T : {-1,1})
                    {
                        Mark(D*19,T*14,D*19,T*6,White);
                        Mark(D*19,T*14,D*11,T*14,White);
                    }
                    Mark(D*4,9,D*8,9,Gold);
                    break;
                case 6:
                    Mark(G,0,G+10*D,0,White);
                    Mark(D*6,11,0,6,Frost);
                    break;
                case 7:
                    Mark(G+D*5,-7,G+D*5,7,White);
                    Mark(G+D*5,0,G+D*11,0,Frost);
                    break;
                case 8:
                    Bow(12+3*Kick,D*90-75,106,Frost);
                    Mark(D*7,0,D*10,0,White);
                    break;
                case 9:
                    Mark(D*13,-8,D*6,0,Frost,2);
                    Mark(D*13,8,D*6,0,White,2);
                    break;
                case 10:
                    Bow(18,D*90-80,160,White);
                    if (Charge>0) Arc(23,D*90-80,160*Charge,Charge>=.99f ? Gold : Frost,3,20);
                    break;
                }
            }
            const float Dot=Scoped ? 1 : 1.5f;
            Box(X-Dot-1,Y-Dot-1,Dot*2+2,Dot*2+2,Panel);
            const float CenterDot=HeadAim?2.4f:Dot;
            Box(X-CenterDot,Y-CenterDot,CenterDot*2,CenterDot*2,HeadAim?Warning:(Scoped ? Gold : White));
        };
        if (Diving)
        {
            FVector Landing;
            const bool Valid=Move->GetPoundTarget(Landing);
            const float Power=FMath::Clamp(Move->PoundAlpha(),0.f,1.f);
            const bool Ready=Valid && Power>=1.f;
            const auto Highlight=!Valid ? Warning : Ready ? Gold : Frost;
            if (Valid)
            {
                // Project the gameplay radius, including foreshortening as the player pitches.
                auto ProjectPoint=[&](const FVector& Position,FVector2D& UV)
                {
                    if (!PlayerOwner->ProjectWorldLocationToScreen(Position,UV,true)) return false;
                    UV/=S;
                    return UV.X>-W && UV.X<2*W && UV.Y>-H && UV.Y<2*H;
                };
                FVector2D Prev;
                bool PrevValid=false;
                for (int i=0;i<=96;++i)
                {
                    const float A=i*(2*PI/96.f);
                    const FVector Offset=FVector(FMath::Cos(A),FMath::Sin(A),0)*Move->PoundRadius;
                    FVector2D UV;
                    const bool Visible=ProjectPoint(Landing+Offset,UV);
                    if (Visible && PrevValid && i%8!=0)
                    {
                        Line(Prev.X,Prev.Y,UV.X,UV.Y,Panel,5);
                        Line(Prev.X,Prev.Y,UV.X,UV.Y,Highlight,Ready ? 3 : 2);
                    }
                    if (Visible) Prev=UV;
                    PrevValid=Visible;
                }
                FVector2D Centre;
                if (ProjectPoint(Landing,Centre))
                {
                    for (int Side : {-1,1}) for (int Dir : {-1,1})
                    {
                        Line(Centre.X+Side*11,Centre.Y,Centre.X,Centre.Y+Dir*9,Panel,5);
                        Line(Centre.X+Side*11,Centre.Y,Centre.X,Centre.Y+Dir*9,Highlight,2);
                    }
                }
            }
            const float AimRadius=38-9*Power;
            Arc(AimRadius,0,360,Panel,6,60);
            if (Power>0) Arc(AimRadius,-90,Power*360,Highlight,3,60);
            for (int Sign : {-1,1})
            {
                Mark(Sign*7,-3,0,2,Highlight,2);
                Mark(Sign*7,-10,0,-5,White,1.5f);
            }
            Hex(X,Y+66,125,15,12,Panel,Highlight.CopyWithNewOpacity(.65f));
            const FString Action=!Valid ? FString(TEXT("AIM AT OPEN GROUND")) :
                Ready ? FString(TEXT("RELEASE TO STRIKE")) :
                FString::Printf(TEXT("GROUND POUND    %02d%%"),FMath::FloorToInt(Power*100));
            Label(Action,X,Y+66,1.02f,Highlight);
        }
        else Reticle();
        if (Hit>0 || Kill>.55f || Head>0)
        {
            const float Strength=FMath::Max3(Hit,Head,FMath::Max(0.f,(Kill-.55f)/.45f));
            const float R=10+4*(1-Strength), L=Kill>.55f ? 13 : 9;
            const auto Highlight=(Kill>.55f ? Warning : Head>0 ? Gold : White).CopyWithNewOpacity(FMath::Sqrt(Strength));
            for (int I : {-1,1}) for (int J : {-1,1})
            {
                Line(X+I*R,Y+J*R,X+I*(R+L),Y+J*(R+L),Panel.CopyWithNewOpacity(Strength),4);
                Line(X+I*R,Y+J*R,X+I*(R+L),Y+J*(R+L),Highlight,2);
            }
        }
        if (Kill>0 || Crack>0)
        {
            const float Fade=FMath::Min(1.f,(Kill>0 ? Kill : Crack)*3);
            const auto Highlight=(Kill>0 ? Gold : Frost).CopyWithNewOpacity(Fade);
            const float Lift=Y-62+6*FMath::Square(Kill>0 ? Kill : Crack);
            Hex(X,Lift,68,11,10,Panel.CopyWithNewOpacity(.84f*Fade),Highlight.CopyWithNewOpacity(.4f*Fade));
            Label(Kill>0 ? TEXT("ELIMINATED") : TEXT("SHIELD BREAK"),X,Lift,.95f,Highlight);
        }
        if (!Diving && Combat->bReloading)
        {
            Box(X-41,Y+38,82,5,Panel);
            Box(X-40,Y+39,80*FMath::Clamp(Combat->ReloadAlpha(),0.f,1.f),3,Frost);
            Label(TEXT("RELOADING"),X,Y+57,.95f,White);
        }
        else if (!Diving && !Combat->Ammo) Label(Combat->Reserve ? TEXT("RELOAD") : TEXT("EMPTY"),X,Y+46,1,Gold);

        // Movement radar measures planar distance and rotates with the camera.
        const float RX=105, RY=H-120, RR=72;
        Disc(RX,RY,RR,Ink,Ice,72);
        for (float R : {24.f,48.f,68.f}) Disc(RX,RY,R,Clear,Rim.CopyWithNewOpacity(.22f),48);
        for(int i=0;i<8;++i)
        {
            const float A=i*PI/4;
            const float DX=FMath::Cos(A),DY=FMath::Sin(A);
            Line(RX+DX*15,RY+DY*15,RX+DX*RR,RY+DY*RR,Rim.CopyWithNewOpacity(.26f),1);
            for(int j=1;j<=3;++j) Box(RX+DX*24*j-1,RY+DY*24*j-1,2,2,Rim);
        }
        const FRotator Heading(0,PlayerOwner->GetControlRotation().Yaw,0);
        for(TActorIterator<AVanguard> It(GetWorld());It;++It)
        {
            if (*It==Pawn || It->HP<=0) continue;
            const auto* Pilot=It->GetPlayerState<ARoster>();
            if (!Pilot) continue;
            const bool Ally=Pilot->Team==Self->Team;
            if (!Ally && It->GetVelocity().SizeSquared2D()<FMath::Square(185.)) continue;
            const FVector Delta=Heading.UnrotateVector(It->GetActorLocation()-Pawn->GetActorLocation());
            if (Delta.SizeSquared2D()>1800.*1800. || FMath::Abs(Delta.Z)>800) continue;
            const float U=RX+Delta.Y*(RR-5)/1800, V=RY-Delta.X*(RR-5)/1800;
            const auto Hue=Ally ? Cyan : FLinearColor(1,.09f,.08f);
            Disc(U,V,6,Hue.CopyWithNewOpacity(.16f),Clear);
            Disc(U,V,3.6f,Hue,Clear);
            if (FMath::Abs(Delta.Z)>165)
            {
                const float D=Delta.Z>0?-1:1;
                Line(U-3,V+6*D,U,V+9*D,Hue);
                Line(U+3,V+6*D,U,V+9*D,Hue);
            }
        }
        Hull({{RX,RY-10},{RX+7,RY+7},{RX,RY+4}},Ice,Clear);
        Hull({{RX,RY-10},{RX-7,RY+7},{RX,RY+4}},Cyan,Clear);
        Label(TEXT("18 m"),47,H-55,1,Ice);

        const auto ShieldInk=Broken ? Warning : FLinearColor::LerpUsingHSV(Cyan,White,Hurt*Hurt);
        Hex(351,H-88,162,41,31,Ink,Rim);
        Line(222,H-129,488,H-129,Rim);
        Line(220,H-87,484,H-87,Rim);
        Label(Broken?TEXT("SHIELD DOWN"):Pawn->Shield>100?TEXT("OVERSHIELD"):TEXT("SHIELDS"),268,H-114,.96f,ShieldInk,0);
        Pips(262,H-105,220,11,Pawn->Shield*.01f,10,ShieldInk);
        if (Pawn->Shield>100) Pips(262,H-105,220,11,(Pawn->Shield-100)*.01f,10,Gold);
        Hull({{234,H-114},{244,H-117},{254,H-114},{253,H-104},{244,H-96},{235,H-104}},ShieldInk.CopyWithNewOpacity(.22f),ShieldInk,2);
        Hull({{239,H-111},{244,H-113},{249,H-111},{249,H-105},{244,H-101},{239,H-105}},ShieldInk,Clear);
        Label(TEXT("HEALTH"),254,H-75,.96f,White,0);
        Pips(250,H-65,229,7,Pawn->HP*.01f,1,Pawn->HP<45 ? Warning : Ice);
        Glow(229,H-78,229,H-60,Ice,5);
        Glow(220,H-69,238,H-69,Ice,5);

        if (Move)
        {
            const float Boost=1.f-FMath::Clamp(Move->BoostRemaining()/FMath::Max(.01f,Move->BoostCooldown),0.f,1.f);
            const float U=W-375;
            Hex(U,H-89,108,27,20,Ink,Rim);
            for (int i=0;i<3;++i)
            {
                const float V=H-92+i*7;
                Line(U-73,V,U-60,V-10,Cyan,5-i*2);
                Line(U-60,V-10,U-47,V,Cyan,5-i*2);
            }
            Label(TEXT("BOOST"),U-29,H-99,.96f,White,0);
            Pips(U-33,H-87,117,10,Boost,6,Frost);
            if (Boost<1) Label(FString::Printf(TEXT("%.1f"),Move->BoostRemaining()),U+75,H-99,.92f,Ice,1);

            const bool Falling=Move->IsFalling();
            const bool Available=Move->bAllowPound && Move->AttackRemaining()<=0 && (!Falling || Move->CanPound());
            const auto PowerInk=(!Available&&!Diving&&!Move->IsDiving())?Faint:Gold;
            const float V=H-132;
            Hull({{X-83,H-112},{X+83,H-112},{X+117,H-64},{X+90,H-44},{X+56,H-24},{X-56,H-24},{X-90,H-44},{X-117,H-64}},Ink,Clear);
            Hex(X,V,53,43,31,Ink,PowerInk.CopyWithNewOpacity(.49f));
            Hex(X,V,46,35,25,PowerInk.CopyWithNewOpacity(.09f),PowerInk,2.5f);
            // Falling gauntlet and split impact mark.
            Hull({{X+4,V-23},{X+16,V-16},{X+7,V-3},{X-4,V-10}},PowerInk,Clear);
            Hull({{X-6,V-8},{X+6,V-1},{X+1,V+8},{X-6,V+11},{X-14,V+3}},PowerInk,Clear);
            for(int Dir : {-1,1})
            {
                Line(X,V+20,X+Dir*14,V+20,PowerInk,2.5f);
                Line(X+Dir*8,V+20,X+Dir*22,V+4,PowerInk,2);
                Line(X+Dir*14,V+20,X+Dir*23,V+16,PowerInk,2);
            }
            Label(TEXT("GROUND POUND"),X,H-84,1.13f,White);
            Hex(X,H-61,55,9,7,PowerInk,Clear);
            const TCHAR* StateText=Move->IsDiving()?TEXT("STRIKE"):Diving?(Move->PoundAlpha()>=1.f?TEXT("RELEASE"):TEXT("CHARGING")):
                !Move->bAllowPound?TEXT("OFF"):Available?TEXT("READY"):TEXT("LOCKED");
            const FString Status=Move->AttackRemaining()>0 && !Move->IsDiving() && Move->bAllowPound
                ? FString::Printf(TEXT("%.1f s"),Move->AttackRemaining()) : FString(StateText);
            Label(Status,X,H-61,1.f,FLinearColor(.005f,.009f,.016f));
            Label(TEXT("HOLD  V  /  RS"),X,H-36,.9f,White);
        }

        const bool SameWeapon=Pawn->DisplayWeapon==Id && Pawn->CounterValue>=0;
        const int Shown=SameWeapon?Pawn->CounterValue:Combat->Ammo;
        const int Stock=SameWeapon?Pawn->DisplayReserve:Combat->Reserve;
        const float Fraction=Shown/float(FMath::Max(1,Combat->Capacity()));
        const FLinearColor Supply=Fraction<=0 ? Warning : Fraction<=.22f ? Gold : Cyan;
        const float L=W-253;
        Hex(L+119,H-91,119,42,29,Ink,Rim);
        Line(L+30,H-49,L+207,H-49,Supply);
        Label(FString::Printf(TEXT("%d  %s"),Combat->ActiveSlot,*Combat->WeaponLabel()),L+27,H-111,.84f,Supply,0);
        Hex(L+84,H-151,73,16,12,Ink,Rim);
        Label(FString::Printf(TEXT("%d  %s"),3-Combat->ActiveSlot,*Combat->OtherLabel()),L+23,H-151,.78f,Ice,0);
        Label(FString::FromInt(Combat->OtherAmmo),L+143,H-151,.9f,White,1);
        // Minimal line silhouette follows the equipped weapon class.
        const float GunX=L+161, GunY=H-112;
        auto Path=[&](const TArray<P2>& Points)
        {
            for(int i=1;i<Points.Num();++i)
            {
                const P2 A=Points[i-1],B=Points[i];
                Line(GunX+A.X,GunY+A.Y,GunX+B.X,GunY+B.Y,Supply,1.3f);
            }
        };
        if(Id==1)
        {
            Path({{-20,-5},{11,-5},{14,0},{11,1},{14,10},{5,10},{1,1},{-20,1},{-20,-5}});
            Path({{-7,1},{-5,6},{2,6}});
        }
        else if(Id==9)
        {
            Path({{-34,-3},{8,-5},{19,0},{8,5},{-34,2},{6,0},{-34,-3}});
            Path({{19,0},{33,0}});
        }
        else
        {
            Path({{-34,-2},{-25,-2},{-22,-5},{8,-5},{11,-3},{29,-3},{32,1},{31,8},{25,9},{15,3},{6,3},{8,9},{2,9},{-3,3},{-8,3},{-11,8},{-17,8},{-16,3},{-24,2},{-26,0},{-34,0},{-34,-2}});
            Path({{-22,-1},{6,-1},{18,2},{28,2}});
            if(Id==0||Id==3||Id==6) Path({{-8,-6},{-6,-9},{6,-9},{8,-6}});
        }
        Label(FString::Printf(TEXT("%02d"),Shown),L+44,H-73,2.32f,Fraction<=.22f?Supply:White,0);
        if (Id!=8 && Id!=9) Label(FString::Printf(TEXT("|  %d"),Stock),L+99,H-72,1.26f,Ice,0);
        Pips(L+42,H-98,149,5,Fraction,12,Supply);
        const auto FragInk=Combat->Grenades>0?Ice:Faint;
        Hex(W-68,H-153,42,18,14,Ink,Rim);
        Disc(W-82,H-151,9,Cyan.CopyWithNewOpacity(.35f),FragInk);
        Box(W-87,H-165,10,4,FragInk);
        for(int i=0;i<3;++i) Box(W-89,H-156+i*4,14,2,FragInk);
        Label(FString::FromInt(Combat->Grenades),W-53,H-153,1.64f,White);
        for (TActorIterator<AFluxOrb> It(GetWorld());It;++It)
        {
            const FVector Diff=It->GetActorLocation()-Pawn->GetActorLocation();
            if (Diff.SizeSquared()>FMath::Square(750.)) continue;
            const float A=FMath::DegreesToRadians(float(Diff.Rotation().Yaw-PlayerOwner->GetControlRotation().Yaw));
            const float U=X+127*FMath::Sin(A), V=Y-127*FMath::Cos(A);
            Line(U-9,V+7,U,V-10,Gold,2);
            Line(U+9,V+7,U,V-10,Gold,2);
            Line(U-9,V+7,U+9,V+7,Gold,2);
            Label(TEXT("!"),U,V+1,.8f,Gold);
        }

        if (PlayerOwner->WasInputKeyJustPressed(EKeys::F3)) Debug=!Debug;
        if (Debug)
        {
            UNetConnection* Net=PlayerOwner->GetNetConnection();
            Box(36,34,320,101,Panel);
            Label(FString::Printf(TEXT("FPS %.0f    SERVER %d Hz    RTT %.0f ms"),
                1.f/FMath::Max(.0001f,GetWorld()->GetDeltaSeconds()),Combat->ServerHz,Self->GetPingInMilliseconds()),48,51,.94f,White,0);
            Label(FString::Printf(TEXT("REWIND %.1f ms    LOST IN / OUT %d / %d"),Combat->RewindMs,
                Net ? Net->InTotalPacketsLost : 0,Net ? Net->OutTotalPacketsLost : 0),48,74,.94f,White,0);
            Label(FString::Printf(TEXT("TRIGGERS %d    CONFIRMED HITS %d"),Combat->PredictedShots,Combat->ConfirmedHits),48,97,.94f,Frost,0);
            Label(FString::Printf(TEXT("REJECTED INPUTS %d"),Combat->RejectedInputs),48,119,.94f,Faint,0);
        }
    }

    const int32 Seconds=FMath::Max(0,FMath::CeilToInt(Round->EndAt-FMath::Max(Now,Round->StartAt)));
    Hull({{X-79,51},{X+79,51},{X+42,90},{X-42,90}},Ink,Clear);
    for(int Dir:{-1,1})
    {
        const int Side=Dir<0 ? 1:0;
        const auto InkTeam=Side ? Cyan:Hot;
        const float Far=X+Dir*204, Near=X+Dir*52;
        Hull({{Near,87},{Near+Dir*29,52},{Far-Dir*13,52},{Far,69},{Far-Dir*15,87}},Ink,Rim);
        Hull({{Near,87},{Near+Dir*29,52},{Far-Dir*32,52},{Far-Dir*38,87}},InkTeam.CopyWithNewOpacity(.18f),Clear);
        Glow(Near,87,Near+Dir*28,52,InkTeam,1.2f);
        Glow(Near,87,Near+Dir*115,87,InkTeam,Side==Self->Team?3:1.5f);
        const float U=X+Dir*173;
        for(int D:{-1,1})
        {
            Hull({{U+D*1,66},{U+D*13,58},{U+D*11,64},{U+D*1,72}},InkTeam,Clear);
            Hull({{U+D*1,74},{U+D*9,68},{U+D*3,76},{U+D*1,82}},InkTeam,Clear);
        }
        Label(FString::Printf(TEXT("%02d"),Side?Round->Blue:Round->Red),X+Dir*112,69,1.92f,White);
    }
    Label(TEXT("TEAM SLAYER"),X,59,.89f,Ice);
    Label(FString::Printf(TEXT("%d:%02d"),Seconds/60,Seconds%60),X,76,1.3f,Seconds<=30 ? Gold : White);
    if (Now-Round->FeedAt<4 && !Round->Feed.IsEmpty())
    {
        const float Age=FMath::Max(0.f,Now-Round->FeedAt);
        const float Fade=FMath::SmoothStep(0.f,.12f,Age)*FMath::SmoothStep(0.f,.5f,4.f-Age);
        const float Left=36-16*FMath::Exp(-17*Age);
        Hex(Left+191,119,200,15,10,Ink.CopyWithNewOpacity(.66f*Fade),Clear);
        Glow(Left,107,Left,131,Cyan.CopyWithNewOpacity(Fade),1.5f);
        Label(Round->Feed.Left(48),Left+12,119,1.02f,White.CopyWithNewOpacity(Fade),0);
    }
    const bool Ended=Round->ResetAt>0;
    if (!Ended && Round->StartAt>Now)
    {
        Hex(X,Y-109,156,37,26,Ink,Rim);
        const float Progress=1-FMath::Frac(Round->StartAt-Now);
        Glow(X-116,Y-73,X-116+232*Progress,Y-73,Ice,2);
        Label(TEXT("TEAM SLAYER   /   NEXUS"),X,Y-126,1.15f,Frost);
        Label(FString::FromInt(FMath::CeilToInt(Round->StartAt-Now)),X,Y-95,1.85f,White);
    }
    else if (!Ended && !Pawn && Self->ReturnAt>Now)
    {
        Hex(X,Y+108,154,24,17,Ink,Rim);
        Label(FString::Printf(TEXT("REDEPLOYING IN  %d"),FMath::CeilToInt(Self->ReturnAt-Now)),X,Y+108,1.24f,White);
    }
    if (Ended || PlayerOwner->IsInputKeyDown(EKeys::Tab) || PlayerOwner->IsInputKeyDown(EKeys::Gamepad_Special_Left))
    {
        Box(X-366,Y-210,732,420,FLinearColor(.005f,.011f,.023f,.97f));
        FString Title=TEXT("TEAM SLAYER");
        if (Ended) Title=Round->Red==Round->Blue ? TEXT("DRAW") :
            ((Round->Red>Round->Blue)==(Self->Team==0) ? TEXT("VICTORY") : TEXT("DEFEAT"));
        Label(Title,X,Y-166,1.96f,White);
        for (int t=0;t<2;++t)
        {
            const float U=X-340+t*352;
            Box(U,Y-119,328,3,Teams[t]);
            Label(t ? TEXT("BLUE") : TEXT("RED"),U+11,Y-93,1.17f,Teams[t],0);
            Label(TEXT("K"),U+250,Y-93,1,Faint);
            Label(TEXT("D"),U+299,Y-93,1,Faint);
            int Row=0;
            for (APlayerState* Entry : Round->PlayerArray)
            {
                ARoster* Member=Cast<ARoster>(Entry);
                if (!Member || Member->Team!=t || Row>=4) continue;
                const float V=Y-52+Row++*46;
                Box(U,V-19,328,38,Teams[t].CopyWithNewOpacity(Member==Self ? .29f : .08f));
                Label(Member->GetPlayerName().Left(19),U+11,V,1.1f,White,0);
                Label(FString::FromInt(Member->Kills),U+250,V,1.15f,White);
                Label(FString::FromInt(Member->Deaths),U+299,V,1.15f,Faint);
            }
        }
        Label(Ended ? FString::Printf(TEXT("REMATCH IN  %d"),FMath::Max(0,FMath::CeilToInt(Round->ResetAt-Now))) :
            FString(TEXT("NEXUS    /    4 v 4")),X,Y+163,1.14f,Frost);
    }
}


