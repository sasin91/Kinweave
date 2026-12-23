#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ReedWyrm.generated.h"

class APawn;
class USceneComponent;

// Rideable companion wyrm with procedural articulated wings and tail.
UCLASS()
class KINWEAVE_API AReedWyrm : public AActor
{
    GENERATED_BODY()

public:
    AReedWyrm();

    UPROPERTY(ReplicatedUsing = OnRep_Slot, BlueprintReadOnly, Category = "Windriding")
    int32 Slot = 0;

    void Initialize(int32 InSlot);
    APawn* GetRider() const;
    bool TryMount(APawn* Pawn);
    void Dismount(APawn* Pawn);

protected:
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
    UFUNCTION()
    void OnRep_Slot();

    void BuildVisuals();

    UPROPERTY()
    TObjectPtr<USceneComponent> Root;

    UPROPERTY()
    TObjectPtr<USceneComponent> BodyPivot;

    UPROPERTY()
    TObjectPtr<USceneComponent> LeftWing;

    UPROPERTY()
    TObjectPtr<USceneComponent> RightWing;

    UPROPERTY()
    TArray<TObjectPtr<USceneComponent>> TailSegments;

    bool bBuilt = false;
    float AnimTime = 0.f;
    float CurrentSweep = 52.f;
    float CurrentDihedral = 26.f;
    float CurrentWingPitch = 6.f;
    float CurrentBodyRoll = 0.f;
};
