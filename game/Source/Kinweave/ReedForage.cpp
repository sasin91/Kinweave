#include "ReedForage.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Misc/App.h"
#include "Net/UnrealNetwork.h"
#include "ReedShapes.h"

AReedForage::AReedForage()
{
    bReplicates = true;
    SetReplicateMovement(false);
    PrimaryActorTick.bCanEverTick = true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("ForageRoot")));
}

void AReedForage::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AReedForage, bAvailable);
    DOREPLIFETIME(AReedForage, bHighlighted);
}

void AReedForage::BeginPlay()
{
    Super::BeginPlay();
    if (GetNetMode() == NM_DedicatedServer || !FApp::CanEverRender())
    {
        return;
    }

    using ReedShapes::Part;
    using ReedShapes::TexturedPart;

    ReedGroup = NewObject<USceneComponent>(this, TEXT("ReedGroup"));
    ReedGroup->SetupAttachment(RootComponent);
    ReedGroup->RegisterComponent();

    // Woven river-reed bundle drifting gently above the shallow water.
    const FLinearColor StalkColor(.62f, .76f, .30f);
    const FLinearColor TipColor(.96f, .68f, .26f);
    const FLinearColor CordColor(.82f, .62f, .28f);

    const float YawAngles[] = { -22.f, 0.f, 18.f, 38.f };
    const float Tilts[] = { 62.f, 70.f, 65.f, 72.f };
    const FVector Offsets[] = {
        FVector(-8.0, -10.0, 12.0),
        FVector(2.0, -2.0, 14.0),
        FVector(10.0, 7.0, 13.0),
        FVector(-4.0, 12.0, 11.0),
    };

    for (int32 Idx = 0; Idx < 4; ++Idx)
    {
        const FRotator Rot(Tilts[Idx], YawAngles[Idx], 0.f);
        TexturedPart(this, ReedGroup, TEXT("Cylinder"), Offsets[Idx],
            FVector(0.065, 0.065, 0.90), StalkColor, EReedMaterialPreset::WovenRush, 1.f, Rot);
        const FVector TipOffset = Offsets[Idx] + Rot.RotateVector(FVector(0.0, 0.0, 42.0));
        TexturedPart(this, ReedGroup, TEXT("Sphere"), TipOffset,
            FVector(0.14, 0.14, 0.28), TipColor, EReedMaterialPreset::WovenRush, 1.f, Rot);
    }

    // Center cord tie holding the drifting bundle together.
    TexturedPart(this, ReedGroup, TEXT("Cylinder"), FVector(0.0, 2.0, 13.0),
        FVector(0.28, 0.28, 0.10), CordColor, EReedMaterialPreset::WovenRush, 1.f, FRotator(90.f, 12.f, 0.f));

    // Bright golden-green shimmer ring shown only when highlighted by sense_current.
    Beacon = TexturedPart(this, RootComponent, TEXT("Cylinder"), FVector(0.0, 0.0, 4.5),
        FVector(1.55, 1.55, 0.025), FLinearColor(0.72f, 0.96f, 0.28f),
        EReedMaterialPreset::WindMist, 1.f, FRotator::ZeroRotator, false, -1.f, 0.55f);

    ApplyVisualState();
}

void AReedForage::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    const double Now = World->GetTimeSeconds();
    if (HasAuthority() && !bAvailable && Now >= RespawnAt)
    {
        bAvailable = true;
        bHighlighted = false;
        OnRep_VisualState();
        ForceNetUpdate();
    }

    if (ReedGroup && bAvailable)
    {
        const float Bob = FMath::Sin(static_cast<float>(Now * 2.1 + GetUniqueID() * 0.7)) * 3.5f;
        const float Sway = FMath::Sin(static_cast<float>(Now * 1.3 + GetUniqueID() * 0.5)) * 4.0f;
        ReedGroup->SetRelativeLocation(FVector(0.0, 0.0, Bob));
        ReedGroup->SetRelativeRotation(FRotator(Sway, 0.f, Sway * 0.6f));
    }
}

bool AReedForage::TryGather(APawn* Pawn)
{
    UWorld* World = GetWorld();
    if (!HasAuthority() || !World || !bAvailable || !IsValid(Pawn))
    {
        return false;
    }

    const FVector PawnLoc = Pawn->GetActorLocation();
    const FVector ForageLoc = GetActorLocation();
    if (FVector::Dist2D(PawnLoc, ForageLoc) > 260.0 || FMath::Abs(PawnLoc.Z - ForageLoc.Z) > 280.0)
    {
        return false;
    }

    bAvailable = false;
    bHighlighted = false;
    RespawnAt = World->GetTimeSeconds() + 8.0;
    OnRep_VisualState();
    ForceNetUpdate();
    return true;
}

void AReedForage::SetHighlighted(bool bInHighlighted)
{
    if (!HasAuthority() || bHighlighted == bInHighlighted)
    {
        return;
    }

    bHighlighted = bInHighlighted;
    OnRep_VisualState();
    ForceNetUpdate();
}

void AReedForage::OnRep_VisualState()
{
    ApplyVisualState();
}

void AReedForage::ApplyVisualState()
{
    if (ReedGroup)
    {
        ReedGroup->SetVisibility(bAvailable, true);
    }
    if (Beacon)
    {
        Beacon->SetVisibility(bAvailable && bHighlighted, true);
    }
}
