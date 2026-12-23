#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ReedClearing.generated.h"

UENUM(BlueprintType)
enum class EReedSurface : uint8
{
    Grass,
    Clay,
    Shallows,
    Mat
};

struct FReedWind
{
    FVector LiftVelocity = FVector::ZeroVector;
    bool bInThermal = false;
    bool bInRidgeLift = false;
};

// A single replicated anchor builds the same placeholder landscape on each peer.
UCLASS()
class KINWEAVE_API AReedClearing : public AActor
{
    GENERATED_BODY()

public:
    AReedClearing();

    static EReedSurface SurfaceAt(UWorld* World, const FVector& Location);
    static FReedWind WindAt(const FVector& Location);
    static bool IsFord(const FVector& Location);
    static bool IsSurgeWarning(double TimeSeconds);
    static bool IsSurgeActive(double TimeSeconds);

protected:
    virtual void BeginPlay() override;
};
