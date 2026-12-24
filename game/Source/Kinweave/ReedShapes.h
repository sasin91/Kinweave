#pragma once

#include "CoreMinimal.h"

class UStaticMeshComponent;

namespace ReedShapes
{
    UStaticMeshComponent* Part(AActor* Owner, USceneComponent* Parent, const TCHAR* Mesh,
        FVector RelativeLocation, FVector Scale, FLinearColor Color,
        FRotator Rotation = FRotator::ZeroRotator, bool bCastShadow = true);
}
