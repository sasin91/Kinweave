#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "ReedCameraRig.generated.h"

class UCameraComponent;
class USpringArmComponent;

struct FReedCameraState
{
    bool bMounted = false;
    bool bFastFlight = false;
    bool bRunning = false;
};

// Local view feel. Never replicated: the server only needs the control rotation.
UCLASS()
class KINWEAVE_API UReedCameraRig : public UActorComponent
{
    GENERATED_BODY()

public:
    UReedCameraRig();

    void Update(USpringArmComponent* Arm, UCameraComponent* View, const FReedCameraState& State, float DeltaSeconds);

    // Positive notches move closer. Applies to whichever distance is in use, on foot or mounted.
    void AddZoom(float Notches);
    float GetTargetDistance(bool bMounted) const { return bMounted ? MountedDistance : FootDistance; }

private:
    float FootDistance;
    float MountedDistance;
    float BlendSpeed;
    float LagDistance = 0.f;
    float CutRemaining = 0.f;
    FVector LastLocation = FVector::ZeroVector;
    bool bHasLastLocation = false;
    bool bWasMounted = false;
};
