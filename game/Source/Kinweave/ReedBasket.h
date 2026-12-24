#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ReedBasket.generated.h"

class APawn;
class UBoxComponent;
class USceneComponent;
class UStaticMeshComponent;

UENUM(BlueprintType)
enum class EReedBasketStage : uint8
{
    Empty,
    Gathered,
    Woven,
    Scored
};

UCLASS()
class KINWEAVE_API AReedBasket : public AActor
{
    GENERATED_BODY()

public:
    AReedBasket();

    UFUNCTION(BlueprintPure, Category = "Reedwake")
    EReedBasketStage GetStage() const { return Stage; }

    UFUNCTION(BlueprintPure, Category = "Reedwake")
    bool IsInReach(const APawn* Pawn) const;

    FVector RimCenter() const;
    void OnRimCrossing(int32 Slot, const FVector& Crossing, double BallRadius);
    void SetStage(EReedBasketStage InStage);
    void SetSaveStatus(bool bConnected, bool bOffline, bool bSaving);
    bool IsConnected() const { return (SaveStatus & Connected) != 0; }
    bool IsOffline() const { return (SaveStatus & Offline) != 0; }
    bool IsSaving() const { return (SaveStatus & Saving) != 0; }

protected:
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
    static constexpr uint8 Connected = 1;
    static constexpr uint8 Offline = 2;
    static constexpr uint8 Saving = 4;

    UPROPERTY(Replicated)
    uint8 SaveStatus = 0;

    UPROPERTY(ReplicatedUsing = OnRep_Stage)
    EReedBasketStage Stage = EReedBasketStage::Empty;

    UFUNCTION()
    void OnRep_Stage();

    UFUNCTION(NetMulticast, Unreliable)
    void ScatterSeeds();

    void BuildBasket();

    UPROPERTY()
    TObjectPtr<USceneComponent> FreshReed;

    UPROPERTY()
    TObjectPtr<USceneComponent> GoldenStrand;

    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> Seeds;

    UPROPERTY()
    TArray<TObjectPtr<UBoxComponent>> RimSegments;

    float PulseRemaining = 0.f;
};
