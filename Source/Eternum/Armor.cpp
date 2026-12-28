#include "Slayer.h"
#include "Appearance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

// All armor meshes are authored facing +X in centimetres. Recover the pose
// of each socket in the mannequin's bind frame, independent of the current clip.
void AVanguard::ApplyArmor()
{
    auto* Body=GetMesh();
    if (!Body || !Body->GetSkeletalMeshAsset() || !Alloy || !Helmet) return;
    const FReferenceSkeleton& Skeleton=Body->GetSkeletalMeshAsset()->GetRefSkeleton();
    auto Bind=[&](FName Bone){
        FTransform Result=FTransform::Identity;
        for(int32 Id=Skeleton.FindBoneIndex(Bone);Id!=INDEX_NONE;Id=Skeleton.GetParentIndex(Id))
            Result*=Skeleton.GetRefBonePose()[Id];
        return Result;
    };
    auto Geometry=[](const TCHAR* Name){
        const FString Path=FString::Printf(TEXT("/Game/Forge/SM_%s.SM_%s"),Name,Name);
        return LoadObject<UStaticMesh>(nullptr,*Path);
    };
    static const FLinearColor Tints[]={
        {.02f,.82f,1.f},{1.f,.38f,.025f},{.84f,.94f,1.f},
        {.54f,.09f,1.f},{.38f,1.f,.055f},{1.f,.025f,.04f}};
    const FLinearColor Accent=Tints[FMath::Clamp(AccentStyle,0,5)];
    const FLinearColor Colors[]={
        Painted>=16?FLinearColor(.024f,.095f,.54f):FLinearColor(.64f,.025f,.014f),
        {.009f,.016f,.026f},{.95f,.31f,.035f},Accent,{.093f,.13f,.18f}};
    UMaterialInstanceDynamic* FinishesLocal[5]={};
    for(int32 i=0;i<5;i++){
        auto* M=UMaterialInstanceDynamic::Create(Alloy,this);
        if(!M)return;
        M->SetVectorParameterValue(TEXT("Color"),Colors[i]);
        M->SetScalarParameterValue(TEXT("Glow"),i==3?1.85f:i==2?.4f:.055f);
        M->SetScalarParameterValue(TEXT("Wear"),i==2?.04f:.2f);
        M->SetScalarParameterValue(TEXT("Gloss"),i==2?.9f:i==1?.18f:.58f);
        FinishesLocal[i]=M;
    }
    auto Skin=[&](UStaticMeshComponent* Part,UStaticMesh* Asset){
        if(!Asset)return;
        Part->SetStaticMesh(Asset);
        const auto Slots=Part->GetMaterialSlotNames();
        for(int32 i=0;i<Slots.Num();i++){
            const FString Slot=Slots[i].ToString();
            const int32 Index=Slot.StartsWith(TEXT("A_"))?0:Slot.StartsWith(TEXT("B_"))?1:
                Slot.StartsWith(TEXT("C_"))?2:Slot.StartsWith(TEXT("D_"))?3:4;
            Part->SetMaterial(i,FinishesLocal[Index]);
        }
    };
    const bool Imported=AssembleWarrior();
    if(Imported){
        auto* KneeTint=UMaterialInstanceDynamic::Create(Alloy,this);
        KneeTint->SetVectorParameterValue(TEXT("Color"),Accent*.48f);
        KneeTint->SetScalarParameterValue(TEXT("Glow"),.08f);
        for(int32 I:{21,22})WarriorPieces[I]->SetMaterial(0,KneeTint);
    }
    Helmet->SetVisibility(!Imported || HeadStyle!=0);
    if(!Imported)Body->HideBoneByName(TEXT("head"),PBO_None); Helmet->SetUsingAbsoluteScale(true); Helmet->SetWorldScale3D(FVector(1));
    if(!Imported || HeadStyle!=0)Skin(Helmet,Geometry(HeadStyle?UTF8_TO_TCHAR(EternumAppearance::OptionId(EternumAppearance::Helmet,HeadStyle)):TEXT("Sentinel")));
    auto NewPlate=[this](bool View){
        auto* C=NewObject<UStaticMeshComponent>(this);
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->SetGenerateOverlapEvents(false);
        C->SetCanEverAffectNavigation(false);
        C->SetCastShadow(!View);
        C->SetOwnerNoSee(!View);
        C->SetOnlyOwnerSee(View);
        if(View)C->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
        return C;
    };
    while(ArmorParts.Num()<10)ArmorParts.Add(NewPlate(false));
    if(!WristMark)WristMark=NewPlate(true);
    const FRotator Facing(0,90,0);
    auto Fit=[&](UStaticMeshComponent* C,UStaticMesh* Asset,FName Bone,FVector Center,
                 FRotator Rotation,float Scale=1.f){
        auto* Parent=C==WristMark.Get()?Arms.Get():Body;
        if(C->GetAttachParent()!=Parent || C->GetAttachSocketName()!=Bone)
            C->AttachToComponent(Parent,FAttachmentTransformRules::KeepRelativeTransform,Bone);
        const FTransform FitPose(Rotation,Center,FVector(Scale));
        C->SetRelativeTransform(FitPose.GetRelativeTransform(Bind(Bone)));
        Skin(C,Asset);
        if(!C->IsRegistered())C->RegisterComponent();
    };
    auto Mount=[&](UStaticMeshComponent* C,FName Bone,FVector Center,FRotator Rotation,float Scale=1.f){
        auto* Parent=C==WristMark.Get()?Arms.Get():Body;
        if(C->GetAttachParent()!=Parent || C->GetAttachSocketName()!=Bone)
            C->AttachToComponent(Parent,FAttachmentTransformRules::KeepRelativeTransform,Bone);
        const FTransform FitPose(Rotation,Center,FVector(Scale));
        C->SetRelativeTransform(FitPose.GetRelativeTransform(Bind(Bone)));
        if(!C->IsRegistered())C->RegisterComponent();
    };
    const FVector Chest=Bind(TEXT("spine_05")).GetLocation()-FVector(0,0,4);
    if(!Imported){
    Fit(ArmorParts[0],Geometry(TEXT("CarbineVest")),TEXT("spine_05"),Chest,Facing);
    auto* Shoulder=Geometry(ArmorStyle==3?TEXT("HeliosShoulder"):TEXT("CarbinePauldron"));
    auto* Knee=Geometry(ArmorStyle==3?TEXT("HeliosKnee"):TEXT("CarbineKnee"));
    for(int32 i=0;i<2;i++){
        const FName Arm=i?TEXT("upperarm_r"):TEXT("upperarm_l");
        const FName Leg=i?TEXT("calf_r"):TEXT("calf_l");
        const FVector Elbow=Bind(i?TEXT("lowerarm_r"):TEXT("lowerarm_l")).GetLocation();
        const FVector Cap=FMath::Lerp(Bind(Arm).GetLocation(),Elbow,.14);
        Fit(ArmorParts[1+i],Shoulder,Arm,Cap,Facing);
        Fit(ArmorParts[3+i],Knee,Leg,Bind(Leg).GetLocation(),Facing,.89f);
        const FName Lower=i?TEXT("lowerarm_r"):TEXT("lowerarm_l");
        const FVector K=Bind(Leg).GetLocation(), Foot=Bind(i?TEXT("foot_r"):TEXT("foot_l")).GetLocation(), WristPoint=Bind(i?TEXT("hand_r"):TEXT("hand_l")).GetLocation();
        auto Frame=[](FVector Axis){return FRotationMatrix::MakeFromZX(Axis.GetSafeNormal(), FVector(0,1,0)).Rotator();};
        Fit(ArmorParts[6+i],Geometry(TEXT("Greave")),Leg,FMath::Lerp(K,Foot,.54),Frame(K-Foot),float((K-Foot).Size()/44.));
        Fit(ArmorParts[8+i],Geometry(TEXT("Gauntlet")),Lower,FMath::Lerp(Elbow,WristPoint,.51),Frame(Elbow-WristPoint),float((Elbow-WristPoint).Size()/26.));
    }
    }
    const bool Wrist=BadgeLocation==2;
    // Extra world components participate in the armory's visibility pass.
    // Reuse only as many pixel strips as the most complex previous mask needed.
    for(int32 i=10;i<ArmorParts.Num();++i)ArmorParts[i]->SetVisibility(false);
    for(const auto& Pixel:WristPixels)Pixel->SetVisibility(false);
    ArmorParts[5]->SetVisibility(BadgeStyle>0);
    WristMark->SetVisibility(BadgeStyle>0 && Wrist);
    if(BadgeStyle<=0)return;
    const FVector Hand=Bind(TEXT("hand_l")).GetLocation();
    const FVector Elbow=Bind(TEXT("lowerarm_l")).GetLocation();
    const FVector WristCenter=FMath::Lerp(Hand,Elbow,.25)+FVector(0,4.75,0);
    const FRotator WristPose=FRotationMatrix::MakeFromZX((Elbow-Hand).GetSafeNormal(),FVector(0,1,0)).Rotator();
    if(!EternumAppearance::HasBaseMesh(EternumAppearance::Emblem,BadgeStyle)){
        // Custom has no Forge base mesh. Clear prior geometry, retain a correctly
        // attached mount, then render only the pixel stamp below.
        ArmorParts[5]->SetStaticMesh(nullptr);WristMark->SetStaticMesh(nullptr);
        if(Wrist){
            Mount(ArmorParts[5],TEXT("lowerarm_l"),FMath::Lerp(Hand,Elbow,.31)+WristPose.Vector()*7.25,WristPose,.80f);
            Mount(WristMark,TEXT("lowerarm_l"),WristCenter,FRotator(0,90,42),.87f);
        }else{
            const double Side=BadgeLocation==1?1.:-1.;
            Mount(ArmorParts[5],TEXT("spine_05"),Chest+FVector(Side*8.4,15.95,-1.45),FRotator(0,90+Side*14,0),.87f);
        }
    }else{
        auto* Badge=Geometry(UTF8_TO_TCHAR(EternumAppearance::OptionId(EternumAppearance::Emblem,BadgeStyle)));
        if(Wrist){
            Fit(ArmorParts[5],Badge,TEXT("lowerarm_l"),FMath::Lerp(Hand,Elbow,.31)+WristPose.Vector()*7.25,WristPose,.80f);
            Fit(WristMark,Badge,TEXT("lowerarm_l"),WristCenter,FRotator(0,90,42),.87f);
        }else{
            const double Side=BadgeLocation==1?1.:-1.;
            Fit(ArmorParts[5],Badge,TEXT("spine_05"),Chest+FVector(Side*8.4,15.95,-1.45),
                FRotator(0,90+Side*14,0),.87f);
        }
        return;
    }
    auto* Cube=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
    if(!Cube)return;
    auto Stamp=[&](UStaticMeshComponent* Mount,bool View){
        auto& Pool=View?WristPixels:ArmorParts;
        int32 Next=View?0:10;
        auto Strip=[&](FVector Location,FVector Dimensions,int32 Finish){
            if(Next==Pool.Num())Pool.Add(NewPlate(View));
            auto* Part=Pool[Next++].Get();
            if(Part->GetAttachParent()!=Mount)
                Part->AttachToComponent(Mount,FAttachmentTransformRules::KeepRelativeTransform);
            Part->SetCastShadow(false);
            Part->SetStaticMesh(Cube);
            Part->SetMaterial(0,FinishesLocal[Finish]);
            Part->SetRelativeTransform(FTransform(FQuat::Identity,Location,Dimensions*.01));
            Part->SetVisibility(true);
            if(!Part->IsRegistered())Part->RegisterComponent();
        };
        Strip(FVector(.72,0,0),FVector(.38,6.52,5.73),1);
        // Local +X faces the observer, so the leftmost column has positive Y.
        for(int32 Row=0;Row<5;++Row){
            const uint32 Bits=(uint32(Brand)>>(5*Row))&31u;
            int32 Col=0;
            while(Col<5){
                if(!(Bits&(1u<<Col))){++Col;continue;}
                const int32 Start=Col++;
                while(Col<5 && (Bits&(1u<<Col)))++Col;
                Strip(FVector(.962,2.5-.5*(Start+Col),2-Row),FVector(.135,Col-Start-.035,.965),3);
            }
        }
    };
    Stamp(ArmorParts[5],false);
    if(Wrist)Stamp(WristMark,true);
}

