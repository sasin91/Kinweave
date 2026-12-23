#include "ReedClearing.h"

#include "Components/BoxComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "ReedShapes.h"

AReedClearing::AReedClearing()
{
    bReplicates = true;
    bAlwaysRelevant = true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Clearing")));
    UBoxComponent* Ground = CreateDefaultSubobject<UBoxComponent>(TEXT("Ground"));
    Ground->SetupAttachment(RootComponent);
    Ground->InitBoxExtent(FVector(2300, 2300, 25));
    Ground->SetRelativeLocation(FVector(0, 0, -25));
    Ground->SetCollisionProfileName(TEXT("BlockAll"));

    // A low bank keeps the partners in the clearing without blocking throws above it.
    for (int32 Side = 0; Side < 24; ++Side)
    {
        const FRotator Turn(0, 15.f * Side, 0);
        const FName Name(*FString::Printf(TEXT("Bank%d"), Side));
        UBoxComponent* Bank = CreateDefaultSubobject<UBoxComponent>(Name);
        Bank->SetupAttachment(RootComponent);
        Bank->InitBoxExtent(FVector(45, 255, 75));
        Bank->SetRelativeLocationAndRotation(Turn.Vector() * 1850 + FVector(0, 0, 65), Turn);
        Bank->SetCollisionProfileName(TEXT("BlockAll"));
    }
}

void AReedClearing::BeginPlay()
{
    Super::BeginPlay();
    if (GetNetMode() == NM_DedicatedServer || !FApp::CanEverRender())
    {
        return;
    }

    auto* Sun = NewObject<UDirectionalLightComponent>(this);
    Sun->SetMobility(EComponentMobility::Movable);
    Sun->SetWorldRotation(FRotator(-38, 42, 0));
    Sun->SetIntensity(4.f);
    Sun->SetLightColor(FLinearColor(1.f, .84f, .65f));
    Sun->SetAtmosphereSunLight(true);
    Sun->RegisterComponent();
    NewObject<USkyAtmosphereComponent>(this)->RegisterComponent();
    auto* Sky = NewObject<USkyLightComponent>(this);
    Sky->SetMobility(EComponentMobility::Movable);
    Sky->SetIntensity(0.7f);
    Sky->RegisterComponent();
    auto* Mist = NewObject<UExponentialHeightFogComponent>(this);
    Mist->SetFogDensity(.035f);
    Mist->SetFogInscatteringColor(FLinearColor(.51f, .69f, .78f));
    Mist->RegisterComponent();

    using ReedShapes::Part;
    Part(this, RootComponent, TEXT("Cylinder"), FVector(0, 0, -26), FVector(79, 79, .5), FLinearColor(.18f,.34f,.15f));
    Part(this, RootComponent, TEXT("Cylinder"), FVector(0, 0, -10), FVector(35, 35, .2), FLinearColor(.22f,.39f,.13f));
    FRandomStream Seeds(614);
    for (int32 Side = 0; Side < 24; ++Side)
    {
        const FRotator Turn(0, 15.f * Side, 0);
        const FVector Out = Turn.Vector();
        const FVector Across = Turn.RotateVector(FVector::RightVector);
        const FVector Bank = Out * 1870;
        Part(this, RootComponent, TEXT("Sphere"), Bank, FVector(3.0, 7.6, 3.2), FLinearColor(.2f,.37f,.18f), Turn);
        Part(this, RootComponent, TEXT("Sphere"), Out * Seeds.FRandRange(3500, 4800),
            FVector(30, 37, Seeds.FRandRange(5, 15)), FLinearColor(.08f,.23f,.23f), Turn);

        const FVector Trunk = Out * Seeds.FRandRange(2050, 2670);
        const float Height = Seeds.FRandRange(280, 560);
        Part(this, RootComponent, TEXT("Cylinder"), Trunk + FVector(0, 0, Height / 2),
            FVector(1.26, 1.26, (Height + 80) / 100), FLinearColor(.18f,.084f,.044f));
        for (int32 Layer = 0; Layer < 3; ++Layer)
        {
            const FVector Crown = Trunk + Across * (Layer - 1) * 145 + FVector(0, 0, Height + (Layer % 2) * 130);
            Part(this, RootComponent, TEXT("Sphere"), Crown, FVector(4.5, 4.2, 3.6),
                Layer == 1 ? FLinearColor(.46f,.61f,.16f) : FLinearColor(.13f,.39f,.17f));
        }
        for (int32 Reed = -1; Reed <= 1; ++Reed)
        {
            const FVector Stem = Out * Seeds.FRandRange(1550, 1680) + Across * (Reed * 30 + 70);
            const float Length = Seeds.FRandRange(65, 145);
            Part(this, RootComponent, TEXT("Cylinder"), Stem + FVector(0, 0, Length / 2),
                FVector(.061, .061, Length / 100), FLinearColor(.37f,.41f,.085f));
            Part(this, RootComponent, TEXT("Sphere"), Stem + FVector(0, 0, Length),
                FVector(.15, .15, .38), FLinearColor(.86f,.47f,.12f));
        }
    }
}
