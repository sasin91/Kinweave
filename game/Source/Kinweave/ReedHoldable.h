#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ReedHoldable.generated.h"

class APawn;

// Something a player carries. The item hangs off its holder, so attachment replication says who has it.
UCLASS(Abstract)
class KINWEAVE_API AReedHoldable : public AActor
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintPure, Category = "Reedwake")
    APawn* GetHolder() const;

    void DropIfHeldBy(APawn* Pawn);
    static void DropAllHeldBy(APawn* Pawn);

    template <typename T = AReedHoldable>
    static T* HeldBy(const APawn* Pawn) { return Cast<T>(FindHeld(Pawn, T::StaticClass())); }

protected:
    // Only called on the server, while Pawn still holds the item.
    virtual void Drop(APawn* Pawn) PURE_VIRTUAL(AReedHoldable::Drop, );

private:
    static AReedHoldable* FindHeld(const APawn* Pawn, const UClass* Kind);
};
