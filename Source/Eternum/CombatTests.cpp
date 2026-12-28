#include "FluxRules.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

// The rules the server runs, tested without a world.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEternumFiring, "Eternum.Combat.Firing",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FEternumFiring::RunTest(const FString& Parameters)
{
    using FluxRules::NextShot;
    TestEqual(TEXT("Semi waits a full cycle"),NextShot(10,10,.25f,1,0,.064f,10,false,true),10.25f,.001f);
    TestEqual(TEXT("Burst round spacing"),NextShot(10,10,.405f,3,2,.064f,10,false,true),10.064f,.001f);
    TestEqual(TEXT("Burst recovery from first round"),NextShot(10.128f,10.128f,.405f,3,0,.064f,10,false,false),10.405f,.001f);
    TestEqual(TEXT("Automatic keeps cadence"),NextShot(10.09f,10.081f,.081f,1,0,.064f,10,true,false),10.162f,.001f);
    TestTrue(TEXT("Late frame cannot bank shots"),NextShot(11,10,.081f,1,0,.064f,10,true,false)>=11+.75f*.081f-.001f);
    const FVector Aim=FVector::ForwardVector;
    TestTrue(TEXT("No spread leaves aim alone"),FluxRules::Spread(Aim,0,3).Equals(Aim));
    for (int32 Shot=1;Shot<64;++Shot)
        TestTrue(TEXT("Spread stays inside its cone"),
            (FluxRules::Spread(Aim,2,Shot)|Aim)>=FMath::Cos(FMath::DegreesToRadians(2.001f)));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEternumReload, "Eternum.Combat.Reload",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FEternumReload::RunTest(const FString& Parameters)
{
    TestEqual(TEXT("Fills the magazine"),FluxRules::ReloadCount(9,36,108),27);
    TestEqual(TEXT("Limited by reserve"),FluxRules::ReloadCount(0,36,5),5);
    TestEqual(TEXT("Full magazine"),FluxRules::ReloadCount(36,36,108),0);
    TestEqual(TEXT("Empty reserve"),FluxRules::ReloadCount(3,36,0),0);
    int32 Carried=100, Dropped=30;
    TestEqual(TEXT("Takes only what fits"),FluxRules::TransferAmmo(Carried,108,Dropped),8);
    TestEqual(TEXT("Ammo conserved"),Carried+Dropped,130);
    TestEqual(TEXT("Full weapon takes nothing"),FluxRules::TransferAmmo(Carried,108,Dropped),0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEternumDamage, "Eternum.Combat.Damage",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FEternumDamage::RunTest(const FString& Parameters)
{
    auto R=FluxRules::ResolveDamage(100,100,37.5f,false,100);
    TestTrue(TEXT("Shields absorb first"),R.Shield==62.5f && R.Health==100 && !R.bShieldBroke);
    R=FluxRules::ResolveDamage(100,100,130,false,100);
    TestTrue(TEXT("Overflow reaches health"),R.Shield==0 && R.Health==70 && R.bShieldBroke && !R.bKilled);
    R=FluxRules::ResolveDamage(10,100,12.5f,true,100);
    TestTrue(TEXT("Shielded headshot has no bonus"),R.Health==97.5f && R.bShieldBroke && !R.bKilled);
    R=FluxRules::ResolveDamage(0,100,12.5f,true,100);
    TestTrue(TEXT("Unshielded headshot kills"),R.bKilled && !R.bShieldBroke);
    R=FluxRules::ResolveDamage(0,100,12.5f,false,100);
    TestTrue(TEXT("Unshielded body shot"),R.Health==87.5f && !R.bKilled);

    const FVector Center(500,0,0), Ray=FVector::ForwardVector;
    auto Trace=[&](float Height,double Limit,bool& bHead)
    { return FluxRules::TraceBody(FVector(0,0,Height),Ray,Center,95,Limit,bHead); };
    bool bHead=false;
    TestTrue(TEXT("Head centre"),Trace(70,1000,bHead) && bHead);
    TestTrue(TEXT("Lower head is not shadowed by the body"),Trace(62,1000,bHead) && bHead);
    TestTrue(TEXT("Chin edge counts as body"),Trace(53,1000,bHead) && !bHead);
    TestTrue(TEXT("Torso"),Trace(15,1000,bHead) && !bHead);
    TestFalse(TEXT("Cover in front"),Trace(70,400,bHead));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEternumShieldRegen, "Eternum.Combat.ShieldRegen",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FEternumShieldRegen::RunTest(const FString& Parameters)
{
    using FluxRules::Regen;
    TestEqual(TEXT("Waits for the delay"),Regen(50,100,40,.5f,3,4,false),50.f);
    TestEqual(TEXT("Recharges after it"),Regen(50,100,40,.5f,4.5f,4,false),70.f);
    TestEqual(TEXT("Blocked while sprinting"),Regen(50,100,40,.5f,9,4,true),50.f);
    TestEqual(TEXT("Capped"),Regen(90,100,40,1,9,4,false),100.f);
    TestEqual(TEXT("Overshield preserved"),Regen(200,100,40,1,9,4,false),200.f);
    return true;
}
#endif
