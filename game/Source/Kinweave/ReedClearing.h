#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ReedClearing.generated.h"

// A single replicated anchor builds the same placeholder landscape on each peer.
UCLASS()
class AReedClearing : public AActor
{
    GENERATED_BODY()

public:
    AReedClearing();

protected:
    virtual void BeginPlay() override;
};
