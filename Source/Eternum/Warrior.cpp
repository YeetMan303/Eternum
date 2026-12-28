#include "Slayer.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace WarriorRig {
constexpr int32 HelmetIndex=1;
constexpr int32 Count=27;
TArray<FTransform> BindPose(const FReferenceSkeleton& Ref)
{
    TArray<FTransform> Pose=Ref.GetRefBonePose();
    for(int32 I=1;I<Pose.Num();++I)Pose[I]*=Pose[Ref.GetParentIndex(I)];
    return Pose;
}
}

bool AVanguard::AssembleWarrior()
{
    if(GetNetMode()==NM_DedicatedServer)return false;
    auto* Driver=GetMesh();
    if(!Warrior){
        TArray<USkeletalMesh*> Parts;
        for(int32 I=0;I<WarriorRig::Count;I++){
            const FString Path=FString::Printf(TEXT("/Game/Characters/ArmoredWarrior/armored_warrior_3d_model__1_/SkeletalMeshes/tripo_part_%d.tripo_part_%d"),I,I);
            auto* Asset=LoadObject<USkeletalMesh>(nullptr,*Path);
            if(!Asset)return false;
            Parts.Add(Asset);
        }
        const auto& Src=Driver->GetSkeletalMeshAsset()->GetRefSkeleton();
        const auto& Dst=Parts[0]->GetRefSkeleton();
        const auto A=WarriorRig::BindPose(Src), B=WarriorRig::BindPose(Dst);
        auto Position=[](const auto& Ref,const auto& Pose,FName Name){
            return Pose[Ref.FindBoneIndex(Name)].GetLocation();
        };
        for(FName Name:{FName("head"),FName("foot_l"),FName("foot_r")})
            if(Src.FindBoneIndex(Name)<0||Dst.FindBoneIndex(Name)<0)return false;
        auto Span=[&](FName One,FName Two,bool Source){
            return Source?Position(Src,A,One)-Position(Src,A,Two):Position(Dst,B,One)-Position(Dst,B,Two);
        };
        WarriorScale=Span("head","foot_l",true).Size()/Span("head","foot_l",false).Size();
        const FQuat Facing=FQuat::FindBetweenNormals(Span("foot_r","foot_l",false).GetSafeNormal2D(),Span("foot_r","foot_l",true).GetSafeNormal2D());
        DriverIndices.Reset(); BindCorrections.Reset(); WarriorBindScales.Reset();
        for(int32 I=0;I<B.Num();++I){
            const FName Name=Dst.GetBoneName(I);
            const int32 J=Src.FindBoneIndex(Name);
            DriverIndices.Add(J); WarriorBindScales.Add(B[I].GetScale3D()*WarriorScale);
            if(J<0){BindCorrections.Add(FQuat::Identity);continue;}
            // Align the A-pose limb axes before applying Manny's animation delta.
            FQuat Align=Facing;
            const FString Bone=Name.ToString();
            for(const auto& Pair:{TPair<FString,FString>("upperarm","lowerarm"),{"lowerarm","hand"},{"hand","middle_01"},{"thigh","calf"},{"calf","foot"}}){
                if(!Bone.StartsWith(Pair.Key+TEXT("_")))continue;
                const FName Base(*(Pair.Key+Bone.Right(2))), Tip(*(Pair.Value+Bone.Right(2)));
                if(Dst.FindBoneIndex(Base)<0||Dst.FindBoneIndex(Tip)<0||Src.FindBoneIndex(Base)<0||Src.FindBoneIndex(Tip)<0)continue;
                Align=FQuat::FindBetweenNormals(Facing.RotateVector(Span(Tip,Base,false).GetSafeNormal()),Span(Tip,Base,true).GetSafeNormal())*Facing;
                break;
            }
            BindCorrections.Add(A[J].GetRotation().Inverse()*Align*B[I].GetRotation());
        }
        Driver->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
        Driver->SetVisibility(false,false);
        for(int32 I=0;I<Parts.Num();++I){
            USkinnedMeshComponent* Piece;
            if(I==0){
                Warrior=NewObject<UPoseableMeshComponent>(this);
                Piece=Warrior;
                WarriorPieces.Add(nullptr);
            }else{
                auto* Child=NewObject<USkeletalMeshComponent>(this);
                WarriorPieces.Add(Child);
                Piece=Child;
            }
            Piece->SetupAttachment(Driver);
            Piece->SetSkinnedAssetAndUpdate(Parts[I]);
            Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Piece->SetGenerateOverlapEvents(false);
            Piece->SetCanEverAffectNavigation(false);
            Piece->SetOwnerNoSee(true);
            Piece->bUseAttachParentBound=true;
            Piece->RegisterComponent();
            if(I)Piece->SetLeaderPoseComponent(Warrior);
        }
        Driver->RegisterOnBoneTransformsFinalizedDelegate(FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateUObject(this,&AVanguard::UpdateWarrior));
        UpdateWarrior();
    }
    // The supplied albedo has baked red panels. Keep its normals and packed
    // roughness/metallic channels and remap only the red pixels for blue.
    const bool Blue=Painted>=16;
    if(WarriorBlue!=int32(Blue)){
        auto* Base=Blue?LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Characters/ArmoredWarrior/M_Warrior.M_Warrior")):nullptr;
        for(int32 I=0;I<WarriorPieces.Num();++I){
            USkinnedMeshComponent* Part=I?static_cast<USkinnedMeshComponent*>(WarriorPieces[I].Get()):Warrior.Get();
            Part->SetMaterial(0,nullptr);
            auto* Original=Part->GetMaterial(0);
            if(!Original||!Base)continue;
            auto* Tint=UMaterialInstanceDynamic::Create(Base,this);
            for(FName Key:{FName("BaseColorTexture"),FName("NormalTexture"),FName("MetallicRoughnessTexture")}){
                UTexture* Map=nullptr;
                if(Original->GetTextureParameterValue(FHashedMaterialParameterInfo(Key),Map)&&Map)
                    Tint->SetTextureParameterValue(Key,Map);
            }
            Part->SetMaterial(0,Tint);
        }
        WarriorBlue=int32(Blue);
    }
    WarriorPieces[WarriorRig::HelmetIndex]->SetVisibility(HeadStyle==0);
    return true;
}

void AVanguard::UpdateWarrior()
{
    if(!IsValid(Warrior)||!Warrior->IsRegistered())return;
    const auto& Pose=GetMesh()->GetComponentSpaceTransforms();
    auto& Output=Warrior->BoneSpaceTransforms;
    if(Output.Num()!=DriverIndices.Num()||Pose.IsEmpty())return;
    const auto& Ref=Warrior->GetSkinnedAsset()->GetRefSkeleton();
    // Construct component transforms first, then undo parents in reverse order.
    for(int32 I=0;I<Output.Num();++I){
        const int32 J=DriverIndices[I];
        if(Pose.IsValidIndex(J)){
            Output[I]=FTransform(Pose[J].GetRotation()*BindCorrections[I],Pose[J].GetLocation(),WarriorBindScales[I]);
        }else{
            Output[I]=Ref.GetRefBonePose()[I];
            if(I)Output[I]*=Output[Ref.GetParentIndex(I)];
        }
    }
    for(int32 I=Output.Num()-1;I>0;--I)
        Output[I]=Output[I].GetRelativeTransform(Output[Ref.GetParentIndex(I)]);
    Warrior->RefreshBoneTransforms();
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Animation/AnimSequence.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWarriorAnimationTest,"Eternum.Character.WarriorAnimation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FWarriorAnimationTest::RunTest(const FString& Parameters)
{
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    AVanguard* Unit=World->SpawnActor<AVanguard>();
    if(TestNotNull(TEXT("Pawn"),Unit)){
        Unit->Paint(0);
        if(TestNotNull(TEXT("Warrior torso"),Unit->Warrior.Get())&&TestEqual(TEXT("Complete suit"),Unit->WarriorPieces.Num(),27)){
            auto* Driver=Unit->GetMesh();
            auto* Suit=Unit->Warrior.Get();
            auto* Head=Unit->WarriorPieces[1].Get();
            AddInfo(FString::Printf(TEXT("Warrior scale %.3f, helmet bounds %s, root scale %s"),Unit->WarriorScale,
                *Head->GetSkeletalMeshAsset()->GetBounds().Origin.ToString(),*Suit->GetSkinnedAsset()->GetRefSkeleton().GetRefBonePose()[0].GetScale3D().ToString()));
            TestTrue(TEXT("Default helmet"),Head->IsVisible()&&!Unit->Helmet->IsVisible());
            Unit->HeadStyle=1;Unit->ApplyArmor();
            TestTrue(TEXT("Replacement helmet"),!Head->IsVisible()&&Unit->Helmet->IsVisible()&&Unit->Warrior==Suit);
            Unit->HeadStyle=0;Unit->Paint(1);
            TestTrue(TEXT("Restore default"),Head->IsVisible()&&!Unit->Helmet->IsVisible());
            int32 Samples=0;
            for(int32 I=0;I<Unit->Clips.Num();++I){
                if(I%13==12)continue; // weapon-only tracks
                auto* Clip=Unit->Clips[I].Get();
                if(!TestNotNull(TEXT("Character clip"),Clip))continue;
                Driver->PlayAnimation(Clip,false);
                FVector First;
                for(float T:{.1f,.6f}){
                    Driver->SetPosition(T*Clip->GetPlayLength(),false);
                    Driver->TickAnimation(0,false);
                    Driver->RefreshBoneTransforms();
                    for(FName Name:{FName("head"),FName("hand_r"),FName("hand_l"),FName("foot_l"),FName("foot_r")}){
                        TestTrue(Clip->GetName()+Name.ToString(),Suit->GetSocketLocation(Name).Equals(Driver->GetSocketLocation(Name),.1));
                    }
                    const FVector Point=Suit->GetSocketLocation("hand_r");
                    if(T<.5f)First=Point;
                    else TestFalse(Clip->GetName()+TEXT(" hand motion"),First.Equals(Point,.0001));
                    Samples++;
                }
            }
            TestEqual(TEXT("Two samples per body clip"),Samples,74);
        }
    }
    GEngine->DestroyWorldContext(World);
    World->DestroyWorld(false);
    return true;
}
#endif
