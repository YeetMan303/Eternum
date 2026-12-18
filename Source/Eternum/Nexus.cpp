#include "Nexus.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerStart.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

extern void BuildVista(UWorld* World);

ANexus::ANexus()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bAllowTickOnDedicatedServer = false;
    PrimaryActorTick.TickInterval = .075f;
    SetNetAddressable();
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Datum")));
    RootComponent->SetMobility(EComponentMobility::Static);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Material(TEXT("/Game/Forge/M_Deck.M_Deck"));
    Block = Cube.Object;
    Finish = Material.Object;
    // Support opening an uncooked workspace before the Forge material import runs.
    if (!Finish)
    {
        static ConstructorHelpers::FObjectFinder<UMaterialInterface> Plain(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
        Finish = Plain.Object;
    }
}

void ANexus::Tick(float Dt)
{
    Super::Tick(Dt);
    // Foundry hides and restores parts in a single pass. Keep their panel kits in sync.
    for (int I=0; I<Facings.Num(); ++I)
    {
        const bool Visible = FacingHosts[I]->IsVisible();
        if (Visible != Facings[I]->IsVisible()) Facings[I]->SetVisibility(Visible);
    }
}

FString ANexus::LocationName(const FVector& P)
{
    const double X = FMath::Abs(P.X);
    if (X > 3000) return P.X < 0 ? TEXT("Red Base") : TEXT("Blue Base");
    if (P.Y < -1750) return X < 850 ? TEXT("Sniper Platform") : TEXT("Catwalk");
    if (P.Y > 2420 && X > 650) return TEXT("Maintenance Tunnel");
    if (P.Y > 1450) return X < 900 ? TEXT("Reactor") : TEXT("Power Station");
    if (X < 850 && FMath::Abs(P.Y) < 400) return P.Z > 450 ? TEXT("Top Mid") : TEXT("Bottom Mid");
    if (FMath::Abs(P.Y) < 340 && X < 2150) return TEXT("Bridge");
    if (P.Y < -680 && X < 850) return TEXT("Overlook");
    if (X < 1200) return TEXT("Central Core");
    return P.X < 0 ? TEXT("Red Control") : TEXT("Blue Control");
}

void ANexus::PostInitializeComponents()
{
    Super::PostInitializeComponents();
    if (!GetWorld()->IsGameWorld() || !Block || !Finish) return;
    const bool bRender = GetNetMode() != NM_DedicatedServer;

    // Collect dimensions in centimetres. Keep decorations in the same order on all peers.
    enum ESurface { Graphite, Steel, Tile, Pearl, Coral, Cobalt, Mint, Gold,
                    Basin, Nickel, Ceramic, Night, Amber, Ice, Count };
    const FLinearColor Palette[] = {
        {.017f,.021f,.032f}, {.082f,.099f,.124f}, {.088f,.107f,.136f}, {.39f,.405f,.414f},
        {.39f,.042f,.023f}, {.021f,.10f,.32f}, {.026f,.49f,.92f}, {.84f,.374f,.045f},
        {.05f,.063f,.095f}, {.25f,.226f,.19f}, {.64f,.70f,.78f}, {.014f,.027f,.064f},
        {1.f,.49f,.16f}, {.32f,.72f,1.f}
    };
    UMaterialInstanceDynamic* Tints[Count] = {};
    if (bRender)
    {
        BuildVista(GetWorld());
        auto* Sun = NewObject<UDirectionalLightComponent>(this);
        Sun->SetupAttachment(RootComponent);
        Sun->SetMobility(EComponentMobility::Movable);
        Sun->SetRelativeRotation(FRotator(-39,63,0));
        Sun->SetIntensity(5.2f);
        Sun->SetLightColor(FLinearColor(1,.86f,.71f));
        Sun->SetLightSourceAngle(2.8f);
        Sun->SetDynamicShadowDistanceMovableLight(9800.f);
        Sun->SetDynamicShadowCascades(3);
        Sun->RegisterComponent();
        auto* Sky = NewObject<USkyLightComponent>(this);
        Sky->SetupAttachment(RootComponent);
        Sky->SetMobility(EComponentMobility::Movable);
        Sky->SetRelativeLocation(FVector(0,0,1900));
        Sky->SkyDistanceThreshold=6000.f;
        Sky->SetRealTimeCapture(true);
        Sky->SetLowerHemisphereColor(FLinearColor(.12f,.15f,.2f));
        Sky->SetIntensity(.84f);
        Sky->RegisterComponent();
        for (int Idx=0; Idx<Count; ++Idx)
        {
            Tints[Idx] = UMaterialInstanceDynamic::Create(Finish,this);
            Tints[Idx]->SetVectorParameterValue(TEXT("Color"),Palette[Idx]);
            Tints[Idx]->SetScalarParameterValue(TEXT("Glow"),Idx==Amber?9.f:Idx==Ice?6.f:Idx==Mint?2.1f:0.f);
            Tints[Idx]->SetScalarParameterValue(TEXT("Gloss"),Idx==Tile?.79f:Idx==Night?.13f:.46f);
            Tints[Idx]->SetScalarParameterValue(TEXT("Wear"),Idx==Night?.10f:Idx==Tile?.46f:.71f);
        }
    }
    auto Box = [&](double X, double Y, double Z, double W, double D, double H, ESurface Surface,
                   bool Solid = true, FRotator Rotation = FRotator::ZeroRotator)
    {
        auto* Part = NewObject<UStaticMeshComponent>(this,*FString::Printf(TEXT("Hull_%d"),Pieces.Num()));
        Part->SetNetAddressable();
        Part->SetupAttachment(RootComponent);
        Part->SetStaticMesh(Block);
        Part->SetMobility(EComponentMobility::Movable);
        Part->SetCollisionProfileName(Solid ? TEXT("BlockAll") : TEXT("NoCollision"));
        Part->SetGenerateOverlapEvents(false);
        Part->SetCastShadow(Solid || H>56);
        Part->SetCanEverAffectNavigation(false);
        Part->SetRelativeTransform(FTransform(Rotation,FVector(X,Y,Z),FVector(W,D,H)/100.));
        if (bRender) Part->SetMaterial(0,Tints[Surface]);
        Part->RegisterComponent();
        Pieces.Add(Part);
        return Part;
    };
    // Detail is instanced by surface and host. Direct edits move the whole kit while
    // preserving the original 599 structural IDs, including indices of gameplay objects.
    int Host=0;
    UStaticMesh* Chamfer=bRender?LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Forge/SM_Chamfer.SM_Chamfer")):nullptr;
    UStaticMesh* Turbine=bRender?LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Forge/SM_Turbine.SM_Turbine")):nullptr;
    TMap<int,UInstancedStaticMeshComponent*> Batches;
    auto Skin = [&](double X,double Y,double Z,double W,double D,double H,ESurface Surface,
                    FRotator Rotation=FRotator::ZeroRotator,bool Round=false)
    {
        if (!bRender) return;
        auto*& Batch=Batches.FindOrAdd((Host*2+int(Round))*Count+int(Surface));
        if (!Batch)
        {
            Batch=NewObject<UInstancedStaticMeshComponent>(this);
            UStaticMesh* Mesh=Round?Turbine:Chamfer;
            Batch->SetStaticMesh(Mesh?Mesh:Block.Get());
            Batch->SetMaterial(0,Tints[Surface]);
            Batch->SetMobility(EComponentMobility::Movable);
            Batch->SetGenerateOverlapEvents(false);
            Batch->SetCanEverAffectNavigation(false);
            Batch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Batch->SetCastShadow(Surface!=Amber && Surface!=Ice && Surface!=Mint);
            Batch->SetupAttachment(Pieces[Host]);
            Batch->SetRelativeTransform(Pieces[Host]->GetComponentTransform().Inverse());
            FacingHosts.Add(Pieces[Host]);
            Facings.Add(Batch);
        }
        Batch->AddInstance(FTransform(Rotation,FVector(X,Y,Z),FVector(W,D,H)/100.));
    };
    auto Light = [&](double X, double Y, double Z, float Radius, float Intensity, FLinearColor Hue)
    {
        if (!bRender) return;
        auto* Lamp = NewObject<UPointLightComponent>(this);
        Lamp->SetupAttachment(RootComponent);
        Lamp->SetRelativeLocation(FVector(X,Y,Z));
        Lamp->SetMobility(EComponentMobility::Movable);
        Lamp->SetCastShadows(false);
        Lamp->SetUseInverseSquaredFalloff(false);
        Lamp->SetLightFalloffExponent(2.f);
        Lamp->SetAttenuationRadius(Radius);
        Lamp->SetIntensity(Intensity*.40f);
        Lamp->SetLightColor(Hue);
        Lamp->RegisterComponent();
    };
    auto Sign = [&](FVector Position, double Yaw, float Size, const TCHAR* Label)
    {
        if (!bRender) return;
        auto* Letters = NewObject<UTextRenderComponent>(this);
        Letters->SetupAttachment(RootComponent);
        Letters->SetRelativeLocationAndRotation(Position,FRotator(0,Yaw,0));
        Letters->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Letters->SetHorizontalAlignment(EHTA_Center);
        Letters->SetVerticalAlignment(EVRTA_TextCenter);
        Letters->SetWorldSize(Size);
        Letters->SetText(FText::FromString(Label));
        Letters->RegisterComponent();
    };
    // Flush top edge at the landing. Offset the centre by the rotated half-thickness.
    auto Ramp = [&](int S, double Y, double Run, double Rise, double HalfDeck, double Width)
    {
        const double Length = FMath::Sqrt(Run*Run + Rise*Rise);
        const FRotator Tilt(-S*FMath::RadiansToDegrees(FMath::Atan2(Rise,Run)),0,0);
        const FVector Top(S*(HalfDeck + Run*.5),Y,Rise*.5);
        const FVector Centre = Top - Tilt.RotateVector(FVector(0,0,32));
        Host=Pieces.Num();
        Box(Centre.X,Y,Centre.Z,Length,Width,64,Tile,true,Tilt);
        for (int Side : {-1,1})
        {
            Box(Top.X,Y+Side*(Width/2-28),Top.Z,Length,12,2,Gold,false,Tilt);
            for(int J=0; J<9; ++J)
            {
                const double U=((J+.5)/9.-.5)*Length;
                auto Strip=[&](double V,double Z,double W,double D,double H,ESurface Tint){
                    FVector L=Top+Tilt.RotateVector(FVector(U,Side*(Width*.5-V),Z));
                    Skin(L.X,L.Y,L.Z,W,D,H,Tint,Tilt);
                };
                Strip(62,1,Length/9-5,43,2,Basin);
                Strip(63,2.5,Length/9-35,6,1.5,J%3==0?Amber:Steel);
                Strip(-4,-34,Length/9-4,12,48,Graphite);
                Strip(-11,-32,Length/9-26,4,7,Ice);
                Strip(Width*.25,1,3,Width*.5-184,1,Graphite);
            }
        }
    };
    auto Barrier = [&](int X, int Y, int W, int D, int H, ESurface Stripe)
    {
        Host=Pieces.Num();
        Box(X,Y,H*.5,W,D,H,Steel);
        Box(X,Y,H-26,W+4,D+4,16,Stripe==Mint?Basin:Stripe,false);
        Box(X,Y,H-7,W+7,D+7,14,Nickel,false);
        Box(X,Y,12,W+10,D+10,24,Graphite,false);
        const double Span=FMath::Max(W,D);
        const bool AlongY=D>W;
        const auto FacePanel=[&](double U,double V,double Z,double Width,double Thick,double Height,
                                 ESurface FinishType,double Tilt=0.)
        {
            if (AlongY) Skin(X+V,Y+U,Z,Thick,Width,Height,FinishType,FRotator(0,0,Tilt));
            else Skin(X+U,Y+V,Z,Width,Thick,Height,FinishType,FRotator(Tilt,0,0));
        };
        // Narrow bulkhead ends are the first surfaces seen leaving spawn.
        // Build a recessed machinery bay with an inset radial lock and angled toes.
        const double Depth=FMath::Min(W,D);
        for(int Side : {-1,1})
        {
            auto End=[&](double U,double Z,double Offset,double Width,double Height, double Thick,
                         ESurface Tint,double Cant=0.,bool Drum=false)
            {
                const double A=Side*(Span*.5+Offset);
                if(AlongY) Skin(X+U,Y+A,Z,Width,Drum?Height:Thick,Drum?Thick:Height,Tint,
                    Drum?FRotator(0,0,90):FRotator(Cant,0,0),Drum);
                else Skin(X+A,Y+U,Z,Drum?Width:Thick,Width,Drum?Thick:Height,Tint,
                    Drum?FRotator(90,0,0):FRotator(0,0,Cant),Drum);
            };
            const auto Accent=Stripe==Mint?Ice:Amber;
            End(0,H*.5-7,2,Depth-6,H-58,6,Graphite);
            End(0,H*.5-13,5,Depth*.76,H-92,6,Basin);
            End(0,H-48,7,Depth*.68,6,4,Accent);
            if(H>=230 && Depth>=190)
            {
                const double M=FMath::Min(H*.43,Depth*.64);
                const double Z=H*.55-10;
                End(0,Z,8,M,M,7,Nickel,0,true);
                End(0,Z,12,M*.92,M*.92,5,Graphite,0,true);
                End(0,Z,15,M*.76,M*.76,4,Steel,0,true);
                End(0,Z,18,M*.66,M*.66,4,Night,0,true);
                for(int K=-2;K<=2;++K)
                    End(0,Z+M*.10*K,21,M*(.52-.045*FMath::Abs(K)),M*.052,4,K==0?Accent:Steel);
                if(H>410){
                    End(0,H-118,9,Depth*.5,73,6,Graphite);
                    for(int K=-3;K<=3;++K)
                        End(K*Depth*.06,H-118,14,Depth*.029,54,6,Steel,24);
                    End(0,82,8,Depth*.52,66,6,Steel);
                    End(0,84,13,Depth*.44,15,6,Stripe);
                }
            }
            for(int Edge:{-1,1})
            {
                End(Edge*Depth*.421,H*.5-8,9,Depth*.12,H-82,17,Steel);
                End(Edge*Depth*.421,H*.58-12,18,Depth*.044,H*.36,4,Graphite);
                End(Edge*Depth*.421,H*.61-15,21,Depth*.016,H*.22,3,H>360?Accent:Nickel);
                End(Edge*Depth*.355,H*.185+7,15,Depth*.121,H*.24,12,Nickel,-Edge*24);
                End(Edge*Depth*.37,H-43,13,Depth*.18,34,17,Stripe);
            }
            const double V=Side*(FMath::Min(W,D)*.5+2);
            const int Panels=FMath::Max(1,FMath::RoundToInt(Span/220.));
            const double Pitch=Span/Panels;
            FacePanel(0,V,H-45,Span-10.,8,21,Graphite);
            for(int P=0; P<Panels; ++P)
            {
                const double U=(P+.5)*Pitch-Span*.5;
                FacePanel(U,V,H*.5-16,Pitch-12,6,H-94.,Basin);
                FacePanel(U,V+Side*4,H*.5-14,Pitch-26,4,H-114.,Steel);
                FacePanel(U,V+Side*5,H-45,Pitch*.65,3,4,Stripe==Mint?Ice:Amber);
                if(H>370){
                    FacePanel(U,V+Side*8,H*.47,Pitch-52,H*.019,H*.34,Basin);
                    FacePanel(U,V+Side*13,H*.47,Pitch-65,6,H*.29,Steel);
                    FacePanel(U,V+Side*10,H*.22,Pitch*.41,8,16,Graphite);
                    FacePanel(U,V+Side*15,H*.22,Pitch*.28,4,4,Accent);
                    for(int K=0;K<3;++K)
                        FacePanel(U-27+K*27,V+Side*18,H*.47,14,5,59,Stripe,-26.);
                }
                for(int Edge:{-1,1})
                {
                    FacePanel(U+Edge*(Pitch*.5-19),V+Side*6,H*.5-20,13,6,H-104.,Graphite);
                    FacePanel(U+Edge*(Pitch*.5-33),V+Side*6,54,11,6,36,Nickel,-Edge*33.);
                }
                if (Pitch>180 && H>220)
                    for (int K=0;K<4;++K)
                        FacePanel(U+Pitch*.20-K*13,V+Side*6,H-98,7,5,32,Graphite,22.);
            }
        }
    };

    auto Pennant=[&](double X,double Y,double Z,int Dir,ESurface Team,double K)
    {
        auto Emblem=[&](double U,double V,double W,double H,ESurface Surface,double Tilt,double Depth)
        {
            Skin(X+Dir*Depth*K,Y+U*K,Z+V*K,3*K,W*K,H*K,Surface,FRotator(0,0,Tilt));
        };
        Emblem(0,0,160,372,Night,0,0);
        Emblem(0,184,171,11,Nickel,0,3);
        Emblem(0,159,131,9,Team,0,3);
        for(int Side:{-1,1})
        {
            Emblem(72*Side,0,4,361,Team,0,3);
            Emblem(30*Side,29,19,81,Ceramic,Side*47,5);
            Emblem(30*Side,-4,14,62,Ceramic,Side*47,5);
            Emblem(9*Side,-45,10,84,Ceramic,-Side*5,5);
            Emblem(52*Side,-153,17,4,Pearl,0,3);
        }
    };

    Box(0,0,-60,8400,6000,120,Graphite);
    // Preserve the original flight envelope without obstructing either sky or sunlight.
    auto Bound = [](UStaticMeshComponent* Fence)
    {
        Fence->SetHiddenInGame(true);
        Fence->SetCastShadow(false);
    };
    Bound(Box(0,0,1810,8600,6200,100,Steel));
    Host=0;
    for (int I=-7; I<7; ++I)
    {
        const int X = I*600+300;
        for (int J=-5; J<5; ++J)
        {
            const int Y=J*600+300;
            Box(X,Y,0,595,595,1,Tile,false);
            for(int S:{-1,1})
            {
                Skin(X+S*254,Y,1,5,551,.55,Steel);
                Skin(X+S*277,Y,1,17,289,.6,Basin);
                Skin(X+S*251,Y+S*249,1.1,68,7,.7,Basin,FRotator(0,-45,0));
            }
        }
        // The former ceiling beams become paired, recessed service trenches.
        Box(X,0,1.2,33,5980,1,Graphite,false);
        for(int J=-5;J<5;++J)
        {
            Skin(X,J*600+300,2,19,562,1,Steel);
            for(int N=-3;N<=3;++N) Skin(X,J*600+300+13*N,2.8,21,6,1,Graphite);
        }
        for (int S : {-1,1})
        {
            const int H=S<0 && FMath::Abs(X)<1200 ? 560:240;
            Box(X,S*2990,H*.5,598,22,H,Steel,false);
            Box(X,S*2982,H-40,584,25,61,Graphite,false);
            Box(X,S*2967,H-46,405,9,6,S<0 ? Ice : Amber,false);
            Box(X,S*2987,H,597,45,22,Nickel,false);
        }
    }
    Host=Pieces.Num();
    Box(0,0,428,1700,600,64,Steel);
    for (int S : {-1,1})
    {
        Skin(0,S*298,410,1708,16,24,Graphite);
        for (int I=-3;I<=3;++I)
        {
            Skin(I*237,S*306,411,172,6,5,Amber);
            Skin(I*237,S*309,438,208,14,24,Basin);
        }
    }
    for (int K=0;K<40;++K)
    {
        const FRotator Rot(0,K*9.,0);
        const FVector U=Rot.Vector();
        Skin(U.X*227,U.Y*227,461,64,34,2,Graphite,Rot);
        Skin(U.X*223,U.Y*223,463,12,34,2,Nickel,Rot);
        Skin(U.X*247,U.Y*247,464,5,38,2,Amber,Rot);
        if(K%5==0) Skin(U.X*270,U.Y*270,462,20,8,2,Ceramic,Rot);
    }
    Host=Pieces.Num();
    Box(0,-2400,388,1400,760,64,Steel);
    Skin(0,-2018,367,1400,15,19,Graphite);
    for(int I=-3;I<=3;++I) Skin(I*195,-2009,367,135,6,5,Ice);
    for (int S : {-1,1})
    {
        const ESurface Team = S < 0 ? Coral : Cobalt;
        const double Face = S < 0 ? 0 : 180;
        Host=Pieces.Num();
        Box(S*4250,0,880,100,6000,1760,Graphite);
        Bound(Box(0,S*3050,880,8400,100,1760,Graphite));
        Box(S*4188,0,520,28,2250,920,Basin,false);
        Sign(FVector(S*4168,0,655),Face,129,S<0 ? TEXT("A  /  01") : TEXT("B  /  02"));
        for(int V:{-1,1})
        {
            Skin(S*4155,V*908,541,84,316,1082,Steel);
            Skin(S*4104,V*908,501,26,268,1002,Graphite);
            Pennant(S*4088,V*908,626,-S,Team,1.42);
            Skin(S*4180,V*2560,458,62,682,916,Basin);
            Skin(S*4094,V*2690,429,131,98,874,Steel,FRotator(-S*7,0,0));
            for(int J=-1;J<2;++J)
            {
                Skin(S*4170,V*359,J*273+410,21,657,254,Steel);
                Skin(S*4147,V*359,J*273+290,46,654,17,Graphite);
                Skin(S*4122,V*359,J*273+290,5,296,4,Amber);
            }
            Skin(S*3850,V*1530,1172,1520,511,183,Graphite,FRotator(0,0,-V*6));
            Skin(S*3840,V*1530,1062,1210,74,24,Steel);
            Skin(S*3840,V*1530,1046,920,22,11,Amber);
            // Painted approach tracks curve visually into the side exits.
            for(int I=0;I<5;++I)
            {
                const double LX=S*(3780-145*I);
                Skin(LX,V*925,3.6,130,12,1,Team);
                Skin(LX,V*941,3.6,130,3,1,Pearl);
                if(I>=2)for(int Edge:{-1,1})
                    Skin(LX,V*799+Edge*33,3.8,15,80,1,Ceramic,FRotator(0,S*Edge*31,0));
            }
            Skin(S*3500,V*600,3.6,577,8,1,Gold);
            for(int K=0;K<8;++K)
                Skin(S*(3320+K*34),V*564,3.65,11,40,1,Gold,FRotator(0,S*V*31,0));
        }
        // Protected start bays with exits either side of the central blast screen.
        Barrier(S*3170,0,240,1060,540,Team);
        Box(S*3038,0,314,28,263,432,Team,false);
        Pennant(S*3020,0,314,-S,Team,1.06);
        Pennant(S*3305,0,289,S,Team,1.05);
        for (int V : {-1,1})
        {
            Skin(S*3298,V*455,246,16,95,459,Basin);
            Skin(S*3313,V*447,245,17,24,377,Graphite);
            Skin(S*3323,V*447,248,6,8,260,Amber);
            Skin(S*3299,V*282,261,19,196,303,Tile);
            Skin(S*3310,V*282,279,7,173,156,Graphite);
            Skin(S*3316,V*282,279,6,153,141,Team);
            Sign(FVector(S*3321,V*282,282),Face+180,80,S<0 ? TEXT("01") : TEXT("02"));
            Sign(FVector(S*3317,V*282,168),Face+180,28,TEXT("E T E R N U M"));
            Skin(S*3041,V*372,240,23,227,386,Basin);
            Skin(S*3024,V*451,240,16,23,364,Graphite);
            Skin(S*3015,V*451,273,6,7,286,Ice);
            Sign(FVector(S*3022,V*328,270),Face,37,TEXT("NEXUS"));
        }
        Light(S*3650,0,407,960,4,FLinearColor(.83f,.88f,1.f));
        Light(S*3440,0,172,562,2.4f,FLinearColor(1,.5f,.21f));
        for (int V : {-1,1})
        {
            Barrier(S*2980,V*1840,340,950,640,Team);
            const int PierHost=Host;
            Host=Pieces.Num();
            Box(S*3590,V*1840,670,1220,960,60,Steel);
            // Six structural ribs, an amber soffit, and sleeved pipes around
            // the underside of the bridge. Fixtures stay above the sight line.
            Skin(S*3590,V*1840,632,1210,930,19,Graphite);
            for (int K=0; K<6; ++K)
            {
                const double LX=S*(3080+K*201);
                Skin(LX,V*1840,618,182,881,18,Basin);
                Skin(LX,V*1840,602,143,502,29,Steel);
                Skin(LX,V*1840,584,94,408,10,Graphite);
                Skin(LX,V*1840,577,14,327,7,Amber);
                Skin(LX,V*1360,653,180,35,103,Graphite);
                Skin(LX,V*1339,654,165,16,61,Basin);
                Skin(LX,V*1328,653,136,7,9,Amber);
                Skin(LX,V*2312,658,168,49,80,Graphite);
                Skin(LX,V*2340,658,97,8,9,Ice);
                for(int Edge:{-1,1})
                {
                    Skin(LX+93,V*1840+Edge*352,592,19,185,92,Nickel);
                    Skin(LX+88,V*1840+Edge*257,575,22,17,120,Steel,FRotator(0,0,-Edge*43.));
                }
            }
            for(int Edge:{-1,1})for(int K:{-1,1})
                Skin(S*3590,V*1840+Edge*352+K*34,585,51,51,1190,K<0?Steel:Nickel,FRotator(90,0,0),true);
            Light(S*3730,V*1770,536,673,4.5f,FLinearColor(1,.56f,.24f));
            // Armoured diagonal pillars against the outer wall of each hangar bay.
            for(int Edge:{-1,1})
            {
                Skin(S*4107,V*1836+Edge*403,265,109,128,526,Graphite);
                Skin(S*4011,V*1836+Edge*403,499,96,105,303,Steel,FRotator(-S*39,0,0));
                Skin(S*3957,V*1836+Edge*403,478,8,31,197,Amber,FRotator(-S*39,0,0));
                Skin(S*4044,V*1836+Edge*403,217,18,77,362,Basin);
                Skin(S*4031,V*1836+Edge*403,217,8,11,217,Ice);
            }
            Host=PierHost;
            Box(S*4130,V*1900,800,145,560,1600,Basin,false);
            // Chamfered end piers above the protected passage.
            Skin(S*2980,V*1840,1038,302,421,881,Basin);
            Skin(S*2808,V*1840,1038,50,327,767,Steel);
            Pennant(S*2778,V*1840,983,-S,Team,1.52);
            for(int Edge:{-1,1})
            {
                Skin(S*2792,V*1840+Edge*168,995,54,25,751,Graphite);
                Skin(S*2761,V*1840+Edge*168,965,11,5,440,Amber);
                Skin(S*2956,V*1840+Edge*307,823,258,96,445,Steel,FRotator(0,0,-Edge*21.));
            }
            Skin(S*3050,V*1840,1477,702,656,111,Graphite);
            Skin(S*3050,V*1840,1546,646,594,29,Nickel);
            // Side partitions with a recessed control console and a jump-height end cap.
            Barrier(S*1710,V*1280,1050,260,490,Team);
            Barrier(S*990,V*1280,360,260,142,Team);
            Barrier(S*1600,V*780,240,480,245,Team);
            Box(S*1710,V*1130,245,920,24,218,Graphite,false);
            Box(S*1710,V*1114,307,860,10,7,Ice,false);
            Sign(FVector(S*1710,V*1106,219),-V*90,57,TEXT("C O N T R O L"));
            Box(S*1880,V*675,1,2110,15,1,Team,false);
            for (int I=0; I<8; ++I)
                Box(S*(2350+46*I),V*342,1,20,105,1,Gold,false,FRotator(0,S*V*30,0));
            Light(S*2930,V*1640,875,2250,5.5f,FLinearColor(.92f,.95f,1.f));
            Light(S*1040,V*1640,960,2100,6,FLinearColor(.84f,.93f,1.f));
        }
        Ramp(S,0,1280,460,850,600);
        Ramp(S,-2400,1100,420,700,760);
        // Stanchions close the shallow part beneath each slope.
        Box(S*1260,0,80,820,592,160,Steel);
        Box(S*1290,0,69,850,590,138,Steel);
        Box(S*1070,-2400,66,740,754,132,Steel);
        Box(S*1170,-2400,36,860,752,72,Steel);
        Box(S*808,0,198,84,588,396,Steel);
        Box(S*663,-2400,178,74,753,356,Graphite);
        Box(0,S*301,426,1690,6,29,Steel,false);
        Box(S*525,S*251,515,350,96,110,Steel);
        // Low ring around mid with staggered jump steps, preserving a full central crossing.
        Barrier(S*560,-810,366,318,155,Mint);
        Barrier(S*560,-1390,385,515,307,Mint);
        Barrier(S*535,950,395,345,210,Gold);
        Box(S*525,-2700,490,235,150,140,Pearl);
        Host=Pieces.Num();
        Box(S*770,1980,385,310,290,770,Graphite);
        Box(S*770,1980,265,314,294,200,Nickel,false);
        Box(S*770,1980,622,318,298,22,Steel,false);
        for (int V:{-1,1})
        {
            Skin(S*770+V*98,1828,367,92,25,679,Steel);
            Skin(S*770+V*46,1809,406,13,18,380,Amber);
            Skin(S*770+V*139,1980,767,104,281,319,Tile,FRotator(-V*28.,0,0));
            Skin(S*770+V*128,1836,763,14,21,242,Graphite,FRotator(-V*28.,0,0));
            Skin(S*770+V*134,1821,777,7,10,192,Ice,FRotator(-V*28.,0,0));
            Skin(S*770+V*156,1980,425,29,153,486,Basin);
        }
        Skin(S*770,1980,809,318,320,221,Basin);
        Skin(S*770,1980,972,557,422,129,Steel);
        Skin(S*770,1753,976,331,38,71,Graphite);
        Skin(S*770,1732,976,278,10,11,Amber);
        Skin(S*770,2512,991,467,813,129,Basin,FRotator(0,0,-7));
        Skin(S*770,2512,864,232,612,10,Amber);
        // Maintenance passages are reachable from both ends and open toward the reactor.
        Box(S*1710,2610,399,1590,780,78,Steel);
        Barrier(S*1740,2180,845,112,318,Gold);
        Sign(FVector(S*1710,2118,228),-90,54,TEXT("MAINTENANCE"));
        Light(S*1690,2630,290,950,4,FLinearColor(1,.77f,.45f));
        Light(S*2020,0,760,2000,6,FLinearColor::White);
    }
    // Twin outboard pylons frame the open basin. None intrude into the playable lanes.
    Host=0;
    // Circular inset around the reactor at the mouth of maintenance.
    for(int K=0;K<36;++K)
    {
        const FRotator Rot(0,K*10.,0);
        const FVector N=Rot.Vector();
        auto Rim=[&](double Radius,double Width,double Length,double Z,ESurface Tint){
            Skin(Radius*N.X,1990+Radius*N.Y,Z,Width,Length,.95,Tint,Rot);
        };
        Rim(474,86,79,3.4,Graphite);
        Rim(474,72,73,4.5,Steel);
        Rim(452,7,68,5.3,Amber);
        Rim(499,9,17,5.3,Nickel);
        if(K%3==0)Rim(541,26,13,3.5,Ceramic);
    }
    // Pair of cable drums at the bridge supports, clear of the underpass.
    for(int S:{-1,1})for(int V:{-1,1})
    {
        const FRotator Axle(0,0,90);
        Skin(S*812,V*295,186,82,15,276,Basin);
        Skin(S*812,V*308,184,70,70,18,Graphite,Axle,true);
        Skin(S*812,V*319,184,54,54,12,Amber,Axle,true);
        Skin(S*812,V*329,184,45,45,12,Steel,Axle,true);
        for(int E:{-1,1}) Skin(S*812,V*303,184+E*93,9,9,75,Ice);
    }
    for (int S:{-1,1}) for (int V:{-1,1})
    {
        const double U=S*2210., Y=V*3240.;
        Skin(U,Y,570,465,428,1232,Basin);
        Skin(U,V*3013,590,351,56,1015,Steel);
        for(int J:{-1,1})
        {
            Skin(U+J*241,Y,1144,109,380,608,Steel,FRotator(-J*33.,0,0));
            Skin(U+J*241,V*3030,1144,18,71,490,Amber,FRotator(-J*33.,0,0));
            Skin(U+J*161,V*3005,654,61,79,756,Graphite);
            Skin(U+J*162,V*2962,679,7,12,575,Ice);
            Skin(U+J*268,V*3084,281,97,214,602,Tile,FRotator(-J*18.,0,0));
            for (int K=0;K<5;++K)
                Skin(U+J*105,V*2981,348+K*26,76,22,14,Graphite);
        }
        Skin(U,V*2970,774,233,28,427,Night);
        Sign(FVector(U,V*2946,836),-V*90,99,S<0 ? TEXT("01") : TEXT("02"));
        Sign(FVector(U,V*2946,688),-V*90,35,TEXT("SITE 07"));
        Skin(U,Y,1435,1020,590,129,Graphite);
        Skin(U,Y,1517,902,544,44,Nickel);
        Skin(U,V*2949,1417,824,63,13,Amber);
        Skin(S*1160,V*3360,715,1730,364,105,Basin);
        Skin(S*1160,V*3152,724,1706,43,43,Graphite);
        Skin(S*1160,V*3127,724,1147,6,7,Amber);
        for(int J=0;J<8;++J)
            Skin(S*(372+J*219),V*3177,826,23,19,129,Steel,FRotator(S*27.,0,0));
        Skin(S*1160,V*3177,886,1827,27,20,Steel);
        Skin(S*1580,V*3358,525,663,227,96,Steel,FRotator(-S*32.,0,0));
        Skin(S*1612,V*3224,508,439,42,11,Ice,FRotator(-S*32.,0,0));
    }
    // Suspended induction rings silhouette the centre from each lane.
    for (int K=0; K<18; ++K)
    {
        const double Angle = K*20.;
        const FVector Unit = FRotator(0,Angle,0).Vector();
        for (int Ring=0; Ring<3; ++Ring)
        {
            const double R = 425 + Ring*98;
            Box(R*Unit.X,R*Unit.Y,1250+Ring*124,132,R*.356,123,Ring==1?Steel:Graphite,false,FRotator(0,Angle,0));
            Box(R*Unit.X,R*Unit.Y,1186+Ring*124,24,R*.29,9,Ring==1?Amber:Ice,false,FRotator(0,Angle,0));
        }
    }
    for (int I=-4; I<=4; ++I)
    {
        Box(I*120,2910,610,74,80,1220,Graphite);
        Box(I*120,2866,650,13,12,1060,Amber,false);
    }
    Box(0,2846,573,1120,28,261,Steel,false);
    Sign(FVector(0,2826,573),-90,96,TEXT("R E A C T O R"));
    Sign(FVector(0,-2940,471),90,42,TEXT("CATWALK"));
    Sign(FVector(0,-2940,168),90,48,TEXT("LOWER  03"));
    Light(0,0,1020,1760,7,FLinearColor(.52f,1,.91f));
    Light(0,0,310,1050,4,FLinearColor(.43f,.78f,1));
    Light(0,-2350,298,1060,4,FLinearColor(.42f,.89f,1));
    Light(0,-2470,990,1560,5,FLinearColor(.53f,1,.92f));
    Light(0,2375,720,1590,6,FLinearColor(1,.62f,.28f));
    for(auto* Batch:Facings) Batch->RegisterComponent();
}

