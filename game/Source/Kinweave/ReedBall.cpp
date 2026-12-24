#include "ReedBall.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"
#include "Net/UnrealNetwork.h"
#include "ReedBasket.h"
#include "ReedPlayer.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    constexpr float AirDamping = 0.65f;
}

AReedBall::AReedBall()
{
    bReplicates = true;
    SetReplicateMovement(true);
    PrimaryActorTick.bCanEverTick = true;

    Sphere = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Ball"));
    SetRootComponent(Sphere);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Shape(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    Sphere->SetStaticMesh(Shape.Object);
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Surface(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    Sphere->SetMaterial(0, Surface.Object);
    Sphere->SetRelativeScale3D(FVector(0.56));
    Sphere->SetCollisionProfileName(TEXT("PhysicsActor"));
    Sphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
    Sphere->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
    Sphere->SetLinearDamping(AirDamping);
    Sphere->SetAngularDamping(1.3f);
    Sphere->SetUseCCD(true);
    Sphere->SetSimulatePhysics(true);
}

void AReedBall::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AReedBall, CurrentSurface);
}

void AReedBall::BeginPlay()
{
    Super::BeginPlay();
    if (GetNetMode() != NM_DedicatedServer && FApp::CanEverRender())
    {
        if (UMaterialInterface* SurfMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_ReedSurface.M_ReedSurface")))
        {
            UTexture2D* RushTex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Textures/T_WovenRush.T_WovenRush"));
            UTexture2D* RushNorm = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Textures/T_WovenRush_N.T_WovenRush_N"));
            if (RushTex && RushNorm)
            {
                if (UMaterialInstanceDynamic* MID = Sphere->CreateDynamicMaterialInstance(0, SurfMat))
                {
                    MID->SetTextureParameterValue(TEXT("BaseColorTex"), RushTex);
                    MID->SetTextureParameterValue(TEXT("NormalTex"), RushNorm);
                    MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.0f, 0.56f, 0.16f));
                    MID->SetScalarParameterValue(TEXT("UVScale"), 2.0f);
                    MID->SetScalarParameterValue(TEXT("NormalStrength"), 0.88f);
                    MID->SetScalarParameterValue(TEXT("Roughness"), 0.72f);
                    MID->SetScalarParameterValue(TEXT("Specular"), 0.40f);
                    SetActorTickEnabled(HasAuthority());
                    return;
                }
            }
        }
    }
    Sphere->SetColorParameterValueOnMaterials(TEXT("Color"), FLinearColor(1.f, 0.34f, 0.025f));
    SetActorTickEnabled(HasAuthority());
}

APawn* AReedBall::GetHolder() const
{
    return Cast<APawn>(GetAttachParentActor());
}

void AReedBall::OnRep_AttachmentReplication()
{
    // A joining client can receive a held ball before its first physics update.
    if (GetAttachmentReplication().AttachParent)
    {
        Sphere->SetSimulatePhysics(false);
    }
    Super::OnRep_AttachmentReplication();
}

bool AReedBall::CanReachLooseBall(APawn* Pawn) const
{
    if (!HasAuthority() || !Pawn || GetHolder() ||
        FVector::DistSquared(Pawn->GetActorLocation(), GetActorLocation()) > FMath::Square(210.0))
    {
        return false;
    }
    FCollisionQueryParams Query(SCENE_QUERY_STAT(BallReach), false, Pawn);
    Query.AddIgnoredActor(this);
    return !GetWorld()->LineTraceTestByChannel(Pawn->GetActorLocation(), GetActorLocation(), ECC_Visibility, Query);
}

bool AReedBall::TryRetrieve(APawn* Pawn)
{
    if (!CanReachLooseBall(Pawn))
    {
        return false;
    }

    ShotBasket.Reset();
    Sphere->SetSimulatePhysics(false);
    if (!AttachToActor(Pawn, FAttachmentTransformRules::SnapToTargetNotIncludingScale))
    {
        Sphere->SetSimulatePhysics(true);
        return false;
    }
    SetActorRelativeLocation(FVector(80, 0, -55));
    RaiseAt = GetWorld()->GetTimeSeconds() + 0.4;
    ForceNetUpdate();
    return true;
}

void AReedBall::DropIfHeldBy(APawn* Pawn)
{
    if (HasAuthority() && Pawn && GetHolder() == Pawn)
    {
        RaiseAt = 0;
        DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
        Sphere->SetSimulatePhysics(true);
        Sphere->SetPhysicsLinearVelocity(FVector::ZeroVector);
        Sphere->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
        ForceNetUpdate();
    }
}

bool AReedBall::TryThrow(AReedPlayer* Player, AReedBasket* Basket)
{
    if (!HasAuthority() || !Player || GetHolder() != Player || RaiseAt > 0) return false;

    DropIfHeldBy(Player);
    Sphere->SetLinearDamping(AirDamping); // A held ball can still have the damping of a rush mat.
    const double Pitch = FRotator::NormalizeAxis(Player->GetControlRotation().Pitch);
    const double Yaw = Player->GetControlRotation().Yaw; // The body may still be turning to match.
    FVector Velocity = FRotator(FMath::Clamp(Pitch + 22.0, 5.0, 55.0), Yaw, 0).Vector() * 1120.0;
    if (Basket && Basket->GetStage() >= EReedBasketStage::Woven)
    {
        ShotBasket = Basket;
        ShooterSlot = Player->Slot;
        PreviousPosition = GetActorLocation();

        // A facing toss gets a high arc. Once released, only Chaos moves the ball.
        const FVector ToRim = Basket->RimCenter() - Player->GetActorLocation();
        const double Distance = ToRim.Size2D();
        const double Angle = FRotator::NormalizeAxis(Yaw - ToRim.Rotation().Yaw);
        if (Distance >= 200.0 && Distance <= 1050.0 && FMath::Abs(Angle) <= 12.0
            && Pitch >= -25.0 && Pitch <= 20.0 && FMath::Abs(ToRim.Z) < 150.0)
        {
            // Solve for launch velocity under gravity and linear drag. Keep some lateral aim error.
            const double Time = 0.9 + Distance * 0.0007;
            constexpr double Drag = AirDamping;
            const double Travel = (1.0 - FMath::Exp(-Drag * Time)) / Drag;
            const FVector Terminal(0, 0, GetWorld()->GetGravityZ() / Drag);
            const FVector Offset = FRotationMatrix(FRotator(0, Yaw, 0)).GetUnitAxis(EAxis::Y) * (Angle * 1.8);
            Velocity = (Basket->RimCenter() + Offset - PreviousPosition - Terminal * Time) / Travel + Terminal;
        }
    }
    Sphere->AddImpulse(Velocity, NAME_None, true);
    return true;
}

bool AReedBall::TryKick(APawn* Pawn)
{
    if (!CanReachLooseBall(Pawn))
    {
        return false;
    }
    ShotBasket.Reset();
    const FVector Direction = FRotator(0, Pawn->GetControlRotation().Yaw, 0).Vector();
    const FVector TargetVelocity = Direction * 960.0 + FVector::UpVector * 195.0;
    Sphere->AddImpulse(TargetVelocity - Sphere->GetPhysicsLinearVelocity(), NAME_None, true);
    ForceNetUpdate();
    return true;
}

bool AReedBall::IsSlowLooseBall(double MaxSpeed2D, double MaxHeight) const
{
    if (!HasAuthority() || GetHolder() || GetActorLocation().Z > MaxHeight)
    {
        return false;
    }
    const FVector Vel = Sphere->GetPhysicsLinearVelocity();
    return Vel.Size2D() <= MaxSpeed2D && FMath::Abs(Vel.Z) <= 180.0;
}

bool AReedBall::TryCompanionTap(AActor* Companion, const FVector& ReturnPoint)
{
    if (!HasAuthority() || !IsValid(Companion) || GetHolder())
    {
        return false;
    }
    if (FVector::Dist2D(Companion->GetActorLocation(), GetActorLocation()) > 160.0)
    {
        return false;
    }
    if (GetActorLocation().Z > 85.0 || Sphere->GetPhysicsLinearVelocity().Size2D() > 500.0)
    {
        return false;
    }
    ShotBasket.Reset();
    const FVector ToReturn(ReturnPoint.X - GetActorLocation().X, ReturnPoint.Y - GetActorLocation().Y, 0.0);
    const FVector Dir = ToReturn.IsNearlyZero(10.0)
        ? FVector(Companion->GetActorForwardVector().X, Companion->GetActorForwardVector().Y, 0.0).GetSafeNormal()
        : ToReturn.GetSafeNormal();
    Sphere->AddImpulse((Dir * 540.0 + FVector::UpVector * 115.0) - Sphere->GetPhysicsLinearVelocity(), NAME_None, true);
    ForceNetUpdate();
    return true;
}

void AReedBall::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (GetHolder())
    {
        if (RaiseAt > 0 && GetWorld()->GetTimeSeconds() >= RaiseAt)
        {
            SetActorRelativeLocation(FVector(56, 0, 20));
            RaiseAt = 0;
            ForceNetUpdate();
        }
        return;
    }

    const FVector Position = GetActorLocation();
    if (ShotBasket.IsValid())
    {
        // Sweep across the rim plane so a fast throw cannot skip the opening between ticks.
        const double Height = ShotBasket->RimCenter().Z;
        if (Position.Z <= Height)
        {
            if (PreviousPosition.Z > Height)
            {
                const double T = (PreviousPosition.Z - Height) / (PreviousPosition.Z - Position.Z);
                ShotBasket->OnRimCrossing(ShooterSlot, FMath::Lerp(PreviousPosition, Position, T),
                    Sphere->Bounds.SphereRadius);
            }
            ShotBasket.Reset();
        }
        PreviousPosition = Position;
    }
    EReedSurface NewSurface = EReedSurface::Grass;
    if (Position.Z <= 55.0)
    {
        NewSurface = AReedClearing::SurfaceAt(GetWorld(), Position);
        switch (NewSurface)
        {
        case EReedSurface::Clay:
            Sphere->SetLinearDamping(0.18f);
            break;
        case EReedSurface::Shallows:
        {
            Sphere->SetLinearDamping(1.4f);
            const bool bSurge = !AReedClearing::IsFord(Position) && AReedClearing::IsSurgeActive(GetWorld()->GetTimeSeconds());
            const double TargetY = bSurge ? 260.0 : 120.0;
            const double Mult = bSurge ? 4.0 : 2.5;
            const FVector Vel = Sphere->GetPhysicsLinearVelocity();
            const double DeltaY = FMath::Clamp(TargetY - Vel.Y, -60.0, TargetY);
            Sphere->AddImpulse(FVector(0.0, DeltaY * DeltaSeconds * Mult, 0.0), NAME_None, true);
            break;
        }
        case EReedSurface::Mat:
            Sphere->SetLinearDamping(5.5f);
            break;
        case EReedSurface::Grass:
        default:
            Sphere->SetLinearDamping(AirDamping);
            break;
        }
    }
    else
    {
        Sphere->SetLinearDamping(AirDamping);
    }
    if (CurrentSurface != NewSurface)
    {
        CurrentSurface = NewSurface;
        ForceNetUpdate();
    }

    if (Position.SizeSquared2D() > FMath::Square(2400.0) || Position.Z < 0)
    {
        ShotBasket.Reset();
        SetActorLocation(FVector(0, 0, 35), false, nullptr, ETeleportType::ResetPhysics);
        CurrentSurface = EReedSurface::Grass;
        ForceNetUpdate();
    }
}
