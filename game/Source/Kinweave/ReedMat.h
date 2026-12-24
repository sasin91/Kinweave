#pragma once

#include "CoreMinimal.h"
#include "ReedHoldable.h"
#include "ReedMat.generated.h"

class APawn;

// Movable woven rush mat: firms wet clay underfoot and catches rolling balls when laid flat.
UCLASS()
class KINWEAVE_API AReedMat : public AReedHoldable
{
    GENERATED_BODY()

public:
    AReedMat();

    static AReedMat* FindLoose(const APawn* Pawn);
    bool TryPickUp(APawn* Pawn);
    bool TryPlace(APawn* Pawn);
    bool ContainsPoint(const FVector& WorldPoint) const;

protected:
    virtual void BeginPlay() override;
    virtual void Drop(APawn* Pawn) override;
};
