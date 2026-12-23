#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ReedBall.generated.h"

class APawn;
class UStaticMeshComponent;

UCLASS()
class KINWEAVE_API AReedBall : public AActor
{
    GENERATED_BODY()

public:
    AReedBall();

    UFUNCTION(BlueprintPure, Category = "Reedwake")
    APawn* GetHolder() const;

    bool TryRetrieve(APawn* Pawn);
    bool TryThrow(APawn* Pawn);
    bool TryKick(APawn* Pawn);
    void DropIfHeldBy(APawn* Pawn);

protected:
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void OnRep_AttachmentReplication() override;

private:
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UStaticMeshComponent> Sphere;

    double RaiseAt = 0;
    bool CanReachLooseBall(APawn* Pawn) const;
};
