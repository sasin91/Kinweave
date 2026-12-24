#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ReedClearing.h"
#include "ReedBall.generated.h"

class APawn;
class AReedBasket;
class AReedPlayer;
class UStaticMeshComponent;

UCLASS()
class KINWEAVE_API AReedBall : public AActor
{
    GENERATED_BODY()

public:
    AReedBall();

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Reedwake")
    EReedSurface CurrentSurface = EReedSurface::Grass;

    UFUNCTION(BlueprintPure, Category = "Reedwake")
    APawn* GetHolder() const;

    bool TryRetrieve(APawn* Pawn);
    bool TryThrow(AReedPlayer* Player, AReedBasket* Basket);
    bool TryKick(APawn* Pawn);
    bool IsSlowLooseBall(double MaxSpeed2D = 450.0, double MaxHeight = 75.0) const;
    bool TryCompanionTap(AActor* Companion, const FVector& ReturnPoint);
    void DropIfHeldBy(APawn* Pawn);

protected:
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void OnRep_AttachmentReplication() override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UStaticMeshComponent> Sphere;

    TWeakObjectPtr<AReedBasket> ShotBasket;
    int32 ShooterSlot = 0;
    FVector PreviousPosition = FVector::ZeroVector;

    double RaiseAt = 0;
    bool CanReachLooseBall(APawn* Pawn) const;
};
