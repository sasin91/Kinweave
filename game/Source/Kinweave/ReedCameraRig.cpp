#include "ReedCameraRig.h"

#include "Camera/CameraComponent.h"
#include "GameFramework/SpringArmComponent.h"

void UReedCameraRig::Update(USpringArmComponent* Arm, UCameraComponent* View, const FReedCameraState& State, float DeltaSeconds)
{
    if (Arm)
    {
        const float TargetLength = State.bMounted ? 640.f : 395.f;
        Arm->TargetArmLength = FMath::FInterpTo(Arm->TargetArmLength, TargetLength, DeltaSeconds, 5.f);
    }
    if (View)
    {
        const float TargetFov = State.bMounted ? (State.bFastFlight ? 104.f : 94.f) : (State.bRunning ? 96.f : 90.f);
        View->SetFieldOfView(FMath::FInterpTo(View->FieldOfView, TargetFov, DeltaSeconds, 5.f));
    }
}
