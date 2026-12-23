#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ReedForage.generated.h"

class APawn;
class USceneComponent;
class UStaticMeshComponent;

UCLASS()
class KINWEAVE_API AReedForage : public AActor
{
    GENERATED_BODY()
public:
    AReedForage();
    virtual void Tick(float DeltaSeconds) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    UPROPERTY(ReplicatedUsing = OnRep_VisualState, BlueprintReadOnly, Category = "Reedwake")
    bool bAvailable = true;

    UPROPERTY(ReplicatedUsing = OnRep_VisualState, BlueprintReadOnly, Category = "Reedwake")
    bool bHighlighted = false;

    bool TryGather(APawn* Pawn);
    void SetHighlighted(bool bInHighlighted);

protected:
    virtual void BeginPlay() override;

private:
    UFUNCTION()
    void OnRep_VisualState();

    void ApplyVisualState();

    UPROPERTY()
    TObjectPtr<USceneComponent> ReedGroup;

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> Beacon;

    double RespawnAt = 0.0;
};
