#include "ReedBall.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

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
    Sphere->SetLinearDamping(0.65f);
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

bool AReedBall::TryThrow(APawn* Pawn)
{
    if (!HasAuthority() || !Pawn || GetHolder() != Pawn || RaiseAt > 0)
    {
        return false;
    }
    DropIfHeldBy(Pawn);
    const double Pitch = FMath::Clamp(FRotator::NormalizeAxis(Pawn->GetControlRotation().Pitch) + 22.0, 5.0, 55.0);
    const FVector Aim = FRotator(Pitch, Pawn->GetActorRotation().Yaw, 0).Vector();
    Sphere->AddImpulse(Aim * 1120.0, NAME_None, true);
    return true;
}

bool AReedBall::TryKick(APawn* Pawn)
{
    if (!CanReachLooseBall(Pawn))
    {
        return false;
    }
    const FVector Direction = Pawn->GetActorForwardVector();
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
            Sphere->SetLinearDamping(0.65f);
            break;
        }
    }
    else
    {
        Sphere->SetLinearDamping(0.65f);
    }
    if (CurrentSurface != NewSurface)
    {
        CurrentSurface = NewSurface;
        ForceNetUpdate();
    }

    if (Position.SizeSquared2D() > FMath::Square(2400.0) || Position.Z < 0)
    {
        SetActorLocation(FVector(0, 0, 35), false, nullptr, ETeleportType::ResetPhysics);
        CurrentSurface = EReedSurface::Grass;
        ForceNetUpdate();
    }
}
