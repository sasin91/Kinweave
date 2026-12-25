#include "ReedBasket.h"

#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Misc/App.h"
#include "Net/UnrealNetwork.h"
#include "ReedGameMode.h"
#include "ReedShapes.h"

namespace
{
    constexpr float SeedLifetime = 1.5f;
    constexpr double RimHeight = 65.0;
    constexpr double RimRadius = 54.0;
    constexpr double RimHalfThickness = 3.5;
}

AReedBasket::AReedBasket()
{
    bReplicates = true;
    bAlwaysRelevant = true;
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Basket")));

    // Keep feet outside the weave while letting a loose ball pass through the gap.
    USphereComponent* Rim = CreateDefaultSubobject<USphereComponent>(TEXT("Rim"));
    Rim->SetupAttachment(RootComponent);
    Rim->InitSphereRadius(52.f);
    Rim->SetRelativeLocation(FVector(0, 0, 32));
    Rim->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Rim->SetCollisionResponseToAllChannels(ECR_Ignore);
    Rim->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
    Rim->SetGenerateOverlapEvents(false);
    Rim->SetCanEverAffectNavigation(false);
    Rim->CanCharacterStepUpOn = ECB_No;

    // Match the ten woven panels. Only the raised lip deflects the ball, so it can roll back out.
    for (int32 I = 0; I < 10; ++I)
    {
        const FRotator Rotation(0, 261.0 + I * 36.0, 0);
        auto* Segment = CreateDefaultSubobject<UBoxComponent>(*FString::Printf(TEXT("Rim%d"), I));
        Segment->SetupAttachment(RootComponent);
        Segment->InitBoxExtent(FVector(RimHalfThickness, 19.5, 7.5));
        Segment->SetRelativeLocationAndRotation(Rotation.Vector() * RimRadius + FVector(0, 0, RimHeight), Rotation);
        Segment->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Segment->SetCollisionResponseToAllChannels(ECR_Ignore);
        Segment->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Block);
        Segment->SetGenerateOverlapEvents(false);
        Segment->SetCanEverAffectNavigation(false);
        RimSegments.Add(Segment);
    }
}

void AReedBasket::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AReedBasket, Stage);
    DOREPLIFETIME(AReedBasket, SaveStatus);
}

bool AReedBasket::IsInReach(const APawn* Pawn) const
{
    if (!IsValid(Pawn)) return false;
    const FVector Offset = Pawn->GetActorLocation() - GetActorLocation();
    return Offset.SizeSquared2D() <= FMath::Square(200.0) && FMath::Abs(Offset.Z) <= 150.0;
}

void AReedBasket::SetSaveStatus(bool bConnected, bool bOffline, bool bSaving)
{
    if (!HasAuthority()) return;
    const uint8 Flags = (bConnected ? Connected : 0) | (bOffline ? Offline : 0) | (bSaving ? Saving : 0);
    if (SaveStatus == Flags) return;
    SaveStatus = Flags;
    ForceNetUpdate();
}

void AReedBasket::SetStage(EReedBasketStage InStage)
{
    if (!HasAuthority() || Stage == InStage) return;
    Stage = InStage;
    OnRep_Stage();
    ForceNetUpdate();
}

void AReedBasket::BeginPlay()
{
    Super::BeginPlay();
    if (GetNetMode() != NM_DedicatedServer && FApp::CanEverRender())
    {
        BuildBasket();
    }
    OnRep_Stage();
}

void AReedBasket::OnRep_Stage()
{
    const bool bWoven = Stage >= EReedBasketStage::Woven;
    if (FreshReed) FreshReed->SetVisibility(Stage == EReedBasketStage::Gathered, true);
    if (GoldenStrand) GoldenStrand->SetVisibility(bWoven, true);
    for (UBoxComponent* Segment : RimSegments)
    {
        Segment->SetCollisionEnabled(bWoven ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
    }
}

void AReedBasket::BuildBasket()
{
    using ReedShapes::Part;
    const FLinearColor Bark(.26f, .11f, .04f);
    const FLinearColor Rush(.65f, .35f, .1f);
    const FLinearColor Gold(1.f, .69f, .04f);
    const FLinearColor Blue(.02f, .22f, .92f);
    const FLinearColor Sky(.24f, .8f, 1.f);

    // A forked blue pennant above the meadow, with a pale diamond on both faces.
    const FVector Mast(64, -50, 0);
    Part(this, RootComponent, TEXT("Cylinder"), Mast + FVector(0, 0, 145), FVector(.1, .1, 2.9), Bark);
    Part(this, RootComponent, TEXT("Sphere"), Mast + FVector(0, 0, 290), FVector(.16), Gold);
    Part(this, RootComponent, TEXT("Cube"), Mast + FVector(0, -40, 240), FVector(.04, .8, .8), Blue);
    Part(this, RootComponent, TEXT("Cube"), Mast + FVector(0, -40, 240), FVector(.05, .3, .3), Sky, FRotator(0, 0, 45));
    for (int32 Side : {-1, 1})
    {
        Part(this, RootComponent, TEXT("Cube"), Mast + FVector(0, -99, 240 + Side * 24),
            FVector(.04, .49, .24), Blue, FRotator(0, 0, Side * 14));
    }

    FreshReed = NewObject<USceneComponent>(this, TEXT("FreshReed"));
    FreshReed->SetupAttachment(RootComponent);
    FreshReed->RegisterComponent();
    GoldenStrand = NewObject<USceneComponent>(this, TEXT("GoldenStrand"));
    GoldenStrand->SetupAttachment(RootComponent);
    GoldenStrand->RegisterComponent();

    // Flared uprights and alternating over/under bands. Keep a gap facing camp.
    Part(this, RootComponent, TEXT("Cylinder"), FVector(0, 0, 6), FVector(.92, .92, .12), Bark);
    for (int32 I = 0; I < 10; ++I)
    {
        const double Yaw = 243.0 + I * 36.0;
        const FVector Radial = FRotator(0, Yaw, 0).Vector();
        Part(this, RootComponent, TEXT("Cube"), Radial * 49 + FVector(0, 0, 40),
            FVector(.07, .08, .74), Bark, FRotator(-14, Yaw, 0));
        // Leave the opening for the little one under a continuous golden rim.
        const FVector Mid = FRotator(0, Yaw + 18, 0).Vector();
        for (int32 Row = I == 9 ? 2 : 0; Row < 3; ++Row)
        {
            const bool bTop = Row == 2;
            const double Tilt = ((Row + I) % 2 == 0) ? 7.0 : -7.0;
            Part(this, bTop ? GoldenStrand.Get() : GetRootComponent(), TEXT("Cube"),
                Mid * (bTop ? RimRadius : 42 + Row * 6) + FVector(0, 0, bTop ? RimHeight : 19 + Row * 23),
                FVector(.07, .31 + Row * .04, .15), bTop ? Gold : Rush, FRotator(0, Yaw + 18, Tilt));
        }
    }

    for (int32 I = -1; I <= 1; ++I)
    {
        const FRotator Tilt(-22, I * 48.0, 0);
        const FVector Up = Tilt.RotateVector(FVector::UpVector);
        Part(this, FreshReed, TEXT("Cylinder"), Up * 64, FVector(.055, .055, 1.25), Rush, Tilt);
        Part(this, FreshReed, TEXT("Sphere"), Up * 125, FVector(.15, .15, .44), Gold, Tilt);
    }
    for (int32 I = 0; I < 2; ++I)
    {
        Part(this, GoldenStrand, TEXT("Cube"), FVector(-26 * I, -57 + 6 * I, 46),
            FVector(.1, .05, .55), I ? Gold : Sky, FRotator(0, 0, -15));
    }
    for (int32 I = 0; I < 12; ++I)
    {
        UStaticMeshComponent* Seed = Part(this, RootComponent, TEXT("Sphere"), FVector::ZeroVector,
            FVector(.09, .09, .16), Gold, FRotator::ZeroRotator, false);
        Seed->SetVisibility(false);
        Seeds.Add(Seed);
    }
}

FVector AReedBasket::RimCenter() const
{
    return GetActorLocation() + FVector(0, 0, RimHeight);
}

void AReedBasket::OnRimCrossing(int32 Slot, const FVector& Crossing, double BallRadius)
{
    if (!HasAuthority() || Stage < EReedBasketStage::Woven) return;
    if (FVector::Dist2D(Crossing, RimCenter()) + BallRadius > RimRadius - RimHalfThickness) return;

    ScatterSeeds();
    if (Stage == EReedBasketStage::Woven)
    {
        if (auto* Mode = GetWorld()->GetAuthGameMode<AReedGameMode>()) Mode->OnBasketScored(Slot);
    }
}

void AReedBasket::ScatterSeeds_Implementation()
{
    UE_LOG(LogTemp, Display, TEXT("ReedBasket seeds"));
    PulseRemaining = SeedLifetime;
    SetActorTickEnabled(true);
    for (UStaticMeshComponent* Seed : Seeds) Seed->SetVisibility(true);
}

void AReedBasket::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (PulseRemaining <= 0.f) return;
    PulseRemaining = FMath::Max(0.f, PulseRemaining - DeltaSeconds);
    const float T = 1.f - PulseRemaining / SeedLifetime;
    for (int32 I = 0; I < Seeds.Num(); ++I)
    {
        const float Angle = I * 2.4f + T * 5.f;
        const float Radius = 22.f + T * (55.f + 15.f * (I % 4));
        const float Height = 68.f + FMath::Sin(T * UE_PI * .7f) * (110.f + 24.f * (I % 5));
        Seeds[I]->SetRelativeLocation(FVector(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius, Height));
        Seeds[I]->SetRelativeScale3D(FVector(.09, .09, .16) * (1.f - T * T));
        if (PulseRemaining <= 0.f) Seeds[I]->SetVisibility(false);
    }
    if (PulseRemaining <= 0.f)
    {
        SetActorTickEnabled(false);
    }
}
