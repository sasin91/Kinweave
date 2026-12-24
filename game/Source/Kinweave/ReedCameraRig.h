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
    void Update(USpringArmComponent* Arm, UCameraComponent* View, const FReedCameraState& State, float DeltaSeconds);
};
