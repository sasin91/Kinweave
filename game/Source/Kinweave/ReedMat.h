#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ReedMat.generated.h"

class APawn;

// Movable woven rush mat: firms wet clay underfoot and catches rolling balls when laid flat.
UCLASS()
class KINWEAVE_API AReedMat : public AActor
{
    GENERATED_BODY()

public:
    AReedMat();

    UFUNCTION(BlueprintPure, Category = "Reedwake")
    APawn* GetHolder() const;

    bool TryPickUp(APawn* Pawn);
    bool TryPlace(APawn* Pawn);
    void DropIfHeldBy(APawn* Pawn);
    bool ContainsPoint(const FVector& WorldPoint) const;

protected:
    virtual void BeginPlay() override;
};
