#include "ReedWyrm.h"

#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Pawn.h"
#include "Misc/App.h"
#include "Net/UnrealNetwork.h"
#include "ReedPlayer.h"
#include "ReedShapes.h"

namespace
{
FVector ApproachPoint(const FVector& Start, const FVector& End, double Arc, double Time)
{
    const double Progress = FMath::SmoothStep(0., 1., Time);
    FVector Point = FMath::Lerp(Start, End, Progress);
    Point.Z += 4.0 * Arc * Progress * (1.0 - Progress);
    return Point;
}

bool HasClearApproach(const UWorld* World, const FVector& Start, const FVector& End, double Arc)
{
    // Sample the body along the arc once. Reedwake's solid terrain is stationary.
    const FVector Chest(0, 0, 60);
    const FCollisionObjectQueryParams Terrain(ECC_WorldStatic);
    const FCollisionShape Body = FCollisionShape::MakeSphere(35.f);
    FVector From = Start + Chest;
    for (int32 Step = 1; Step <= 24; ++Step)
    {
        const FVector To = ApproachPoint(Start, End, Arc, Step / 24.0) + Chest;
        if (World->SweepTestByObjectType(From, To, FQuat::Identity, Terrain, Body)) return false;
        From = To;
    }
    return true;
}
}

AReedWyrm::AReedWyrm()
{
    bReplicates = true;
    SetReplicateMovement(true);
    PrimaryActorTick.bCanEverTick = true;

    Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    SetRootComponent(Root);

    BodyPivot = CreateDefaultSubobject<USceneComponent>(TEXT("BodyPivot"));
    BodyPivot->SetupAttachment(Root);

    NeckPivot = CreateDefaultSubobject<USceneComponent>(TEXT("NeckPivot"));
    NeckPivot->SetupAttachment(BodyPivot);
    NeckPivot->SetRelativeLocation(FVector(44.0, 0.0, 28.0));

    JawPivot = CreateDefaultSubobject<USceneComponent>(TEXT("JawPivot"));
    JawPivot->SetupAttachment(NeckPivot);
    JawPivot->SetRelativeLocation(FVector(52.0, 0.0, 44.0));

    ForeLegsPivot = CreateDefaultSubobject<USceneComponent>(TEXT("ForeLegsPivot"));
    ForeLegsPivot->SetupAttachment(BodyPivot);
    ForeLegsPivot->SetRelativeLocation(FVector(24.0, 0.0, 14.0));

    HindLegsPivot = CreateDefaultSubobject<USceneComponent>(TEXT("HindLegsPivot"));
    HindLegsPivot->SetupAttachment(BodyPivot);
    HindLegsPivot->SetRelativeLocation(FVector(-40.0, 0.0, 14.0));

    LeftWing = CreateDefaultSubobject<USceneComponent>(TEXT("LeftWing"));
    LeftWing->SetupAttachment(BodyPivot);
    LeftWing->SetRelativeLocation(FVector(28.0, -24.0, 24.0));

    LeftOuterWing = CreateDefaultSubobject<USceneComponent>(TEXT("LeftOuterWing"));
    LeftOuterWing->SetupAttachment(LeftWing);
    LeftOuterWing->SetRelativeLocation(FVector(12.0, -86.0, 4.0));

    RightWing = CreateDefaultSubobject<USceneComponent>(TEXT("RightWing"));
    RightWing->SetupAttachment(BodyPivot);
    RightWing->SetRelativeLocation(FVector(28.0, 24.0, 24.0));

    RightOuterWing = CreateDefaultSubobject<USceneComponent>(TEXT("RightOuterWing"));
    RightOuterWing->SetupAttachment(RightWing);
    RightOuterWing->SetRelativeLocation(FVector(12.0, 86.0, 4.0));
}

void AReedWyrm::ComputeDashQuirk(
    EReedDashQuirk Quirk,
    float DashTimer,
    FVector& OutLocalOffset,
    FQuat& OutQuirkQuat)
{
    if (DashTimer <= 0.f)
    {
        OutLocalOffset = FVector::ZeroVector;
        OutQuirkQuat = FQuat::Identity;
        return;
    }

    const float Alpha = 1.f - FMath::Clamp(DashTimer / DashQuirkDuration, 0.f, 1.f);
    const float Smooth = FMath::SmoothStep(0.f, 1.f, Alpha);
    const float Theta = 2.f * PI * Smooth;
    if (Quirk == EReedDashQuirk::AeroBarrelRoll)
    {
        // 1G helical aerobatic barrel roll around an overhead cylinder (R = 60 cm).
        constexpr float Radius = 60.f;
        OutLocalOffset = FVector(0.f, Radius * FMath::Sin(Theta), Radius * (1.f - FMath::Cos(Theta)));
        OutQuirkQuat = FRotator(16.f * FMath::Sin(Theta), 0.f, -360.f * Smooth).Quaternion();
    }
    else
    {
        // Tight in-place aileron corkscrew roll.
        OutLocalOffset = FVector::ZeroVector;
        OutQuirkQuat = FRotator(0.f, 0.f, 360.f * Smooth).Quaternion();
    }
}

FReedWyrmProfile AReedWyrm::GetProfile() const
{
    FReedWyrmProfile Profile;
    if (Slot == 2)
    {
        Profile.Name = TEXT("Brine");
        Profile.TraitName = TEXT("Thermal-Reader");
        Profile.TraitDesc = TEXT("Stronger thermal lift & quicker vigor");
        Profile.QuirkName = TEXT("Snap Aileron Roll");
        Profile.QuirkDesc = TEXT("Tight 360\u00b0 corkscrew roll on Shift surge");
        Profile.DashQuirk = EReedDashQuirk::BarrelRoll;
        Profile.SpeedStat = 7;
        Profile.LiftStat = 9;
        Profile.AgilityStat = 7;
        Profile.VigorStat = 9;
    }
    else
    {
        Profile.Name = TEXT("Sora");
        Profile.TraitName = TEXT("Gust-Chaser");
        Profile.TraitDesc = TEXT("Faster dives & sharper turns");
        Profile.QuirkName = TEXT("Aero Barrel Roll");
        Profile.QuirkDesc = TEXT("Sweeping 360\u00b0 helical barrel roll on Shift surge");
        Profile.DashQuirk = EReedDashQuirk::AeroBarrelRoll;
        Profile.SpeedStat = 9;
        Profile.LiftStat = 7;
        Profile.AgilityStat = 8;
        Profile.VigorStat = 8;
    }
    return Profile;
}

void AReedWyrm::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AReedWyrm, Slot);
    DOREPLIFETIME(AReedWyrm, Approach);
}

void AReedWyrm::Initialize(int32 InSlot)
{
    if (!HasAuthority() || (InSlot != 1 && InSlot != 2))
    {
        return;
    }
    Slot = InSlot;
    OnRep_Slot();
    ForceNetUpdate();
}

void AReedWyrm::BeginPlay()
{
    Super::BeginPlay();
    BuildVisuals();
}

void AReedWyrm::OnRep_Slot()
{
    BuildVisuals();
}

APawn* AReedWyrm::GetRider() const
{
    return Cast<APawn>(GetAttachParentActor());
}

bool AReedWyrm::TrySummon(AReedPlayer* Caller)
{
    if (!HasAuthority() || !Slot || GetRider() || IsSummoned() || !IsValid(Caller) || Caller->IsMounted())
        return false;

    const UCharacterMovementComponent* Move = Caller->GetCharacterMovement();
    const FVector Origin = Caller->GetActorLocation();
    FHitResult Ground;
    if (!Move || !Move->IsMovingOnGround() ||
        !GetWorld()->LineTraceSingleByObjectType(Ground, Origin, Origin - FVector(0, 0, 175),
            FCollisionObjectQueryParams(ECC_WorldStatic)) || !Move->IsWalkable(Ground))
        return false;

    // Fly to the original call site even if the caller walks away or disconnects.
    TakeoffPoint = GetActorLocation();
    LandingPoint = Ground.ImpactPoint;
    const double Distance = FVector::Dist(TakeoffPoint, LandingPoint);
    FlightArc = FMath::Clamp(Distance * .25, 235., 850.);
    if (!HasClearApproach(GetWorld(), TakeoffPoint, LandingPoint, FlightArc))
    {
        // A bank or the launch cliff can block the low approach.
        FlightArc = 1350.;
        if (!HasClearApproach(GetWorld(), TakeoffPoint, LandingPoint, FlightArc)) return false;
    }

    LandingYaw = Caller->GetActorRotation().Yaw;
    ApproachDuration = FMath::Max(2.2, 1.15 + (Distance + FlightArc) / 1350.);
    ApproachElapsed = -.65f;
    Summoner = Caller;
    Approach = EReedApproach::Answering;
    ForceNetUpdate();
    return true;
}

void AReedWyrm::AdvanceApproach(float DeltaSeconds)
{
    ApproachElapsed += DeltaSeconds;
    const float Time = FMath::Clamp(ApproachElapsed / ApproachDuration, 0.f, 1.f);
    const FVector Heading = LandingPoint - TakeoffPoint;
    const float AimYaw = (Time >= .7f || Heading.SizeSquared2D() < 1.) ? LandingYaw : Heading.Rotation().Yaw;
    const float Yaw = FMath::FixedTurn(GetActorRotation().Yaw, AimYaw, 280.f * DeltaSeconds);
    SetActorLocationAndRotation(ApproachPoint(TakeoffPoint, LandingPoint, FlightArc, Time), FRotator(0, Yaw, 0));
    if (Time < 1.f)
    {
        Approach = Time >= .78f ? EReedApproach::Flaring :
            Time > 0.f ? EReedApproach::Flying : EReedApproach::Answering;
        return;
    }

    Approach = EReedApproach::Idle;
    AReedPlayer* Caller = Summoner.Get();
    Summoner.Reset();
    ForceNetUpdate();
    if (Caller) Caller->CompleteWyrmPickup(this);
}

bool AReedWyrm::CanMount(const APawn* Pawn) const
{
    if (IsSummoned() || GetRider() || !IsValid(Pawn)) return false;
    const FVector Origin = Pawn->GetActorLocation();
    const FVector Saddle = GetActorLocation() + FVector(0, 0, 82);
    return FVector::DistSquared2D(Origin, Saddle) <= FMath::Square(320.) &&
        FMath::Abs(Origin.Z - Saddle.Z) <= 165. &&
        !GetWorld()->LineTraceTestByObjectType(Origin, Saddle, FCollisionObjectQueryParams(ECC_WorldStatic));
}

bool AReedWyrm::TryMount(APawn* Pawn)
{
    if (!HasAuthority() || !CanMount(Pawn)) return false;
    if (!AttachToActor(Pawn, FAttachmentTransformRules::SnapToTargetNotIncludingScale)) return false;
    // Keep relative location and rotation calls separate per UE attachment convention.
    SetActorRelativeLocation(FVector(0.0, 0.0, -82.0));
    SetActorRelativeRotation(FRotator::ZeroRotator);
    ForceNetUpdate();
    return true;
}

void AReedWyrm::Dismount(APawn* Pawn)
{
    if (!HasAuthority() || !IsValid(Pawn) || GetRider() != Pawn)
    {
        return;
    }
    DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
    const FVector PawnLoc = Pawn->GetActorLocation();
    FVector LandPos(PawnLoc.X, PawnLoc.Y, 0.0);
    if (UWorld* World = GetWorld())
    {
        FHitResult Hit;
        FCollisionQueryParams Params(SCENE_QUERY_STAT(WyrmDismount), false, this);
        Params.AddIgnoredActor(Pawn);
        if (World->LineTraceSingleByChannel(Hit, PawnLoc + FVector(0.0, 0.0, 40.0),
                PawnLoc - FVector(0.0, 0.0, 2000.0), ECC_Visibility, Params))
        {
            LandPos.Z = FMath::Max(0.0, Hit.ImpactPoint.Z);
        }
    }
    SetActorLocationAndRotation(LandPos, FRotator(0.f, Pawn->GetActorRotation().Yaw, 0.f));
    ForceNetUpdate();
}

void AReedWyrm::BuildVisuals()
{
    if (Slot <= 0 || bBuilt || GetNetMode() == NM_DedicatedServer || !FApp::CanEverRender())
    {
        return;
    }
    bBuilt = true;

    using ReedShapes::Part;
    using ReedShapes::TexturedPart;
    const bool bWarm = Slot == 1;
    const FLinearColor BodyColor = bWarm ? FLinearColor(0.92f, 0.64f, 0.22f) : FLinearColor(0.18f, 0.68f, 0.64f);
    const FLinearColor AccentColor = bWarm ? FLinearColor(1.0f, 0.94f, 0.78f) : FLinearColor(0.80f, 0.96f, 0.92f);
    const FLinearColor BellyColor = bWarm ? FLinearColor(0.98f, 0.84f, 0.54f) : FLinearColor(0.62f, 0.88f, 0.84f);
    const FLinearColor HornColor = bWarm ? FLinearColor(0.42f, 0.28f, 0.16f) : FLinearColor(0.24f, 0.38f, 0.40f);
    const FLinearColor EyeColor = bWarm ? FLinearColor(0.08f, 0.05f, 0.04f) : FLinearColor(0.05f, 0.10f, 0.12f);

    const FLinearColor WingTint = bWarm ? FLinearColor(0.98f, 0.84f, 0.48f) : FLinearColor(0.68f, 0.90f, 0.88f);
    const FLinearColor WingLeadCol = bWarm ? FLinearColor(0.62f, 0.44f, 0.24f) : FLinearColor(0.32f, 0.58f, 0.58f);
    const FLinearColor WingTrailCol = bWarm ? FLinearColor(1.0f, 0.92f, 0.68f) : FLinearColor(0.84f, 0.98f, 0.96f);

    // Tapered muscular Norse drake torso + keeled chest + dorsal spine ridge (baked AO gradient).
    {
        TArray<FVector> TorsoC = { {-64,0,18}, {-46,0,21}, {-24,0,23}, {-2,0,25}, {20,0,27}, {38,0,28}, {52,0,30} };
        TArray<FVector2D> TorsoR = { {15,13}, {23,18}, {29,22}, {33,25}, {36,28}, {30,24}, {19,17} };
        TArray<FLinearColor> TorsoCols = {
            FLinearColor(0.64f, 0.60f, 0.58f),
            FLinearColor(0.78f, 0.74f, 0.72f),
            FLinearColor(0.90f, 0.88f, 0.86f),
            FLinearColor(0.96f, 0.94f, 0.92f),
            FLinearColor(1.00f, 0.98f, 0.95f),
            FLinearColor(0.96f, 0.94f, 0.90f),
            FLinearColor(0.86f, 0.82f, 0.78f)
        };
        ReedShapes::TaperedLoft(this, BodyPivot, FVector::ZeroVector, FRotator::ZeroRotator, TorsoC, TorsoR, BodyColor, EReedMaterialPreset::WyrmScales, 2.f, &TorsoCols, 12);
        TexturedPart(this, BodyPivot, TEXT("Sphere"), FVector(-2.0, 0.0, 9.0), FVector(1.16, 0.36, 0.16), BellyColor, EReedMaterialPreset::SmoothSkin, 1.5f, FRotator::ZeroRotator, true, 0.42f);
        for (int32 s = 0; s < 5; ++s)
        {
            TexturedPart(this, BodyPivot, TEXT("Cube"), FVector(-46.0 + s * 18.0, 0.0, 42.0 - FMath::Abs(s - 2) * 3.0),
                FVector(0.14, 0.04, 0.11), AccentColor, EReedMaterialPreset::CliffStone, 1.f, FRotator(-24.f, 0.f, 0.f));
        }
    }

    // Articulated fore/hind talons (tuck back during flight, extend forward on landing flare).
    for (double Side : { -1.0, 1.0 })
    {
        TexturedPart(this, ForeLegsPivot, TEXT("Cylinder"), FVector(0.0, Side * 24.0, -7.0), FVector(0.14, 0.14, 0.16), BodyColor, EReedMaterialPreset::WyrmScales, 1.f);
        TexturedPart(this, ForeLegsPivot, TEXT("Sphere"), FVector(5.0, Side * 25.0, -12.0), FVector(0.24, 0.15, 0.09), HornColor, EReedMaterialPreset::CliffStone, 1.f);
        TexturedPart(this, HindLegsPivot, TEXT("Cylinder"), FVector(0.0, Side * 21.0, -7.0), FVector(0.15, 0.15, 0.16), BodyColor, EReedMaterialPreset::WyrmScales, 1.f);
        TexturedPart(this, HindLegsPivot, TEXT("Sphere"), FVector(5.0, Side * 22.0, -12.0), FVector(0.24, 0.15, 0.09), HornColor, EReedMaterialPreset::CliffStone, 1.f);
    }

    // Warm woven-leather and iron Viking saddle pad centered at (4, 0, 38) with cushion top ~ Z = +49 cm.
    const FLinearColor SaddleReed = bWarm ? FLinearColor(0.92f, 0.72f, 0.42f) : FLinearColor(0.84f, 0.74f, 0.50f);
    const FLinearColor SaddleLeather(0.46f, 0.28f, 0.15f);
    const FLinearColor SaddleTrim(0.32f, 0.19f, 0.10f);
    TexturedPart(this, BodyPivot, TEXT("Cube"), FVector(4.0, 0.0, 38.0), FVector(0.56, 0.62, 0.16), SaddleReed, EReedMaterialPreset::WovenRush, 1.5f);
    TexturedPart(this, BodyPivot, TEXT("Sphere"), FVector(4.0, 0.0, 44.0), FVector(0.46, 0.44, 0.10), SaddleLeather, EReedMaterialPreset::NorseTunic, 1.5f);
    TexturedPart(this, BodyPivot, TEXT("Cube"), FVector(20.0, 0.0, 47.0), FVector(0.08, 0.28, 0.10), SaddleTrim, EReedMaterialPreset::ArmorMetal, 1.f);
    TexturedPart(this, BodyPivot, TEXT("Cube"), FVector(-14.0, 0.0, 46.0), FVector(0.08, 0.30, 0.12), SaddleTrim, EReedMaterialPreset::ArmorMetal, 1.f);
    for (double Side : { -1.0, 1.0 })
    {
        TexturedPart(this, BodyPivot, TEXT("Cube"), FVector(4.0, Side * 29.0, 28.0), FVector(0.06, 0.03, 0.28), SaddleTrim, EReedMaterialPreset::ArmorMetal, 1.f);
    }

    // Sculpted arched serpentine neck loft & dorsal neck crest plates.
    {
        TArray<FVector> NeckC = { {-4,0,-2}, {8,0,10}, {22,0,26}, {36,0,42}, {48,0,50} };
        TArray<FVector2D> NeckR = { {20,17}, {17,15}, {15,13}, {13,12}, {13,11} };
        ReedShapes::TaperedLoft(this, NeckPivot, FVector::ZeroVector, FRotator::ZeroRotator, NeckC, NeckR, BodyColor, EReedMaterialPreset::WyrmScales, 1.8f, nullptr, 12);
        TexturedPart(this, NeckPivot, TEXT("Cube"), FVector(8.0, 0.0, 22.0), FVector(0.24, 0.04, 0.14), AccentColor, EReedMaterialPreset::CliffStone, 1.f, FRotator(34.f, 0.f, 0.f));
        TexturedPart(this, NeckPivot, TEXT("Cube"), FVector(26.0, 0.0, 42.0), FVector(0.22, 0.04, 0.14), AccentColor, EReedMaterialPreset::CliffStone, 1.f, FRotator(42.f, 0.f, 0.f));
    }

    // Sculpted drake cranium/snout, lower jaw (JawPivot), ivory fangs, Viking CurvedHorns, chin barbels & glowing eyes.
    {
        TArray<FVector> HeadC = { {40,0,50}, {54,0,54}, {68,0,53}, {88,0,49} };
        TArray<FVector2D> HeadR = { {15,12}, {17,13.5}, {11.5,9.5}, {5.5,4.8} };
        ReedShapes::TaperedLoft(this, NeckPivot, FVector::ZeroVector, FRotator::ZeroRotator, HeadC, HeadR, BodyColor, EReedMaterialPreset::WyrmScales, 1.4f, nullptr, 12);
        // Nasal ridge horn.
        ReedShapes::CurvedHorn(this, NeckPivot, FVector(82.0, 0.0, 52.0), FRotator(28.f, 0.f, 0.f),
            12.f, 2.2f, 8.f, 0.f, HornColor, EReedMaterialPreset::CliffStone);

        TArray<FVector> JawC = { {0,0,0}, {16,0,-1}, {30,0,1} };
        TArray<FVector2D> JawR = { {10,6}, {8,5}, {4.5,3} };
        ReedShapes::TaperedLoft(this, JawPivot, FVector::ZeroVector, FRotator::ZeroRotator, JawC, JawR, BellyColor, EReedMaterialPreset::SmoothSkin, 1.f, nullptr, 10);

        TexturedPart(this, NeckPivot, TEXT("Cube"), FVector(46.0, 0.0, 64.0), FVector(0.28, 0.04, 0.14), AccentColor, EReedMaterialPreset::CliffStone, 1.f, FRotator(-24.f, 0.f, 0.f));
    }
    const FLinearColor EyeGlow = bWarm ? FLinearColor(1.0f, 0.86f, 0.30f) : FLinearColor(0.45f, 0.96f, 0.92f);
    for (double Side : { -1.0, 1.0 })
    {
        TexturedPart(this, NeckPivot, TEXT("Sphere"), FVector(62.0, Side * 11.5, 56.0), FVector(0.065, 0.055, 0.065), EyeGlow, EReedMaterialPreset::CarvedRune, 1.f, FRotator::ZeroRotator, false);
        // Ivory fang tips.
        Part(this, NeckPivot, TEXT("Cone"), FVector(78.0, Side * 4.5, 45.5), FVector(0.03, 0.03, 0.07), AccentColor, FRotator(180.f, 0.f, 0.f));
        // Swept Viking dragon horns.
        ReedShapes::CurvedHorn(this, NeckPivot, FVector(45.0, Side * 9.5, 61.0), FRotator(14.f, static_cast<float>(Side * 8.f), 0.f),
            48.f, 5.5f, 24.f, static_cast<float>(Side * 20.f), HornColor, EReedMaterialPreset::CliffStone);
        // Flowing Norse chin barbels.
        ReedShapes::CurvedHorn(this, JawPivot, FVector(16.0, Side * 6.5, -2.0), FRotator(-18.f, static_cast<float>(Side * 12.f), 0.f),
            22.f, 1.9f, -9.f, static_cast<float>(Side * 8.f), AccentColor, EReedMaterialPreset::WyrmScales);
    }

    // Two articulated inner+outer wings with physically thick scalloped WyrmWing membranes.
    auto BuildWing = [&](USceneComponent* InnerPivot, USceneComponent* OuterPivot, double Side)
    {
        TexturedPart(this, InnerPivot, TEXT("Cube"), FVector(6.0, Side * 44.0, 2.0), FVector(0.14, 0.90, 0.07), BodyColor, EReedMaterialPreset::WyrmScales, 2.f, FRotator(0.f, static_cast<float>(Side * 8.f), 0.f));
        TexturedPart(this, InnerPivot, TEXT("Sphere"), FVector(12.0, Side * 86.0, 4.0), FVector(0.15, 0.15, 0.11), BodyColor, EReedMaterialPreset::WyrmScales, 1.f);
        TArray<FVector> InnerLead = { {4,0,2}, {8,Side*28,3}, {10,Side*58,4}, {12,Side*86,4} };
        TArray<FVector> InnerTrail = { {-52,Side*4,-2}, {-56,Side*32,-2}, {-62,Side*62,-1}, {-64,Side*88,-1} };
        ReedShapes::WingMembrane(this, InnerPivot, InnerLead, InnerTrail, 14.f, WingTint, EReedMaterialPreset::WyrmWing, WingLeadCol, WingTrailCol);

        TexturedPart(this, OuterPivot, TEXT("Cube"), FVector(-14.0, Side * 52.0, -2.0), FVector(0.10, 1.08, 0.05), BodyColor, EReedMaterialPreset::WyrmScales, 2.f, FRotator(0.f, static_cast<float>(Side * 18.f), 0.f));
        TexturedPart(this, OuterPivot, TEXT("Cube"), FVector(-34.0, Side * 6.0, -3.0), FVector(0.05, 0.62, 0.04), HornColor, EReedMaterialPreset::CliffStone, 1.f, FRotator(0.f, static_cast<float>(Side * 58.f), 0.f));
        TexturedPart(this, OuterPivot, TEXT("Cube"), FVector(-40.0, Side * 40.0, -3.0), FVector(0.04, 0.56, 0.035), HornColor, EReedMaterialPreset::CliffStone, 1.f, FRotator(0.f, static_cast<float>(Side * 66.f), 0.f));
        TArray<FVector> OuterLead = { {0,0,0}, {-10,Side*34,-1}, {-22,Side*68,-2}, {-32,Side*102,-3} };
        TArray<FVector> OuterTrail = { {-76,Side*4,-3}, {-74,Side*36,-3}, {-68,Side*68,-3}, {-46,Side*102,-3} };
        ReedShapes::WingMembrane(this, OuterPivot, OuterLead, OuterTrail, 16.f, WingTint, EReedMaterialPreset::WyrmWing, WingLeadCol, WingTrailCol);
    };
    BuildWing(LeftWing, LeftOuterWing, -1.0);
    BuildWing(RightWing, RightOuterWing, 1.0);

    // Seamless overlapping 6-segment serpent tail ending in twin diamond Norse rudder fins.
    TailSegments.Empty();
    const double SegLengths[] = { 28.0, 26.0, 24.0, 21.0, 19.0, 16.0 };
    const double SegRadii[]   = { 15.0, 12.5, 10.0, 8.0,  6.0,  4.0 };
    USceneComponent* Parent = BodyPivot;
    for (int32 Index = 0; Index < 6; ++Index)
    {
        USceneComponent* SegPivot = NewObject<USceneComponent>(this);
        SegPivot->SetupAttachment(Parent);
        SegPivot->SetRelativeLocation(Index == 0 ? FVector(-58.0, 0.0, 16.0) : FVector(-SegLengths[Index - 1] + 3.0, 0.0, 0.0));
        SegPivot->RegisterComponent();
        const float L = static_cast<float>(SegLengths[Index]);
        const float R = static_cast<float>(SegRadii[Index]);
        const float NextR = (Index < 5) ? static_cast<float>(SegRadii[Index + 1]) : 2.0f;
        TArray<FVector> TC = { {5,0,0}, {-L * 0.5f,0,0}, {-L - 1.f,0,0} };
        TArray<FVector2D> TR = { {R * 0.96f, R * 0.88f}, {(R + NextR) * 0.52f, (R + NextR) * 0.48f}, {NextR, NextR * 0.9f} };
        ReedShapes::TaperedLoft(this, SegPivot, FVector::ZeroVector, FRotator::ZeroRotator, TC, TR, BodyColor, EReedMaterialPreset::WyrmScales, 1.2f, nullptr, 10);
        TexturedPart(this, SegPivot, TEXT("Cube"), FVector(-L * 0.5, 0.0, R + 2.0), FVector(L / 120.0, 0.03, 0.07), AccentColor, EReedMaterialPreset::CliffStone, 1.f);
        if (Index == 5)
        {
            TArray<FVector> FinLeadL = { {0,0,0}, {-14,-18,0}, {-28,0,0} };
            TArray<FVector> FinTrailL = { {-6,0,0}, {-18,-4,0}, {-28,0,0} };
            ReedShapes::WingMembrane(this, SegPivot, FinLeadL, FinTrailL, 4.f, WingTint, EReedMaterialPreset::WyrmWing, WingLeadCol, WingTrailCol);
            TArray<FVector> FinLeadR = { {0,0,0}, {-14,18,0}, {-28,0,0} };
            TArray<FVector> FinTrailR = { {-6,0,0}, {-18,4,0}, {-28,0,0} };
            ReedShapes::WingMembrane(this, SegPivot, FinLeadR, FinTrailR, 4.f, WingTint, EReedMaterialPreset::WyrmWing, WingLeadCol, WingTrailCol);
        }
        TailSegments.Add(SegPivot);
        Parent = SegPivot;
    }
}

void AReedWyrm::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (HasAuthority() && IsSummoned()) AdvanceApproach(DeltaSeconds);
    if (!Slot || !bBuilt || GetNetMode() == NM_DedicatedServer)
    {
        return;
    }

    AnimTime += DeltaSeconds;
    const AReedPlayer* Rider = Cast<AReedPlayer>(GetRider());
    const bool bIncoming = Approach == EReedApproach::Flying || Approach == EReedApproach::Flaring;
    const bool bAirborne = bIncoming || (Rider && Rider->FlightSpeed >= 200.f);

    float TargetSweep = 52.f;
    float TargetDihedral = 26.f;
    float TargetPitch = 6.f;
    float TargetOuterSweep = 18.f;
    float TargetOuterDihedral = 16.f;
    float TargetOuterPitch = 0.f;
    float TargetBodyPitch = 0.f;
    float Bank = 0.f;
    float TargetNeckYaw = 0.f;
    float TargetNeckPitch = 0.f;
    float TargetLegTuck = 0.f;
    float TargetJawPitch = 0.f;
    float BodyHeaveZ = 0.f;
    float TailFreq = 1.6f;
    float TailAmp = 4.5f;

    if (Approach == EReedApproach::Flying)
    {
        const float Beat = AnimTime * (Slot == 1 ? 11.f : 9.f);
        TargetSweep = 10.f + 8.f * FMath::Sin(Beat);
        TargetDihedral = 44.f * FMath::Cos(Beat);
        TargetPitch = 12.f * FMath::Sin(Beat);
        TargetOuterSweep = 9.f;
        TargetOuterDihedral = 27.f * FMath::Cos(Beat - .8f);
        TargetOuterPitch = 10.f * FMath::Sin(Beat - .8f);
        TargetLegTuck = 58.f;
        BodyHeaveZ = 8.f * FMath::Sin(Beat);
        TailFreq = 4.f;
    }
    else if (Approach == EReedApproach::Flaring)
    {
        TargetSweep = -12.f;
        TargetDihedral = 32.f;
        TargetPitch = 22.f;
        TargetOuterSweep = -6.f;
        TargetOuterDihedral = 14.f;
        TargetOuterPitch = 8.f;
        TargetLegTuck = -28.f;
        TargetBodyPitch = 12.f;
    }
    else if (bAirborne)
    {
        Bank = Rider->BankAngle;
        TargetBodyPitch = Rider->FlightPitch;
        TargetLegTuck = 58.f;
        // Turn head/neck slightly into turns (Bank < 0 corresponds to rightward yaw turn).
        TargetNeckYaw = FMath::Clamp(-Bank * 0.45f, -18.f, 18.f);
        TargetNeckPitch = FMath::Clamp(Rider->FlightPitch * 0.25f, -12.f, 12.f);
        bool bNearGround = false;
        if (UWorld* World = GetWorld())
        {
            FHitResult Hit;
            FCollisionQueryParams Params(SCENE_QUERY_STAT(WyrmFlare), false, this);
            Params.AddIgnoredActor(Rider);
            const FVector Origin = Rider->GetActorLocation();
            bNearGround = World->LineTraceSingleByChannel(Hit, Origin,
                Origin - FVector(0.0, 0.0, 145.0), ECC_Visibility, Params);
        }

        if (Rider->WingbeatVisualTimer > 0.f)
        {
            // Crisp full-stroke downward power flap with outer-tip lag, heave recoil & surge roar.
            const float Progress = 1.f - FMath::Clamp(Rider->WingbeatVisualTimer / 0.45f, 0.f, 1.f);
            const float LagProgress = FMath::Clamp(Progress - 0.14f, 0.f, 1.f);
            TargetDihedral = 34.f * FMath::Cos(Progress * PI * 1.65f) - 6.f;
            TargetSweep = 10.f + 16.f * FMath::Sin(Progress * PI);
            TargetPitch = 10.f * FMath::Cos(Progress * PI * 1.65f);
            TargetOuterDihedral = 24.f * FMath::Cos(LagProgress * PI * 1.65f) - 4.f;
            TargetOuterSweep = 8.f + 14.f * FMath::Sin(LagProgress * PI);
            TargetOuterPitch = 6.f * FMath::Cos(LagProgress * PI * 1.65f);
            BodyHeaveZ = FMath::Sin(Progress * PI) * 14.f;
            TargetJawPitch = (Rider->DashQuirkTimer > 0.f) ? -18.f : -8.f * FMath::Sin(Progress * PI);
            TailFreq = 6.0f;
            TailAmp = 7.5f;
        }
        else if (Rider->bTailwind)
        {
            // Swept-back falcon tuck with high-speed aero wingtip flutter.
            const float Flutter = FMath::Sin(AnimTime * 22.f) * 2.5f;
            TargetSweep = 48.f;
            TargetDihedral = -8.f;
            TargetPitch = -10.f;
            TargetOuterSweep = 26.f;
            TargetOuterDihedral = -12.f + Flutter;
            TargetOuterPitch = -6.f;
            TargetNeckPitch -= 8.f;
            TargetJawPitch = (Rider->DashQuirkTimer > 0.f) ? -18.f : 0.f;
            TailFreq = 5.5f;
            TailAmp = 3.0f;
        }
        else if (bNearGround)
        {
            // Landing flare: wings angled forward/up as airbrakes, talons extended down!
            TargetSweep = -12.f;
            TargetDihedral = 32.f;
            TargetPitch = 22.f;
            TargetOuterSweep = -6.f;
            TargetOuterDihedral = 14.f;
            TargetOuterPitch = 8.f;
            TargetLegTuck = -28.f;
            TailFreq = 2.8f;
            TailAmp = 5.0f;
        }
        else
        {
            // Gliding: wide spread with ~18 deg dihedral and gentle lagged tip flex.
            TargetSweep = 8.f;
            TargetDihedral = 18.f + FMath::Sin(AnimTime * 1.9f) * 2.5f;
            TargetPitch = 0.f;
            TargetOuterSweep = 4.f;
            TargetOuterDihedral = 8.f + FMath::Sin(AnimTime * 1.9f - 0.8f) * 3.5f;
            TargetOuterPitch = 0.f;
            TailFreq = 3.4f;
            TailAmp = 6.5f;
        }
    }
    else
    {
        // Perched: deep chest breathing, softly folded wings, calm serpentine scan & idle jaw breathe.
        const float Breath = FMath::Sin(AnimTime * 1.4f);
        BodyHeaveZ = Breath * 1.8f;
        TargetDihedral = 26.f + Breath * 2.2f;
        TargetOuterDihedral = 16.f + FMath::Sin(AnimTime * 1.4f - 0.5f) * 1.5f;
        TargetNeckYaw = FMath::Sin(AnimTime * 0.65f) * 7.5f;
        TargetJawPitch = -FMath::Max(0.f, Breath) * 4.5f;
    }

    const float InterpSpeed = (bIncoming || (Rider && Rider->WingbeatVisualTimer > 0.f)) ? 16.f : 6.f;
    CurrentSweep = FMath::FInterpTo(CurrentSweep, TargetSweep, DeltaSeconds, InterpSpeed);
    CurrentDihedral = FMath::FInterpTo(CurrentDihedral, TargetDihedral, DeltaSeconds, InterpSpeed);
    CurrentWingPitch = FMath::FInterpTo(CurrentWingPitch, TargetPitch, DeltaSeconds, InterpSpeed);
    CurrentOuterSweep = FMath::FInterpTo(CurrentOuterSweep, TargetOuterSweep, DeltaSeconds, InterpSpeed);
    CurrentOuterDihedral = FMath::FInterpTo(CurrentOuterDihedral, TargetOuterDihedral, DeltaSeconds, InterpSpeed);
    CurrentOuterPitch = FMath::FInterpTo(CurrentOuterPitch, TargetOuterPitch, DeltaSeconds, InterpSpeed);
    CurrentBodyPitch = FMath::FInterpTo(CurrentBodyPitch, TargetBodyPitch, DeltaSeconds, 7.f);
    CurrentBodyRoll = FMath::FInterpTo(CurrentBodyRoll, Bank * 0.55f, DeltaSeconds, 7.f);
    CurrentNeckYaw = FMath::FInterpTo(CurrentNeckYaw, TargetNeckYaw, DeltaSeconds, 6.f);
    CurrentNeckPitch = FMath::FInterpTo(CurrentNeckPitch, TargetNeckPitch, DeltaSeconds, 6.f);
    CurrentLegTuckPitch = FMath::FInterpTo(CurrentLegTuckPitch, TargetLegTuck, DeltaSeconds, 8.f);
    CurrentJawPitch = FMath::FInterpTo(CurrentJawPitch, TargetJawPitch, DeltaSeconds, 10.f);

    FVector QuirkOffset = FVector::ZeroVector;
    FQuat QuirkQuat = FQuat::Identity;
    if (Rider && Rider->DashQuirkTimer > 0.f)
    {
        ComputeDashQuirk(GetProfile().DashQuirk, Rider->DashQuirkTimer, QuirkOffset, QuirkQuat);
    }

    if (BodyPivot)
    {
        const FQuat BaseRot = FRotator(CurrentBodyPitch, 0.f, CurrentBodyRoll).Quaternion();
        BodyPivot->SetRelativeLocation(QuirkOffset + FVector(0.0, 0.0, BodyHeaveZ));
        BodyPivot->SetRelativeRotation(QuirkQuat * BaseRot);
    }
    if (NeckPivot)
    {
        NeckPivot->SetRelativeRotation(FRotator(CurrentNeckPitch, CurrentNeckYaw, 0.f));
    }
    if (JawPivot)
    {
        JawPivot->SetRelativeRotation(FRotator(CurrentJawPitch, 0.f, 0.f));
    }
    if (ForeLegsPivot)
    {
        ForeLegsPivot->SetRelativeRotation(FRotator(CurrentLegTuckPitch, 0.f, 0.f));
    }
    if (HindLegsPivot)
    {
        HindLegsPivot->SetRelativeRotation(FRotator(CurrentLegTuckPitch, 0.f, 0.f));
    }
    // UE FRotator: +Yaw sweeps +Y (right wing) toward -X (back); -Roll raises +Y (right wing) toward +Z (up).
    if (LeftWing)
    {
        LeftWing->SetRelativeRotation(FRotator(CurrentWingPitch, -CurrentSweep, CurrentDihedral + Bank * 0.25f));
    }
    if (RightWing)
    {
        RightWing->SetRelativeRotation(FRotator(CurrentWingPitch, CurrentSweep, -CurrentDihedral + Bank * 0.25f));
    }
    if (LeftOuterWing)
    {
        LeftOuterWing->SetRelativeRotation(FRotator(CurrentOuterPitch, -CurrentOuterSweep, CurrentOuterDihedral));
    }
    if (RightOuterWing)
    {
        RightOuterWing->SetRelativeRotation(FRotator(CurrentOuterPitch, CurrentOuterSweep, -CurrentOuterDihedral));
    }

    for (int32 Index = 0; Index < TailSegments.Num(); ++Index)
    {
        if (USceneComponent* Seg = TailSegments[Index])
        {
            const float Phase = AnimTime * TailFreq - Index * 0.72f;
            const float YawWave = FMath::Sin(Phase) * TailAmp * (1.f + Index * 0.14f);
            const float PitchWave = FMath::Cos(Phase * 0.5f) * (bAirborne ? 2.5f : 1.5f);
            Seg->SetRelativeRotation(FRotator(PitchWave, YawWave, 0.f));
        }
    }
}
