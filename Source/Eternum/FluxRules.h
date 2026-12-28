#pragma once

#include "CoreMinimal.h"

// Pure combat rules shared by the server, the reticle and the automation tests.
namespace FluxRules
{
    constexpr float HeadRadius=18.f;

    // Ray entry distance to one sphere. Limit shrinks to the entry on a hit.
    inline bool Intersect(const FVector& Eye, const FVector& Dir, const FVector& Center, float Radius, double& Limit)
    {
        const FVector Offset = Center-Eye;
        const double T = Offset | Dir;
        const double Disc = Radius*Radius - (Offset - Dir*T).SizeSquared();
        if (Disc < 0) return false;
        const double Root = FMath::Sqrt(Disc);
        if (T + Root < 0 || T - Root >= Limit) return false;
        Limit = FMath::Max(0., T-Root);
        return true;
    }

    // One character: a chain of body spheres which shortens with crouching, plus
    // a head sphere. The wider body spheres overlap the lower head, so a ray that
    // crosses the head wins unless it entered the body more than a head radius earlier.
    inline bool TraceBody(const FVector& Eye, const FVector& Ray, const FVector& Center, float Half,
        double& Limit, bool& bHead)
    {
        const float BodyRadius=FMath::Min(31.f,Half*.48f);
        double Body=Limit, Head=Limit;
        bool bBodyHit=false;
        for (int32 i=0;i<=4;++i)
        {
            const double Z=FMath::Lerp(-Half+BodyRadius,Half-BodyRadius-28.f,i*.25f);
            bBodyHit|=Intersect(Eye,Ray,Center+FVector(0,0,Z),BodyRadius,Body);
        }
        const bool bHeadHit=Intersect(Eye,Ray,Center+FVector(0,0,Half-25),HeadRadius,Head);
        if (!bBodyHit && !bHeadHit) return false;
        bHead=bHeadHit && (!bBodyHit || Head<=Body+HeadRadius);
        Limit=bHead ? Head : Body;
        return true;
    }

    struct FDamageResult
    {
        float Shield, Health, Dealt;
        bool bShieldBroke, bKilled;
    };
    // Shields absorb first and overflow reaches health. A headshot on a target
    // which already has no shield deals at least HeadLethal.
    inline FDamageResult ResolveDamage(float Shield, float Health, float Damage, bool bHead, float HeadLethal)
    {
        if (bHead && Shield<=0) Damage=FMath::Max(HeadLethal,Damage);
        const float Absorb=FMath::Clamp(Damage,0.f,FMath::Max(0.f,Shield));
        FDamageResult R;
        R.Shield=Shield-Absorb;
        R.Health=Health-(Damage-Absorb);
        R.Dealt=Damage;
        R.bShieldBroke=Absorb>0 && R.Shield<=0;
        R.bKilled=R.Health<=0;
        return R;
    }

    // Value already above Max (overshield) is left alone.
    inline float Regen(float Value, float Max, float Rate, float Dt, float SinceHurt, float Delay, bool bBlocked)
    {
        if (bBlocked || SinceHurt<=Delay || Value>=Max) return Value;
        return FMath::Min(Max,Value+Dt*Rate);
    }

    // Rounds moved from reserve to magazine when a reload completes.
    inline int32 ReloadCount(int32 Ammo, int32 Capacity, int32 Reserve)
    {
        return FMath::Clamp(Capacity-Ammo,0,FMath::Max(0,Reserve));
    }

    // Rounds taken from a dropped weapon into a carried one. Never creates or destroys ammo.
    inline int32 TransferAmmo(int32& Carried, int32 Max, int32& Source)
    {
        const int32 Moved=FMath::Clamp(Max-Carried,0,FMath::Max(0,Source));
        Carried+=Moved;
        Source-=Moved;
        return Moved;
    }

    // Server time at which the next round may leave the weapon.
    inline float NextShot(float Now, float Due, float Cycle, int32 Burst, int32 BurstLeft,
        float BurstGap, float BurstStart, bool bAuto, bool bFirst)
    {
        if (Burst>1) return BurstLeft ? Now+BurstGap : FMath::Max(Now+BurstGap,BurstStart+Cycle);
        // Held automatics keep their average cadence across uneven frame times.
        if (bAuto && !bFirst) return FMath::Max(Now+.75f*Cycle,Due+Cycle);
        return Now+Cycle;
    }

    // Deterministic cone offset in radians: no random stream to disagree about.
    inline FVector Spread(const FVector& Aim, float Degrees, int32 Shot)
    {
        if (Degrees<=0) return Aim;
        const FRotationMatrix Basis(Aim.Rotation());
        const float Theta=Shot*2.399963f;
        const float Radius=FMath::Tan(FMath::DegreesToRadians(Degrees))*FMath::Sqrt(FMath::Frac(Shot*.618034f));
        return (Aim+Radius*(Basis.GetUnitAxis(EAxis::Y)*FMath::Cos(Theta)+Basis.GetUnitAxis(EAxis::Z)*FMath::Sin(Theta))).GetSafeNormal();
    }
}
