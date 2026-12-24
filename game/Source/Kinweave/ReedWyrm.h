#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ReedWyrm.generated.h"

class APawn;
class USceneComponent;

UENUM(BlueprintType)
enum class EReedDashQuirk : uint8
{
    AeroBarrelRoll,
    BarrelRoll
};

USTRUCT(BlueprintType)
struct FReedWyrmProfile
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) FString Name;
    UPROPERTY(BlueprintReadOnly) FString TraitName;
    UPROPERTY(BlueprintReadOnly) FString TraitDesc;
    UPROPERTY(BlueprintReadOnly) FString QuirkName;
    UPROPERTY(BlueprintReadOnly) FString QuirkDesc;
    UPROPERTY(BlueprintReadOnly) EReedDashQuirk DashQuirk = EReedDashQuirk::AeroBarrelRoll;
    UPROPERTY(BlueprintReadOnly) int32 SpeedStat = 8;
    UPROPERTY(BlueprintReadOnly) int32 LiftStat = 8;
    UPROPERTY(BlueprintReadOnly) int32 AgilityStat = 8;
    UPROPERTY(BlueprintReadOnly) int32 VigorStat = 8;
};

// Rideable companion wyrm with procedural articulated wings, neck, saddle, and tail.
UCLASS()
class KINWEAVE_API AReedWyrm : public AActor
{
    GENERATED_BODY()

public:
    static constexpr float DashQuirkDuration = 0.65f;
    static void ComputeDashQuirk(
        EReedDashQuirk Quirk,
        float DashTimer,
        FVector& OutLocalOffset,
        FQuat& OutQuirkQuat);

    AReedWyrm();

    UPROPERTY(ReplicatedUsing = OnRep_Slot, BlueprintReadOnly, Category = "Windriding")
    int32 Slot = 0;

    void Initialize(int32 InSlot);
    FReedWyrmProfile GetProfile() const;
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
    TObjectPtr<USceneComponent> NeckPivot;

    UPROPERTY()
    TObjectPtr<USceneComponent> JawPivot;

    UPROPERTY()
    TObjectPtr<USceneComponent> ForeLegsPivot;

    UPROPERTY()
    TObjectPtr<USceneComponent> HindLegsPivot;

    UPROPERTY()
    TObjectPtr<USceneComponent> LeftWing;

    UPROPERTY()
    TObjectPtr<USceneComponent> RightWing;

    UPROPERTY()
    TObjectPtr<USceneComponent> LeftOuterWing;

    UPROPERTY()
    TObjectPtr<USceneComponent> RightOuterWing;

    UPROPERTY()
    TArray<TObjectPtr<USceneComponent>> TailSegments;

    bool bBuilt = false;
    float AnimTime = 0.f;
    float CurrentSweep = 52.f;
    float CurrentDihedral = 26.f;
    float CurrentWingPitch = 6.f;
    float CurrentOuterSweep = 18.f;
    float CurrentOuterDihedral = 16.f;
    float CurrentOuterPitch = 0.f;
    float CurrentBodyPitch = 0.f;
    float CurrentBodyRoll = 0.f;
    float CurrentNeckYaw = 0.f;
    float CurrentNeckPitch = 0.f;
    float CurrentLegTuckPitch = 0.f;
    float CurrentJawPitch = 0.f;
};
