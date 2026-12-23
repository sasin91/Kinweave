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

    LeftWing = CreateDefaultSubobject<USceneComponent>(TEXT("LeftWing"));
    LeftWing->SetupAttachment(BodyPivot);
    LeftWing->SetRelativeLocation(FVector(12.0, -18.0, 28.0));

    RightWing = CreateDefaultSubobject<USceneComponent>(TEXT("RightWing"));
    RightWing->SetupAttachment(BodyPivot);
    RightWing->SetRelativeLocation(FVector(12.0, 18.0, 28.0));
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
    SetActorRelativeLocation(FVector(0.0, 0.0, -48.0));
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

    // Tapered torso (front chest, mid saddle torso, rear pelvis) + soft belly ridge.
    Part(this, BodyPivot, TEXT("Sphere"), FVector(22.0, 0.0, 20.0), FVector(0.58, 0.46, 0.38), BodyColor, FRotator(-6.f, 0.f, 0.f));
    Part(this, BodyPivot, TEXT("Sphere"), FVector(-8.0, 0.0, 18.0), FVector(0.66, 0.42, 0.34), BodyColor);
    Part(this, BodyPivot, TEXT("Sphere"), FVector(-40.0, 0.0, 16.0), FVector(0.52, 0.34, 0.28), BodyColor, FRotator(4.f, 0.f, 0.f));
    Part(this, BodyPivot, TEXT("Sphere"), FVector(-2.0, 0.0, 8.0), FVector(0.95, 0.30, 0.14), BellyColor);

    // Perched fore/hind folded legs & claws touching ground at Z ~ 0.
    for (double Side : { -1.0, 1.0 })
    {
        Part(this, BodyPivot, TEXT("Sphere"), FVector(20.0, Side * 20.0, 7.0), FVector(0.22, 0.14, 0.20), BodyColor);
        Part(this, BodyPivot, TEXT("Sphere"), FVector(24.0, Side * 21.0, 2.0), FVector(0.20, 0.14, 0.07), HornColor);
        Part(this, BodyPivot, TEXT("Sphere"), FVector(-34.0, Side * 17.0, 7.0), FVector(0.26, 0.14, 0.20), BodyColor);
        Part(this, BodyPivot, TEXT("Sphere"), FVector(-30.0, Side * 18.0, 2.0), FVector(0.20, 0.14, 0.07), HornColor);
    }

    // Arched neck (3 tapered segments).
    Part(this, BodyPivot, TEXT("Sphere"), FVector(46.0, 0.0, 32.0), FVector(0.38, 0.26, 0.26), BodyColor, FRotator(28.f, 0.f, 0.f));
    Part(this, BodyPivot, TEXT("Sphere"), FVector(62.0, 0.0, 50.0), FVector(0.34, 0.22, 0.22), BodyColor, FRotator(42.f, 0.f, 0.f));
    Part(this, BodyPivot, TEXT("Sphere"), FVector(74.0, 0.0, 68.0), FVector(0.30, 0.19, 0.20), BodyColor, FRotator(16.f, 0.f, 0.f));

    // Neck crest ridge.
    Part(this, BodyPivot, TEXT("Cube"), FVector(44.0, 0.0, 44.0), FVector(0.24, 0.04, 0.14), AccentColor, FRotator(34.f, 0.f, 0.f));
    Part(this, BodyPivot, TEXT("Cube"), FVector(62.0, 0.0, 64.0), FVector(0.22, 0.04, 0.13), AccentColor, FRotator(42.f, 0.f, 0.f));

    // Crested horned head with snout and eyes.
    Part(this, BodyPivot, TEXT("Sphere"), FVector(88.0, 0.0, 76.0), FVector(0.32, 0.24, 0.22), BodyColor);
    Part(this, BodyPivot, TEXT("Sphere"), FVector(108.0, 0.0, 73.0), FVector(0.34, 0.16, 0.14), BodyColor, FRotator(-6.f, 0.f, 0.f));
    Part(this, BodyPivot, TEXT("Cube"), FVector(84.0, 0.0, 88.0), FVector(0.30, 0.04, 0.14), AccentColor, FRotator(-24.f, 0.f, 0.f));
    for (double Side : { -1.0, 1.0 })
    {
        Part(this, BodyPivot, TEXT("Sphere"), FVector(96.0, Side * 10.5, 79.0), FVector(0.06, 0.05, 0.06), EyeColor);
        Part(this, BodyPivot, TEXT("Cylinder"), FVector(74.0, Side * 10.0, 91.0), FVector(0.05, 0.05, 0.26), HornColor, FRotator(-52.f, Side * 18.f, 0.f));
    }

    // Two articulated wings (~420 cm total wingspan from -210 to +210 cm around torso center).
    // Shoulder pivots sit at Y = +/-18 cm, so each wing extends ~192 cm outward.
    auto BuildWing = [&](USceneComponent* Pivot, double Side)
    {
        // Inner arm spar and elbow joint.
        Part(this, Pivot, TEXT("Cube"), FVector(6.0, Side * 44.0, 2.0), FVector(0.14, 0.90, 0.07), BodyColor, FRotator(0.f, static_cast<float>(Side * 8.f), 0.f));
        Part(this, Pivot, TEXT("Sphere"), FVector(12.0, Side * 86.0, 4.0), FVector(0.15, 0.15, 0.11), BodyColor);
        // Outer wing finger spar.
        Part(this, Pivot, TEXT("Cube"), FVector(-4.0, Side * 138.0, 2.0), FVector(0.10, 1.08, 0.05), BodyColor, FRotator(0.f, static_cast<float>(Side * 18.f), 0.f));
        // Secondary finger struts framing membrane.
        Part(this, Pivot, TEXT("Cube"), FVector(-22.0, Side * 92.0, 1.0), FVector(0.05, 0.62, 0.04), HornColor, FRotator(0.f, static_cast<float>(Side * 58.f), 0.f));
        Part(this, Pivot, TEXT("Cube"), FVector(-28.0, Side * 126.0, 1.0), FVector(0.04, 0.56, 0.035), HornColor, FRotator(0.f, static_cast<float>(Side * 66.f), 0.f));
        // Wing membranes (inner broad sail + outer tapered blade).
        Part(this, Pivot, TEXT("Cube"), FVector(-24.0, Side * 52.0, 0.0), FVector(0.66, 0.96, 0.025), AccentColor, FRotator(0.f, static_cast<float>(Side * 10.f), 0.f));
        Part(this, Pivot, TEXT("Cube"), FVector(-30.0, Side * 136.0, 0.0), FVector(0.48, 0.96, 0.02), AccentColor, FRotator(0.f, static_cast<float>(Side * 20.f), 0.f));
    };
    BuildWing(LeftWing, -1.0);
    BuildWing(RightWing, 1.0);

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
    float Bank = 0.f;
    float TailFreq = 1.6f;
    float TailAmp = 4.5f;

    if (bAirborne)
    {
        Bank = Rider->BankAngle;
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
            // Crisp full-stroke downward power flap.
            const float Progress = 1.f - FMath::Clamp(Rider->WingbeatVisualTimer / 0.45f, 0.f, 1.f);
            TargetDihedral = 34.f * FMath::Cos(Progress * PI * 1.65f) - 6.f;
            TargetSweep = 10.f + 16.f * FMath::Sin(Progress * PI);
            TargetPitch = 10.f * FMath::Cos(Progress * PI * 1.65f);
            TailFreq = 6.0f;
            TailAmp = 7.5f;
        }
        else if (Rider->bTailwind)
        {
            // Swept-back falcon tuck.
            TargetSweep = 48.f;
            TargetDihedral = -8.f;
            TargetPitch = -10.f;
            TailFreq = 5.5f;
            TailAmp = 3.0f;
        }
        else if (bNearGround)
        {
            // Landing flare: wings angled forward and upward.
            TargetSweep = -12.f;
            TargetDihedral = 32.f;
            TargetPitch = 22.f;
            TailFreq = 2.8f;
            TailAmp = 5.0f;
        }
        else
        {
            // Gliding: wide spread with ~18 deg dihedral.
            TargetSweep = 8.f;
            TargetDihedral = 18.f + FMath::Sin(AnimTime * 1.9f) * 2.5f;
            TargetPitch = 0.f;
            TailFreq = 3.4f;
            TailAmp = 6.5f;
        }
    }
    else
    {
        // Perched: softly folded wings, calm breathing tail.
        TargetDihedral = 26.f + FMath::Sin(AnimTime * 1.4f) * 2.0f;
    }

    const float InterpSpeed = (Rider && Rider->WingbeatVisualTimer > 0.f) ? 16.f : 6.f;
    CurrentSweep = FMath::FInterpTo(CurrentSweep, TargetSweep, DeltaSeconds, InterpSpeed);
    CurrentDihedral = FMath::FInterpTo(CurrentDihedral, TargetDihedral, DeltaSeconds, InterpSpeed);
    CurrentWingPitch = FMath::FInterpTo(CurrentWingPitch, TargetPitch, DeltaSeconds, InterpSpeed);
    CurrentBodyRoll = FMath::FInterpTo(CurrentBodyRoll, Bank * 0.55f, DeltaSeconds, 7.f);

    if (BodyPivot)
    {
        BodyPivot->SetRelativeRotation(FRotator(0.f, 0.f, CurrentBodyRoll));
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
