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

class UAudioComponent;
class USceneComponent;
class UStaticMeshComponent;

// A single replicated anchor builds the same placeholder landscape on each peer.
UCLASS()
class KINWEAVE_API AReedClearing : public AActor
{
    GENERATED_BODY()

public:
    AReedClearing();
    void OnHornHeard() { HornRemaining = 4.f; }
    void OnInstrumentHeard(const FVector& At);

    static EReedSurface SurfaceAt(UWorld* World, const FVector& Location);
    static FReedWind WindAt(const FVector& Location);
    static bool IsFord(const FVector& Location);
    static bool IsSurgeWarning(double TimeSeconds);
    static bool IsSurgeActive(double TimeSeconds);

protected:
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;

private:
    void UpdateWindAudio(float DeltaSeconds);

    UPROPERTY(VisibleAnywhere, Category = "Reedwake|Wind")
    TObjectPtr<UAudioComponent> MeadowBreeze;

    UPROPERTY(VisibleAnywhere, Category = "Reedwake|Wind")
    TObjectPtr<UAudioComponent> RidgeWind;

    UPROPERTY(VisibleAnywhere, Category = "Reedwake|Music")
    TObjectPtr<UAudioComponent> Homewind;

    float QuietSeconds = 18.f;
    float HornRemaining = 0.f;
    float MusicGain = 1.f;
    float JamRemaining = 0.f;
    float JamGain = 1.f;
    float WindExposure = 0.f;
    bool bPlayingWind = false;

    struct FThermalRingAnim
    {
        TWeakObjectPtr<USceneComponent> Pivot;
        double BaseX = 0.0;
        double BaseY = 0.0;
        double HeightOffset = 0.0;
        float SpinDegPerSec = 18.f;
    };

    struct FWindRibbonAnim
    {
        TWeakObjectPtr<UStaticMeshComponent> Mesh;
        FVector BasePos = FVector::ZeroVector;
        float Phase = 0.f;
        float BaseYaw = 0.f;
    };

    struct FPennantAnim
    {
        TWeakObjectPtr<UStaticMeshComponent> Mesh;
        float Phase = 0.f;
    };

    struct FRiverStreakAnim
    {
        TWeakObjectPtr<UStaticMeshComponent> Mesh;
        double BaseX = 0.0;
        double Y = 0.0;
        double Z = 3.05;
    };

    TArray<FThermalRingAnim> ThermalRings;
    TArray<FWindRibbonAnim> WindRibbons;
    TArray<FPennantAnim> Pennants;
    TArray<FRiverStreakAnim> RiverStreaks;
    TWeakObjectPtr<class APostProcessVolume> ViewSettings;
    TWeakObjectPtr<USceneComponent> FjordShipPivot;
    double VisualTime = 0.0;
};
