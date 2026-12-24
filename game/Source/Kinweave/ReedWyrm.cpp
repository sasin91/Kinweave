#include "ReedWyrm.h"

#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Misc/App.h"
#include "Net/UnrealNetwork.h"
#include "ReedPlayer.h"
#include "ReedShapes.h"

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

bool AReedWyrm::TryMount(APawn* Pawn)
{
    if (!HasAuthority() || GetRider() || !IsValid(Pawn))
    {
        return false;
    }
    if (FVector::Dist2D(Pawn->GetActorLocation(), GetActorLocation()) > 320.0)
    {
        return false;
    }
    AttachToActor(Pawn, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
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
    const bool bWarm = Slot == 1;
    const FLinearColor BodyColor = bWarm ? FLinearColor(0.84f, 0.56f, 0.16f) : FLinearColor(0.14f, 0.56f, 0.54f);
    const FLinearColor AccentColor = bWarm ? FLinearColor(0.97f, 0.90f, 0.72f) : FLinearColor(0.76f, 0.94f, 0.88f);
    const FLinearColor BellyColor = bWarm ? FLinearColor(0.95f, 0.80f, 0.46f) : FLinearColor(0.56f, 0.82f, 0.78f);
    const FLinearColor HornColor = bWarm ? FLinearColor(0.32f, 0.20f, 0.10f) : FLinearColor(0.16f, 0.28f, 0.30f);
    const FLinearColor EyeColor = bWarm ? FLinearColor(0.08f, 0.05f, 0.04f) : FLinearColor(0.05f, 0.10f, 0.12f);

    // Tapered mountable torso (~1.2x fuller presence) + soft belly ridge.
    Part(this, BodyPivot, TEXT("Sphere"), FVector(26.0, 0.0, 24.0), FVector(0.70, 0.56, 0.46), BodyColor, FRotator(-6.f, 0.f, 0.f));
    Part(this, BodyPivot, TEXT("Sphere"), FVector(-8.0, 0.0, 22.0), FVector(0.80, 0.52, 0.42), BodyColor);
    Part(this, BodyPivot, TEXT("Sphere"), FVector(-48.0, 0.0, 20.0), FVector(0.64, 0.42, 0.34), BodyColor, FRotator(4.f, 0.f, 0.f));
    Part(this, BodyPivot, TEXT("Sphere"), FVector(-2.0, 0.0, 9.0), FVector(1.14, 0.36, 0.16), BellyColor);

    // Perched fore/hind folded legs & claws touching ground at Z ~ 0.
    for (double Side : { -1.0, 1.0 })
    {
        Part(this, BodyPivot, TEXT("Sphere"), FVector(24.0, Side * 24.0, 8.0), FVector(0.24, 0.16, 0.22), BodyColor);
        Part(this, BodyPivot, TEXT("Sphere"), FVector(28.0, Side * 25.0, 2.0), FVector(0.22, 0.15, 0.08), HornColor);
        Part(this, BodyPivot, TEXT("Sphere"), FVector(-40.0, Side * 21.0, 8.0), FVector(0.28, 0.16, 0.22), BodyColor);
        Part(this, BodyPivot, TEXT("Sphere"), FVector(-36.0, Side * 22.0, 2.0), FVector(0.22, 0.15, 0.08), HornColor);
    }

    // Warm woven-leather and reed saddle pad centered at (4, 0, 38) with cushion top ~ Z = +49 cm.
    const FLinearColor SaddleReed = bWarm ? FLinearColor(0.68f, 0.44f, 0.20f) : FLinearColor(0.62f, 0.48f, 0.28f);
    const FLinearColor SaddleLeather(0.36f, 0.19f, 0.08f);
    const FLinearColor SaddleTrim(0.24f, 0.12f, 0.05f);
    Part(this, BodyPivot, TEXT("Cube"), FVector(4.0, 0.0, 38.0), FVector(0.56, 0.62, 0.16), SaddleReed);
    Part(this, BodyPivot, TEXT("Sphere"), FVector(4.0, 0.0, 44.0), FVector(0.46, 0.44, 0.10), SaddleLeather);
    Part(this, BodyPivot, TEXT("Cube"), FVector(20.0, 0.0, 47.0), FVector(0.08, 0.28, 0.10), SaddleTrim);
    Part(this, BodyPivot, TEXT("Cube"), FVector(-14.0, 0.0, 46.0), FVector(0.08, 0.30, 0.12), SaddleTrim);
    for (double Side : { -1.0, 1.0 })
    {
        Part(this, BodyPivot, TEXT("Cube"), FVector(4.0, Side * 29.0, 28.0), FVector(0.06, 0.03, 0.28), SaddleTrim);
    }

    // Arched neck, crest, horned head, snout, and eyes carried by NeckPivot at (36, 0, 24).
    Part(this, NeckPivot, TEXT("Sphere"), FVector(10.0, 0.0, 8.0), FVector(0.38, 0.26, 0.26), BodyColor, FRotator(28.f, 0.f, 0.f));
    Part(this, NeckPivot, TEXT("Sphere"), FVector(26.0, 0.0, 26.0), FVector(0.34, 0.22, 0.22), BodyColor, FRotator(42.f, 0.f, 0.f));
    Part(this, NeckPivot, TEXT("Sphere"), FVector(38.0, 0.0, 44.0), FVector(0.30, 0.19, 0.20), BodyColor, FRotator(16.f, 0.f, 0.f));

    // Neck crest ridge.
    Part(this, NeckPivot, TEXT("Cube"), FVector(8.0, 0.0, 20.0), FVector(0.24, 0.04, 0.14), AccentColor, FRotator(34.f, 0.f, 0.f));
    Part(this, NeckPivot, TEXT("Cube"), FVector(26.0, 0.0, 40.0), FVector(0.22, 0.04, 0.13), AccentColor, FRotator(42.f, 0.f, 0.f));

    // Crested horned head with snout and eyes.
    Part(this, NeckPivot, TEXT("Sphere"), FVector(52.0, 0.0, 52.0), FVector(0.32, 0.24, 0.22), BodyColor);
    Part(this, NeckPivot, TEXT("Sphere"), FVector(72.0, 0.0, 49.0), FVector(0.34, 0.16, 0.14), BodyColor, FRotator(-6.f, 0.f, 0.f));
    Part(this, NeckPivot, TEXT("Cube"), FVector(48.0, 0.0, 64.0), FVector(0.30, 0.04, 0.14), AccentColor, FRotator(-24.f, 0.f, 0.f));
    for (double Side : { -1.0, 1.0 })
    {
        Part(this, NeckPivot, TEXT("Sphere"), FVector(60.0, Side * 10.5, 55.0), FVector(0.06, 0.05, 0.06), EyeColor);
        Part(this, NeckPivot, TEXT("Cylinder"), FVector(38.0, Side * 10.0, 67.0), FVector(0.05, 0.05, 0.26), HornColor, FRotator(-52.f, Side * 18.f, 0.f));
    }

    // Two articulated inner+outer wings (~420 cm total wingspan from -210 to +210 cm around torso center).
    // Shoulder pivots sit at Y = +/-18 cm; elbow OuterPivot sits at local (12, +/-86, 4).
    auto BuildWing = [&](USceneComponent* InnerPivot, USceneComponent* OuterPivot, double Side)
    {
        // Inner arm spar, elbow joint, and inner broad sail membrane.
        Part(this, InnerPivot, TEXT("Cube"), FVector(6.0, Side * 44.0, 2.0), FVector(0.14, 0.90, 0.07), BodyColor, FRotator(0.f, static_cast<float>(Side * 8.f), 0.f));
        Part(this, InnerPivot, TEXT("Sphere"), FVector(12.0, Side * 86.0, 4.0), FVector(0.15, 0.15, 0.11), BodyColor);
        Part(this, InnerPivot, TEXT("Cube"), FVector(-24.0, Side * 52.0, 0.0), FVector(0.66, 0.96, 0.025), AccentColor, FRotator(0.f, static_cast<float>(Side * 10.f), 0.f));

        // Outer wing finger spar, secondary struts, and outer tapered blade membrane.
        Part(this, OuterPivot, TEXT("Cube"), FVector(-16.0, Side * 52.0, -2.0), FVector(0.10, 1.08, 0.05), BodyColor, FRotator(0.f, static_cast<float>(Side * 18.f), 0.f));
        Part(this, OuterPivot, TEXT("Cube"), FVector(-34.0, Side * 6.0, -3.0), FVector(0.05, 0.62, 0.04), HornColor, FRotator(0.f, static_cast<float>(Side * 58.f), 0.f));
        Part(this, OuterPivot, TEXT("Cube"), FVector(-40.0, Side * 40.0, -3.0), FVector(0.04, 0.56, 0.035), HornColor, FRotator(0.f, static_cast<float>(Side * 66.f), 0.f));
        Part(this, OuterPivot, TEXT("Cube"), FVector(-42.0, Side * 50.0, -4.0), FVector(0.48, 0.96, 0.02), AccentColor, FRotator(0.f, static_cast<float>(Side * 20.f), 0.f));
    };
    BuildWing(LeftWing, LeftOuterWing, -1.0);
    BuildWing(RightWing, RightOuterWing, 1.0);

    // 5-segment articulated tail extending along -X.
    TailSegments.Empty();
    const double SegLengths[] = { 30.0, 28.0, 25.0, 22.0, 20.0 };
    const double SegScales[] = { 0.24, 0.19, 0.15, 0.11, 0.08 };
    USceneComponent* Parent = BodyPivot;
    for (int32 Index = 0; Index < 5; ++Index)
    {
        USceneComponent* SegPivot = NewObject<USceneComponent>(this);
        SegPivot->SetupAttachment(Parent);
        SegPivot->SetRelativeLocation(Index == 0 ? FVector(-58.0, 0.0, 14.0) : FVector(-SegLengths[Index - 1], 0.0, 0.0));
        SegPivot->RegisterComponent();
        const double HalfLen = SegLengths[Index] * 0.5;
        const double S = SegScales[Index];
        Part(this, SegPivot, TEXT("Sphere"), FVector(-HalfLen, 0.0, 0.0), FVector(SegLengths[Index] / 82.0, S, S), BodyColor);
        Part(this, SegPivot, TEXT("Cube"), FVector(-HalfLen, 0.0, S * 50.0 + 2.0), FVector(SegLengths[Index] / 120.0, 0.03, 0.07), AccentColor);
        if (Index == 4)
        {
            // Broad sky-fin tip on the tail.
            Part(this, SegPivot, TEXT("Cube"), FVector(-SegLengths[Index] - 8.0, 0.0, 0.0), FVector(0.32, 0.28, 0.03), AccentColor);
        }
        TailSegments.Add(SegPivot);
        Parent = SegPivot;
    }
}

void AReedWyrm::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!Slot || !bBuilt || GetNetMode() == NM_DedicatedServer)
    {
        return;
    }

    AnimTime += DeltaSeconds;
    const AReedPlayer* Rider = Cast<AReedPlayer>(GetRider());
    const bool bAirborne = Rider != nullptr && Rider->FlightSpeed >= 200.f;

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
    float TailFreq = 1.6f;
    float TailAmp = 4.5f;

    if (bAirborne)
    {
        Bank = Rider->BankAngle;
        TargetBodyPitch = Rider->FlightPitch;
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
            // Crisp full-stroke downward power flap with natural outer-tip phase lag.
            const float Progress = 1.f - FMath::Clamp(Rider->WingbeatVisualTimer / 0.45f, 0.f, 1.f);
            const float LagProgress = FMath::Clamp(Progress - 0.14f, 0.f, 1.f);
            TargetDihedral = 34.f * FMath::Cos(Progress * PI * 1.65f) - 6.f;
            TargetSweep = 10.f + 16.f * FMath::Sin(Progress * PI);
            TargetPitch = 10.f * FMath::Cos(Progress * PI * 1.65f);
            TargetOuterDihedral = 24.f * FMath::Cos(LagProgress * PI * 1.65f) - 4.f;
            TargetOuterSweep = 8.f + 14.f * FMath::Sin(LagProgress * PI);
            TargetOuterPitch = 6.f * FMath::Cos(LagProgress * PI * 1.65f);
            TailFreq = 6.0f;
            TailAmp = 7.5f;
        }
        else if (Rider->bTailwind)
        {
            // Swept-back falcon tuck.
            TargetSweep = 48.f;
            TargetDihedral = -8.f;
            TargetPitch = -10.f;
            TargetOuterSweep = 26.f;
            TargetOuterDihedral = -12.f;
            TargetOuterPitch = -6.f;
            TargetNeckPitch -= 8.f;
            TailFreq = 5.5f;
            TailAmp = 3.0f;
        }
        else if (bNearGround)
        {
            // Landing flare: wings angled forward and upward.
            TargetSweep = -12.f;
            TargetDihedral = 32.f;
            TargetPitch = 22.f;
            TargetOuterSweep = -6.f;
            TargetOuterDihedral = 14.f;
            TargetOuterPitch = 8.f;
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
        // Perched: softly folded wings, calm breathing tail and head sway.
        TargetDihedral = 26.f + FMath::Sin(AnimTime * 1.4f) * 2.0f;
        TargetOuterDihedral = 16.f + FMath::Sin(AnimTime * 1.4f - 0.5f) * 1.5f;
        TargetNeckYaw = FMath::Sin(AnimTime * 0.7f) * 5.0f;
    }

    const float InterpSpeed = (Rider && Rider->WingbeatVisualTimer > 0.f) ? 16.f : 6.f;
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

    FVector QuirkOffset = FVector::ZeroVector;
    FQuat QuirkQuat = FQuat::Identity;
    if (Rider && Rider->DashQuirkTimer > 0.f)
    {
        ComputeDashQuirk(GetProfile().DashQuirk, Rider->DashQuirkTimer, QuirkOffset, QuirkQuat);
    }

    if (BodyPivot)
    {
        const FQuat BaseRot = FRotator(CurrentBodyPitch, 0.f, CurrentBodyRoll).Quaternion();
        BodyPivot->SetRelativeLocation(QuirkOffset);
        BodyPivot->SetRelativeRotation(QuirkQuat * BaseRot);
    }
    if (NeckPivot)
    {
        NeckPivot->SetRelativeRotation(FRotator(CurrentNeckPitch, CurrentNeckYaw, 0.f));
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
