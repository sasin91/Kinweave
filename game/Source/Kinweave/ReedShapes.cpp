#include "ReedShapes.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

UStaticMeshComponent* ReedShapes::Part(AActor* Owner, USceneComponent* Parent, const TCHAR* Mesh,
    FVector RelativeLocation, FVector Scale, FLinearColor Color, FRotator Rotation, bool bCastShadow)
{
    UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(Owner);
    Part->SetupAttachment(Parent);
    Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Part->SetCanEverAffectNavigation(false);
    Part->SetCastShadow(bCastShadow);
    Part->SetRelativeTransform(FTransform(Rotation, RelativeLocation, Scale));
    const FString Path = FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Mesh, Mesh);
    Part->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *Path));
    Part->RegisterComponent();
    if (UMaterialInstanceDynamic* Material = Part->CreateDynamicMaterialInstance(0,
        LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"))))
    {
        Material->SetVectorParameterValue(TEXT("Color"), Color);
    }
    return Part;
}
