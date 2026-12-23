#include "ReedCreature.h"
#include "ReedBall.h"
#include "ReedShapes.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Misc/App.h"
#include "Net/UnrealNetwork.h"

AReedCreature::AReedCreature()
{
    PrimaryActorTick.bCanEverTick = true;
    bReplicates = true;
    SetReplicateMovement(true);
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
    Body = CreateDefaultSubobject<USceneComponent>(TEXT("Body"));
    Body->SetupAttachment(GetRootComponent());
}

void AReedCreature::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AReedCreature, Slot);
    DOREPLIFETIME(AReedCreature, Reaction);
    DOREPLIFETIME(AReedCreature, Target);
}

void AReedCreature::BeginPlay()
{
    Super::BeginPlay();
    BuildShape();
}

void AReedCreature::Initialize(int32 InSlot)
{
    if (!HasAuthority() || Slot || (InSlot != 1 && InSlot != 2)) return;
    Slot = InSlot;
    Home = GetActorLocation();
    SetActorRotation((-Home).Rotation());
    OnRep_Slot();
    ForceNetUpdate();
}

void AReedCreature::OnRep_Slot()
{
    if (HasActorBegunPlay()) BuildShape();
}

FString AReedCreature::React(const FString& Action, AActor* Ball, bool bHasInspected, AActor* InReturnTarget)
{
    if (!HasAuthority() || !Slot || !IsValid(Ball)) return TEXT("ignore");

    CrouchRemaining = 0.f;
    bTappedThisChase = false;
    ReturnTarget = InReturnTarget;

    const bool bPip = Slot == 1;
    if (Action == TEXT("retrieve") && FVector::Dist2D(GetActorLocation(), Ball->GetActorLocation()) <= 280.)
    {
        Reaction = bPip ? TEXT("nudge") : TEXT("inspect");
        Remaining = bPip ? 0.75f : 1.15f;
    }
    else if ((Action == TEXT("throw") || Action == TEXT("kick")) && (bPip || bHasInspected))
    {
        Reaction = TEXT("chase");
        Remaining = 4.f;
    }
    else
    {
        Reaction = TEXT("ignore");
        Remaining = 0.65f;
    }
    Target = Reaction == TEXT("ignore") ? nullptr : Ball;
    ForceNetUpdate();
    return Reaction;
}

void AReedCreature::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!Slot) return;
    if (HasAuthority()) Move(DeltaSeconds);
    if (!Plumes.IsEmpty()) Pose(DeltaSeconds);
}

void AReedCreature::Move(float DeltaSeconds)
{
    if (Reaction == TEXT("crouch"))
    {
        AReedBall* Ball = Cast<AReedBall>(Target);
        if (!IsValid(Ball) || Ball->GetHolder() ||
            FVector::Dist2D(GetActorLocation(), Ball->GetActorLocation()) > 170.0 ||
            !Ball->IsSlowLooseBall(TapSlowSpeed + 50.0, 85.0))
        {
            Reaction = TEXT("idle");
            Target = nullptr;
            Remaining = 0.f;
            CrouchRemaining = 0.f;
            ForceNetUpdate();
            return;
        }

        const FVector Here = GetActorLocation();
        const FVector ReturnPoint = ReturnTarget.IsValid() ? ReturnTarget->GetActorLocation() : Home;
        const FVector Goal = Ball->GetActorLocation().GetClampedToMaxSize2D(1800.);
        const FVector ToGoal(Goal.X - Here.X, Goal.Y - Here.Y, 0.);
        const double Distance = ToGoal.Size();
        const FVector ToReturn(ReturnPoint.X - Here.X, ReturnPoint.Y - Here.Y, 0.);
        const FRotator Facing = ToReturn.IsNearlyZero(1.0) ? GetActorRotation() : ToReturn.Rotation();
        FVector NextLoc = Here;
        if (Distance >= 0.5)
        {
            const double MaxStep = ChaseSpeed * DeltaSeconds;
            const double Step = FMath::Clamp(Distance - 70., -MaxStep, MaxStep);
            NextLoc = Here + ToGoal * (Step / Distance);
        }
        SetActorLocationAndRotation(NextLoc, Facing);

        CrouchRemaining -= DeltaSeconds;
        if (CrouchRemaining <= 0.f)
        {
            CrouchRemaining = 0.f;
            if (Ball->TryCompanionTap(this, ReturnPoint))
            {
                bTappedThisChase = true;
                Reaction = TEXT("tap");
                Remaining = 0.45f;
                Target = nullptr;
                ForceNetUpdate();
            }
            else
            {
                Reaction = TEXT("idle");
                Target = nullptr;
                Remaining = 0.f;
                ForceNetUpdate();
            }
        }
        return;
    }

    if (Reaction == TEXT("tap"))
    {
        Remaining -= DeltaSeconds;
        if (Remaining <= 0.f)
        {
            Reaction = TEXT("idle");
            Target = nullptr;
            Remaining = 0.f;
            ForceNetUpdate();
        }
        return;
    }

    if (Remaining > 0.f) Remaining -= DeltaSeconds;
    if (Reaction != TEXT("idle") && Remaining <= 0.f)
    {
        Reaction = TEXT("idle");
        Target = nullptr;
        ForceNetUpdate();
    }
    if (Reaction == TEXT("ignore")) return;

    const bool bPlaying = IsValid(Target);
    const bool bChasing = Reaction == TEXT("chase");
    const FVector Here = GetActorLocation();
    const FVector Goal = bPlaying ? Target->GetActorLocation().GetClampedToMaxSize2D(1800.) : Home;
    const FVector ToGoal(Goal.X - Here.X, Goal.Y - Here.Y, 0.);
    const double Distance = ToGoal.Size();
    const double Gap = bPlaying ? 80. : 0.;

    // Moss watches the first bounce. Pip springs forward almost immediately.
    const bool bWaiting = bChasing && Remaining > (Slot == 1 ? 3.92f : 3.65f);
    if (Distance >= 0.5)
    {
        const double Speed = bPlaying ? (bChasing && Slot == 2 ? ChaseSpeed * 0.72 : ChaseSpeed) : 180.;
        const double MaxStep = bWaiting ? 0. : Speed * DeltaSeconds;
        const double Step = FMath::Clamp(Distance - Gap, -MaxStep, MaxStep);
        SetActorLocationAndRotation(Here + ToGoal * (Step / Distance), ToGoal.Rotation());
    }

    if (Slot == 1 && bChasing && !bWaiting && !bTappedThisChase)
    {
        if (AReedBall* Ball = Cast<AReedBall>(Target))
        {
            if (FVector::Dist2D(GetActorLocation(), Ball->GetActorLocation()) <= TapReach &&
                Ball->IsSlowLooseBall(TapSlowSpeed, 75.0))
            {
                Reaction = TEXT("crouch");
                CrouchRemaining = CrouchDuration;
                Remaining = CrouchDuration + 0.5f;
                ForceNetUpdate();
                return;
            }
        }
    }
}

void AReedCreature::BuildShape()
{
    if (!Slot || !Plumes.IsEmpty() || GetNetMode() == NM_DedicatedServer || !FApp::CanEverRender()) return;
    const bool bPip = Slot == 1;
    const FLinearColor Fur = bPip ? FLinearColor(0.94f, 0.25f, 0.06f) : FLinearColor(0.04f, 0.48f, 0.38f);
    const FLinearColor Crest = bPip ? FLinearColor(1.f, 0.71f, 0.12f) : FLinearColor(0.54f, 0.9f, 0.32f);
    const FLinearColor Cream(1.f, 0.9f, 0.67f);
    const FLinearColor Ink(0.035f, 0.025f, 0.06f);
    auto Oval = [&](FVector At, FVector Size, FLinearColor Tint, FRotator Rotation = FRotator::ZeroRotator)
    {
        return ReedShapes::Part(this, Body, TEXT("Sphere"), At, Size / 100., Tint, Rotation);
    };

    Oval({-6, 0, 27}, {68, 46, 43}, Fur);
    Oval({22, 0, 41}, {43, 49, 42}, Fur);
    Oval({39, 0, 35}, {25, 34, 20}, Cream);
    Oval({50, 0, 38}, {9, 12, 8}, Ink);
    for (double Side : {-1., 1.})
    {
        Oval({-19, Side*15, 9}, {25, 15, 18}, Ink);
        Oval({17, Side*14, 8}, {20, 13, 16}, Ink);
        Oval({39, Side*13, 46}, {10, 10, 12}, Ink);
        Oval({42, Side*14, 49}, {4, 4, 4}, Cream);
        Oval({13, Side*14, 61}, {15, 12, bPip ? 30. : 21.}, Crest, FRotator(-23, 0, Side*24));
        if (!bPip) Plumes.Add(Oval({35, Side*30, 34}, {6, 42, 5}, Crest));
    }
    if (bPip)
    {
        for (int32 Index = 0; Index < 6; ++Index)
            Plumes.Add(Oval(FVector::ZeroVector, {19, 14, 15}, Index < 4 ? Fur : Crest));
    }
    Pose(0.f);
}

void AReedCreature::Pose(float DeltaSeconds)
{
    const bool bChasing = Reaction == TEXT("chase");
    const bool bCrouching = Slot == 1 && Reaction == TEXT("crouch");
    const bool bTapping = Slot == 1 && Reaction == TEXT("tap");
    const float PhaseRate = bCrouching ? 24.f : bTapping ? 12.f : bChasing ? 16.f : 3.f;
    Phase += DeltaSeconds * PhaseRate;
    const float Wave = FMath::Sin(Phase);
    const float Dip = bCrouching ? -18.f
        : bTapping ? 14.f
        : Reaction == TEXT("inspect") ? -16.f
        : Reaction == TEXT("nudge") ? -8.f + 9.f*Wave
        : 0.f;
    const float Height = bCrouching ? -10.f + 1.5f*Wave
        : bTapping ? 9.f
        : bChasing ? 7.f * FMath::Abs(Wave)
        : 1.f + Wave;
    Body->SetRelativeRotation(FRotator(Dip, 0, 0));
    Body->SetRelativeLocation(FVector(0, 0, Height));
    if (Slot == 1)
    {
        FVector Tip(-30, 0, 30);
        for (int32 Index = 0; Index < Plumes.Num(); ++Index)
        {
            const float Bend = bTapping ? 0.08f
                : bCrouching ? 0.45f + Index * 0.42f
                : bChasing ? 0.15f
                : 0.3f + Index * 0.52f;
            Tip += FVector(-11*FMath::Cos(Bend), Wave, 11*FMath::Sin(Bend));
            Plumes[Index]->SetRelativeLocation(Tip);
        }
    }
    else
    {
        const float Spread = Reaction == TEXT("inspect") ? 34.f + 10.f*Wave : 5.f;
        Plumes[0]->SetRelativeRotation(FRotator(0, Spread, -12));
        Plumes[1]->SetRelativeRotation(FRotator(0, -Spread, 12));
    }
}
