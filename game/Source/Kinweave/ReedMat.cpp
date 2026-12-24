#include "ReedMat.h"

#include "Components/SceneComponent.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Misc/App.h"
#include "ReedShapes.h"

namespace
{
    constexpr double MatPickUpReach = 230.0;
}

AReedMat::AReedMat()
{
    bReplicates = true;
    SetReplicateMovement(true);
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Mat")));
}

void AReedMat::BeginPlay()
{
    Super::BeginPlay();
    if (GetNetMode() == NM_DedicatedServer || !FApp::CanEverRender())
    {
        return;
    }

    using ReedShapes::TexturedPart;

    // Warm golden-flax braided base slab (~190 x 130 x 5 cm).
    TexturedPart(this, RootComponent, TEXT("Cube"), FVector(0.0, 0.0, 3.0),
        FVector(1.90, 1.30, 0.05), FLinearColor(1.0f, 0.92f, 0.72f),
        EReedMaterialPreset::WovenRush, 2.f);

    // Alternating amber and olive woven reed cross-bands along X.
    for (int32 Band = -4; Band <= 4; ++Band)
    {
        const bool bAmber = (Band % 2) == 0;
        TexturedPart(this, RootComponent, TEXT("Cube"), FVector(Band * 20.0, 0.0, 3.0),
            FVector(0.11, 1.24, 0.056),
            bAmber ? FLinearColor(.84f, .64f, .34f) : FLinearColor(.68f, .74f, .38f),
            EReedMaterialPreset::WovenRush, 1.5f);
    }

    // Subtle longitudinal weave ribs along Y.
    const double RibY[] = { -42.0, -14.0, 14.0, 42.0 };
    for (int32 Idx = 0; Idx < 4; ++Idx)
    {
        TexturedPart(this, RootComponent, TEXT("Cube"), FVector(0.0, RibY[Idx], 3.0),
            FVector(1.86, 0.07, 0.053),
            (Idx % 2) == 0 ? FLinearColor(.92f, .76f, .44f) : FLinearColor(.74f, .68f, .36f),
            EReedMaterialPreset::WovenRush, 1.5f);
    }

    // Thin dark bark trim along the two long edges and end bindings.
    const FLinearColor Bark(.68f, .50f, .36f);
    TexturedPart(this, RootComponent, TEXT("Cube"), FVector(0.0, -64.0, 3.2), FVector(1.94, 0.06, 0.065), Bark, EReedMaterialPreset::TreeBark, 1.f);
    TexturedPart(this, RootComponent, TEXT("Cube"), FVector(0.0, 64.0, 3.2), FVector(1.94, 0.06, 0.065), Bark, EReedMaterialPreset::TreeBark, 1.f);
    TexturedPart(this, RootComponent, TEXT("Cube"), FVector(-94.0, 0.0, 3.2), FVector(0.05, 1.34, 0.06), Bark, EReedMaterialPreset::TreeBark, 1.f);
    TexturedPart(this, RootComponent, TEXT("Cube"), FVector(94.0, 0.0, 3.2), FVector(0.05, 1.34, 0.06), Bark, EReedMaterialPreset::TreeBark, 1.f);
}

AReedMat* AReedMat::FindLoose(const APawn* Pawn)
{
    AReedMat* Nearest = nullptr;
    double Best = MatPickUpReach;
    for (TActorIterator<AReedMat> It(Pawn->GetWorld()); It; ++It)
    {
        const double Dist = FVector::Dist2D(Pawn->GetActorLocation(), It->GetActorLocation());
        if (!It->GetHolder() && Dist <= Best)
        {
            Best = Dist;
            Nearest = *It;
        }
    }
    return Nearest;
}

bool AReedMat::TryPickUp(APawn* Pawn)
{
    if (!HasAuthority() || !IsValid(Pawn) || GetHolder())
    {
        return false;
    }
    if (FVector::Dist2D(Pawn->GetActorLocation(), GetActorLocation()) > MatPickUpReach)
    {
        return false;
    }
    AttachToActor(Pawn, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
    SetActorRelativeLocation(FVector(58.0, 36.0, 10.0));
    SetActorRelativeRotation(FRotator(0.f, 0.f, 82.f));
    ForceNetUpdate();
    return true;
}

bool AReedMat::TryPlace(APawn* Pawn)
{
    if (!HasAuthority() || !IsValid(Pawn) || GetHolder() != Pawn)
    {
        return false;
    }
    DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
    const FRotator Aim(0.0, Pawn->GetControlRotation().Yaw, 0.0);
    const FVector Forward = Aim.Vector();
    FVector Pos = Pawn->GetActorLocation() + Forward * 130.0;
    Pos.Z = 0.0;
    Pos.X = FMath::Min(Pos.X, 2200.0);
    Pos = Pos.GetClampedToMaxSize2D(2250.0);
    Pos.Z = 0.0;
    SetActorLocationAndRotation(Pos, Aim);
    ForceNetUpdate();
    return true;
}

void AReedMat::Drop(APawn* Pawn)
{
    DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
    const FVector PawnLoc = Pawn->GetActorLocation();
    SetActorLocationAndRotation(FVector(PawnLoc.X, PawnLoc.Y, 0.0), FRotator(0.f, Pawn->GetActorRotation().Yaw, 0.f));
    ForceNetUpdate();
}

bool AReedMat::ContainsPoint(const FVector& WorldPoint) const
{
    if (GetHolder())
    {
        return false;
    }
    const FVector Local = GetActorTransform().InverseTransformPositionNoScale(WorldPoint);
    return FMath::Abs(Local.X) <= 95.0 && FMath::Abs(Local.Y) <= 65.0;
}
