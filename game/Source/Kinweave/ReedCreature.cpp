#include "ReedCreature.h"
#include "ReedBall.h"
#include "ReedClearing.h"
#include "ReedForage.h"
#include "ReedInstrument.h"
#include "ReedJam.h"
#include "ReedPlayer.h"
#include "ReedSettings.h"
#include "ReedShapes.h"
#include "Components/AudioComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/App.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundWave.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    constexpr float SettleMorale = 0.5f;
    constexpr float UnsettleMorale = 0.35f;
    constexpr float InviteMorale = 0.7f;
    constexpr double FirstInvite = 8.0;
    constexpr float InviteBow = 2.8f;
    constexpr float CampTrot = 270.f;
    // Between the fire and the basket, looking back at the players.
    const FVector PipDrumOffset(132, 18, 0);
    const int32 WhistleRoots[] = { 17, 29 };
}

AReedCreature::AReedCreature()
{
    PrimaryActorTick.bCanEverTick = true;
    bReplicates = true;
    SetReplicateMovement(true);
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
    Body = CreateDefaultSubobject<USceneComponent>(TEXT("Body"));
    Body->SetupAttachment(GetRootComponent());

    static ConstructorHelpers::FObjectFinder<USoundWave> D5(TEXT("/Game/Audio/SW_MossWhistleD5.SW_MossWhistleD5"));
    static ConstructorHelpers::FObjectFinder<USoundWave> D6(TEXT("/Game/Audio/SW_MossWhistleD6.SW_MossWhistleD6"));
    WhistleSounds = { D5.Object, D6.Object };
    FSoundAttenuationSettings Range;
    Range.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
    Range.dBAttenuationAtMax = -42.f;
    Range.AttenuationShapeExtents.X = 350.f;
    Range.FalloffDistance = 5500.f;
    for (const TCHAR* Name : { TEXT("Whistle0"), TEXT("Whistle1") })
    {
        UAudioComponent* Part = CreateDefaultSubobject<UAudioComponent>(Name);
        Part->SetupAttachment(GetRootComponent());
        Part->SetRelativeLocation(FVector(35, 0, 40));
        Part->bAutoActivate = false;
        Part->SetAttenuationOverrides(Range);
        WhistleVoices.Add(Part);
    }
}

void AReedCreature::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AReedCreature, Slot);
    DOREPLIFETIME(AReedCreature, Reaction);
    DOREPLIFETIME(AReedCreature, Target);
    DOREPLIFETIME(AReedCreature, bHasCurrentSense);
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

void AReedCreature::SetCurrentSense(bool bInHasCurrentSense)
{
    if (!HasAuthority() || bHasCurrentSense == bInHasCurrentSense) return;
    bHasCurrentSense = bInHasCurrentSense;
    ForceNetUpdate();
}

void AReedCreature::ClearSpottedForage()
{
    if (SpottedForage.IsValid())
    {
        SpottedForage->SetHighlighted(false);
        SpottedForage.Reset();
    }
}

FString AReedCreature::React(const FString& Action, AActor* Ball, bool bHasInspected,
    AActor* InReturnTarget, bool bInShallows, bool bAlreadySensedCurrent)
{
    if (!HasAuthority() || !Slot || !IsValid(Ball)) return TEXT("ignore");

    CrouchRemaining = 0.f;
    bTappedThisChase = false;
    bInviting = false;
    ReturnTarget = InReturnTarget;
    ClearSpottedForage();

    const bool bPip = Slot == 1;
    if (!bAlreadySensedCurrent && !bHasCurrentSense && bInShallows)
    {
        const bool bCanLearn = bPip
            ? (Action == TEXT("throw") || Action == TEXT("kick"))
            : (Action == TEXT("retrieve") || ((Action == TEXT("throw") || Action == TEXT("kick")) && bHasInspected));
        if (bCanLearn)
        {
            Reaction = TEXT("sense_current");
            Remaining = bPip ? 1.6f : 1.8f;
            Target = Ball;
            bHasCurrentSense = true;
            ForceNetUpdate();
            return Reaction;
        }
    }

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
    WhistlePending();
    const bool bDrumming = Reaction == TEXT("drum");
#if WITH_EDITOR
    if (bDrumming && !bWasDrumming && GetNetMode() != NM_DedicatedServer)
        UE_LOG(LogTemp, Display, TEXT("ReedTest pip-drum"));
#endif
    bWasDrumming = bDrumming;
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
        const FVector Goal = Ball->GetActorLocation().GetClampedToMaxSize2D(2200.);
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
    const bool bPassiveReaction =
        Reaction == TEXT("idle") || Reaction == TEXT("guide") ||
        Reaction == TEXT("spot") || Reaction == TEXT("warn") || IsMusical();
    if (bHasCurrentSense && bPassiveReaction)
    {
        AReedPlayer* OwnerPlayer = nullptr;
        for (TActorIterator<AReedPlayer> It(GetWorld()); It; ++It)
        {
            if (It->Slot == Slot)
            {
                OwnerPlayer = *It;
                break;
            }
        }
        auto MoveToward = [&](const FVector& Goal, double Gap, const FRotator& FixedFacing, bool bUseFixedFacing)
        {
            const FVector Here = GetActorLocation();
            const FVector ClampedGoal = Goal.GetClampedToMaxSize2D(2200.);
            const FVector ToGoal(ClampedGoal.X - Here.X, ClampedGoal.Y - Here.Y, 0.);
            const double Distance = ToGoal.Size();
            FVector NextLoc = Here;
            if (Distance >= 0.5)
            {
                const double MaxStep = ChaseSpeed * 0.85 * DeltaSeconds;
                const double Step = FMath::Clamp(Distance - Gap, -MaxStep, MaxStep);
                NextLoc = Here + ToGoal * (Step / Distance);
            }
            const FRotator Facing = bUseFixedFacing
                ? FixedFacing
                : (ToGoal.IsNearlyZero(1.0) ? GetActorRotation() : ToGoal.Rotation());
            SetActorLocationAndRotation(NextLoc, Facing);
        };
        auto SetPassiveState = [&](const TCHAR* NewReaction, AActor* NewTarget)
        {
            if (Reaction != NewReaction || Target != NewTarget)
            {
                Reaction = NewReaction;
                Target = NewTarget;
                ForceNetUpdate();
            }
        };

        if (OwnerPlayer && OwnerPlayer->GetActorLocation().X >= 1050.0)
        {
            const FVector OwnerLoc = OwnerPlayer->GetActorLocation();
            if (AReedClearing::IsSurgeWarning(GetWorld()->GetTimeSeconds()))
            {
                ClearSpottedForage();
                SetPassiveState(TEXT("warn"), OwnerPlayer);
                MoveToward(OwnerLoc + FVector(-160.0, 0.0, 0.0), 0.0, FRotator::ZeroRotator, true);
                return;
            }
            if (OwnerLoc.X >= 1320.0 && !AReedClearing::IsFord(OwnerLoc))
            {
                AReedForage* NearestForage = nullptr;
                double BestDist = 650.0;
                for (TActorIterator<AReedForage> It(GetWorld()); It; ++It)
                {
                    if (!It->bAvailable) continue;
                    const double Dist = FVector::Dist2D(OwnerLoc, It->GetActorLocation());
                    if (Dist <= BestDist)
                    {
                        BestDist = Dist;
                        NearestForage = *It;
                    }
                }
                if (NearestForage)
                {
                    if (SpottedForage.Get() != NearestForage)
                    {
                        ClearSpottedForage();
                        NearestForage->SetHighlighted(true);
                        SpottedForage = NearestForage;
                    }
                    SetPassiveState(TEXT("spot"), NearestForage);
                    MoveToward(NearestForage->GetActorLocation(), 95.0, FRotator::ZeroRotator, false);
                    return;
                }
            }
            ClearSpottedForage();
            SetPassiveState(TEXT("guide"), nullptr);
            MoveToward(FVector(1680.0, 0.0, 0.0), 0.0, FRotator::ZeroRotator, true);
            return;
        }
        else
        {
            ClearSpottedForage();
            if (Reaction != TEXT("idle") && !IsMusical())
            {
                Reaction = TEXT("idle");
                Target = nullptr;
                ForceNetUpdate();
            }
        }
    }
    if (MoveWithMusic(DeltaSeconds)) return;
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
    const FVector Goal = bPlaying ? Target->GetActorLocation().GetClampedToMaxSize2D(2200.) : Home;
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

bool AReedCreature::IsMusical() const
{
    return Reaction == TEXT("drum") || Reaction == TEXT("answer") || Reaction == TEXT("invite");
}

void AReedCreature::SetMusicReaction(const TCHAR* NewReaction, AActor* NewTarget)
{
    if (Reaction == NewReaction && Target == NewTarget) return;
    Reaction = NewReaction;
    Target = NewTarget;
    ForceNetUpdate();
}

bool AReedCreature::StepTo(const FVector& Goal, float Speed, float DeltaSeconds)
{
    const FVector Here = GetActorLocation();
    const FVector Path(Goal.X - Here.X, Goal.Y - Here.Y, 0.);
    const double Distance = Path.Size();
    if (Distance < 4.) return true;
    const double Step = FMath::Min(Distance, static_cast<double>(Speed * DeltaSeconds));
    SetActorLocationAndRotation(Here + Path * (Step / Distance), Path.Rotation());
    return false;
}

void AReedCreature::FaceToward(const FVector& Point, float DeltaSeconds)
{
    const FVector Offset = Point - GetActorLocation();
    if (Offset.SizeSquared2D() < 1.) return;
    SetActorRotation(FRotator(0.f,
        FMath::FixedTurn(GetActorRotation().Yaw, Offset.Rotation().Yaw, 300.f * DeltaSeconds), 0.f));
}

bool AReedCreature::MoveWithMusic(float DeltaSeconds)
{
    if (Reaction != TEXT("idle") && !IsMusical()) return false;
    AReedJam* Jam = AReedJam::Get(GetWorld());
    if (!Jam || !Jam->IsStirring())
    {
        bSettled = false;
        bInviting = false;
        NextInviteAt = 0;
        if (IsMusical() && Reaction != TEXT("answer")) SetMusicReaction(TEXT("idle"));
        return Reaction == TEXT("answer") && Remaining > 0.f;
    }

    if (Slot == 2)
    {
        if (Reaction == TEXT("answer") && Remaining > 0.f) return true;
        TArray<uint8> Degrees, Delays;
        if (Jam->TakePhrase(GetActorLocation(), Degrees, Delays))
        {
            Remaining = .7f;
            for (uint8 Delay : Delays) Remaining += Delay * .01f;
            SetMusicReaction(TEXT("answer"));
            Whistle(Degrees, Delays);
            return true;
        }
    }
    else if (Jam->IsMusicAtFire())
    {
        bInviting = false;
        if (StepTo(AReedJam::FireLocation + PipDrumOffset, CampTrot, DeltaSeconds))
        {
            SetMusicReaction(TEXT("drum"));
            FaceToward(AReedJam::FireLocation, DeltaSeconds);
        }
        else
        {
            SetMusicReaction(TEXT("idle"));
        }
        return true;
    }

    AReedPlayer* Friend = nullptr;
    for (TActorIterator<AReedPlayer> It(GetWorld()); It; ++It)
    {
        // Only follow a player who is on foot in the meadow.
        const FVector At = It->GetActorLocation();
        if (It->Slot == Slot && !It->IsMounted() && At.X < 1000. && At.Size2D() < 1700. && At.Z < 250.) Friend = *It;
    }
    if (Slot == 1 && Invite(Jam, Friend, DeltaSeconds)) return true;
    if (IsMusical()) SetMusicReaction(TEXT("idle"));

    bSettled = Jam->GetMorale() >= (bSettled ? UnsettleMorale : SettleMorale);
    if (!bSettled || !Friend)
    {
        bHasSettleSpot = false;
        return false;
    }
    return SettleNear(Friend, DeltaSeconds);
}

bool AReedCreature::SettleNear(const AReedPlayer* Friend, float DeltaSeconds)
{
    // Pick a spot and stay there until the player moves on, rather than shadowing every step.
    const FVector At = Friend->GetActorLocation();
    const double Away = FVector::Dist2D(SettleSpot, At);
    if (!bHasSettleSpot || Away > 340. || Away < 70.)
    {
        const FVector Side = (GetActorLocation() - At).GetSafeNormal2D();
        SettleSpot = At + (Side.IsNearlyZero() ? FVector(0, Slot == 1 ? -1 : 1, 0) : Side) * 175.;
        bHasSettleSpot = true;
    }
    if (StepTo(SettleSpot, CampTrot, DeltaSeconds)) FaceToward(At, DeltaSeconds);
    return true;
}

bool AReedCreature::Invite(AReedJam* Jam, AReedPlayer* Friend, float DeltaSeconds)
{
    const double Now = GetWorld()->GetTimeSeconds();
    if (Jam->GetMorale() < InviteMorale && !bInviting) return false;
    if (NextInviteAt <= 0) NextInviteAt = Now + FirstInvite;
    if (!bInviting && Now < NextInviteAt) return false;

    TActorIterator<AReedBall> It(GetWorld());
    AReedBall* Ball = It ? *It : nullptr;
    // Leave a rolling, carried or distant ball alone.
    const bool bBallResting = Ball && Ball->IsSlowLooseBall(40., 75.) &&
        Ball->GetActorLocation().X < 900. && Ball->GetActorLocation().Size2D() < 1500.;
    const bool bBowed = Reaction == TEXT("invite") && Remaining <= 0.f;
    if (!Friend || !bBallResting || bBowed || (bInviting && Now > InviteEndsAt) ||
        FVector::Dist2D(Friend->GetActorLocation(), Ball->GetActorLocation()) > 1100.)
    {
        bInviting = false;
        NextInviteAt = Now + (bBowed ? FMath::FRandRange(40., 60.) : 10.);
        return false;
    }
    if (!bInviting)
    {
        bInviting = true;
        InviteEndsAt = Now + 12.;
    }
    if (Reaction == TEXT("invite"))
    {
        FaceToward(Ball->GetActorLocation(), DeltaSeconds);
        return true;
    }
    // Bow across the ball from the player. Pip never touches it.
    const FVector BallAt = Ball->GetActorLocation();
    const FVector Beyond = (BallAt - Friend->GetActorLocation()).GetSafeNormal2D();
    if (StepTo(BallAt + Beyond * 95., CampTrot, DeltaSeconds))
    {
        Remaining = InviteBow;
        SetMusicReaction(TEXT("invite"), Ball);
    }
    return true;
}

void AReedCreature::Whistle_Implementation(const TArray<uint8>& Degrees, const TArray<uint8>& Delays)
{
    if (GetNetMode() == NM_DedicatedServer) return;
    WhistleStartedAt = GetWorld()->GetTimeSeconds();
    WhistleNotes.Reset();
    double At = WhistleStartedAt;
    for (int32 Index = 0; Index < FMath::Min(Degrees.Num(), Delays.Num()); ++Index)
    {
        At += Delays[Index] * .01;
        WhistleNotes.Add({ At, Degrees[Index] });
    }
#if WITH_EDITOR
    UE_LOG(LogTemp, Display, TEXT("ReedTest moss-answer"));
#endif
}

void AReedCreature::WhistlePending()
{
    if (WhistleNotes.IsEmpty()) return;
    // Moss gives way when someone starts again.
    const AReedJam* Jam = AReedJam::Get(GetWorld());
    if (Jam && Jam->GetLastHeardAt() > WhistleStartedAt)
    {
        WhistleNotes.Reset();
        return;
    }
    if (GetWorld()->GetTimeSeconds() < WhistleNotes[0].At) return;

    // An octave above the flute, so nobody mistakes it for the player.
    const int32 Semitones = AReedInstrument::FluteSemitones(WhistleNotes[0].Degree) + 12;
    WhistleNotes.RemoveAt(0);
    const int32 Root = FMath::Abs(Semitones - WhistleRoots[0]) <= FMath::Abs(Semitones - WhistleRoots[1]) ? 0 : 1;
    WhistleVoices[WhistleVoice]->FadeOut(.08f, 0.f);
    WhistleVoice = (WhistleVoice + 1) % WhistleVoices.Num();
    UAudioComponent* Part = WhistleVoices[WhistleVoice];
    Part->SetSound(WhistleSounds[Root]);
    Part->SetPitchMultiplier(FMath::Pow(2.f, (Semitones - WhistleRoots[Root]) / 12.f));
    Part->SetVolumeMultiplier(.30f * UReedSettings::Volume(EReedSound::Instruments));
    Part->Play();
}

void AReedCreature::BuildShape()
{
    if (!Slot || !TailPivots.IsEmpty() || GetNetMode() == NM_DedicatedServer || !FApp::CanEverRender()) return;
    const bool bPip = Slot == 1;
    const EReedMaterialPreset CoatPreset = bPip ? EReedMaterialPreset::PipFur : EReedMaterialPreset::MossFur;
    // Grounded WoW earthy-mythic palettes (no neon orange/cyan!).
    const FLinearColor CoatTint = bPip ? FLinearColor(0.86f, 0.72f, 0.62f) : FLinearColor(0.76f, 0.86f, 0.80f);
    const FLinearColor Accent = bPip ? FLinearColor(0.32f, 0.24f, 0.20f) : FLinearColor(0.56f, 0.72f, 0.60f);
    const FLinearColor Cream(0.94f, 0.88f, 0.74f);
    const FLinearColor Ink(0.14f, 0.12f, 0.13f);
    const FLinearColor Nose(0.06f, 0.05f, 0.06f);
    const FLinearColor GoldRune(0.94f, 0.74f, 0.28f);

    SpineFront = NewObject<USceneComponent>(this, TEXT("SpineFront"));
    SpineFront->SetupAttachment(Body);
    SpineFront->SetRelativeLocation(FVector(10.0, 0.0, 26.0));
    SpineFront->RegisterComponent();

    HeadPivot = NewObject<USceneComponent>(this, TEXT("HeadPivot"));
    HeadPivot->SetupAttachment(SpineFront);
    HeadPivot->SetRelativeLocation(FVector(21.0, 0.0, 12.0));
    HeadPivot->RegisterComponent();

    LeftEar = NewObject<USceneComponent>(this, TEXT("LeftEar"));
    LeftEar->SetupAttachment(HeadPivot);
    LeftEar->SetRelativeLocation(FVector(-5.0, -10.0, 15.0));
    LeftEar->RegisterComponent();

    RightEar = NewObject<USceneComponent>(this, TEXT("RightEar"));
    RightEar->SetupAttachment(HeadPivot);
    RightEar->SetRelativeLocation(FVector(-5.0, 10.0, 15.0));
    RightEar->RegisterComponent();

    auto MakeLegPivot = [&](const TCHAR* Name, FVector At)
    {
        USceneComponent* P = NewObject<USceneComponent>(this, Name);
        P->SetupAttachment(At.X > 0.0 ? SpineFront.Get() : Body.Get());
        P->SetRelativeLocation(At);
        P->RegisterComponent();
        return P;
    };
    FrontLeftLeg  = MakeLegPivot(TEXT("FL_Leg"), FVector(12.0, -13.0, -2.0));
    FrontRightLeg = MakeLegPivot(TEXT("FR_Leg"), FVector(12.0,  13.0, -2.0));
    BackLeftLeg   = MakeLegPivot(TEXT("BL_Leg"), FVector(-18.0, -13.0, 24.0));
    BackRightLeg  = MakeLegPivot(TEXT("BR_Leg"), FVector(-18.0,  13.0, 24.0));

    // Smooth continuous quadruped torso loft with grounded WoW AO gradient.
    TArray<FLinearColor> TorsoCols = {
        FLinearColor(0.68f, 0.64f, 0.62f),
        FLinearColor(0.84f, 0.80f, 0.78f),
        FLinearColor(0.96f, 0.94f, 0.92f),
        FLinearColor(1.00f, 0.98f, 0.95f),
        FLinearColor(0.98f, 0.96f, 0.92f),
        FLinearColor(0.92f, 0.88f, 0.84f),
        FLinearColor(0.84f, 0.80f, 0.76f)
    };
    if (bPip)
    {
        TArray<FVector> TorsoC = { {-34,0,24}, {-24,0,25}, {-12,0,26}, {0,0,27}, {14,0,28}, {24,0,30}, {34,0,32} };
        TArray<FVector2D> TorsoR = { {9,9}, {15,14}, {18,17}, {17,16}, {20,19}, {22,21}, {13,14} };
        ReedShapes::TaperedLoft(this, Body, FVector::ZeroVector, FRotator::ZeroRotator, TorsoC, TorsoR, CoatTint, CoatPreset, 1.5f, &TorsoCols, 12);
        // Sculpted Nordic timber-fox fluffy cream chest ruff & cheek ruffs (soft fur, smooth muzzle).
        ReedShapes::TexturedPart(this, SpineFront, TEXT("Sphere"), FVector(16, 0, 1), FVector(0.30, 0.36, 0.32), Cream, EReedMaterialPreset::PipFur, 1.5f);
        TArray<FVector> SnoutC = { {-14,0,0}, {2,0,2}, {15,0,-1}, {27,0,-3}, {34,0,-4} };
        TArray<FVector2D> SnoutR = { {14,13}, {17,15}, {11,9}, {6,5}, {3.5,3.2} };
        ReedShapes::TaperedLoft(this, HeadPivot, FVector::ZeroVector, FRotator::ZeroRotator, SnoutC, SnoutR, CoatTint, CoatPreset, 1.2f, nullptr, 12);
        ReedShapes::TexturedPart(this, HeadPivot, TEXT("Sphere"), FVector(21, 0, -5), FVector(0.20, 0.14, 0.08), Cream, EReedMaterialPreset::SmoothSkin, 1.f);
        // Golden Nordic spirit rune on brow.
        ReedShapes::TexturedPart(this, HeadPivot, TEXT("Cube"), FVector(13, 0, 11), FVector(0.05, 0.05, 0.08), GoldRune, EReedMaterialPreset::CarvedRune, 1.f, FRotator(15.f, 0.f, 0.f), false);
    }
    else
    {
        TArray<FVector> TorsoC = { {-38,0,22}, {-26,0,23}, {-14,0,24}, {0,0,25}, {14,0,26}, {24,0,27}, {34,0,28} };
        TArray<FVector2D> TorsoR = { {11,10}, {17,15}, {21,18}, {22,19}, {20,18}, {18,16}, {13,12} };
        ReedShapes::TaperedLoft(this, Body, FVector::ZeroVector, FRotator::ZeroRotator, TorsoC, TorsoR, CoatTint, CoatPreset, 1.5f, &TorsoCols, 12);
        // Silver-cream otter belly, carved wooden rune collar with warm amber charm, and soft sense_current kelp crest.
        ReedShapes::TexturedPart(this, Body, TEXT("Sphere"), FVector(-4, 0, 14), FVector(0.66, 0.35, 0.14), Cream, EReedMaterialPreset::MossFur, 1.2f);
        ReedShapes::TexturedPart(this, SpineFront, TEXT("Cylinder"), FVector(20, 0, 10), FVector(0.28, 0.28, 0.07), FLinearColor(0.42f, 0.28f, 0.16f), EReedMaterialPreset::TreeBark, 1.f, FRotator(58.f, 0.f, 0.f));
        ReedShapes::TexturedPart(this, SpineFront, TEXT("Sphere"), FVector(27, 0, 2), FVector(0.08, 0.08, 0.09), GoldRune, EReedMaterialPreset::CarvedRune, 1.f, FRotator::ZeroRotator, false);
        SenseCrest = ReedShapes::TexturedPart(this, SpineFront, TEXT("Cube"), FVector(-6, 0, 16), FVector(0.32, 0.04, 0.15), FLinearColor(0.58f, 0.90f, 0.78f), EReedMaterialPreset::WindMist, 1.f, FRotator(-18.f, 0.f, 0.f), false, -1.f, 0.32f);
        TArray<FVector> SnoutC = { {-14,0,0}, {2,0,2}, {13,0,0}, {22,0,-2}, {27,0,-3} };
        TArray<FVector2D> SnoutR = { {15,13}, {18,15}, {14,12}, {9,7.5}, {6,5} };
        ReedShapes::TaperedLoft(this, HeadPivot, FVector::ZeroVector, FRotator::ZeroRotator, SnoutC, SnoutR, CoatTint, CoatPreset, 1.2f, nullptr, 12);
        ReedShapes::TexturedPart(this, HeadPivot, TEXT("Sphere"), FVector(19, 0, -4), FVector(0.18, 0.22, 0.10), Cream, EReedMaterialPreset::SmoothSkin, 1.f);
    }

    // Wet dark nose & warm expressive eyes with glint.
    ReedShapes::Part(this, HeadPivot, TEXT("Sphere"), FVector(bPip ? 34.0 : 27.0, 0.0, -3.5), FVector(0.06, 0.08, 0.055), Nose);
    for (double Side : { -1.0, 1.0 })
    {
        ReedShapes::Part(this, HeadPivot, TEXT("Sphere"), FVector(12.0, Side * 10.5, 4.5), FVector(0.065, 0.06, 0.072), Nose);
        ReedShapes::Part(this, HeadPivot, TEXT("Sphere"), FVector(14.5, Side * 11.2, 6.2), FVector(0.024, 0.024, 0.024), bPip ? GoldRune : Cream);

        // Cheek fur tufts for richer WoW animal silhouette.
        ReedShapes::TexturedPart(this, HeadPivot, TEXT("Sphere"), FVector(4.0, Side * 15.0, -3.0), FVector(0.18, 0.12, 0.12), Cream, CoatPreset, 1.f);

        // Sculpted curved pointed ears with dark tips (gradient vertex color).
        USceneComponent* EarP = Side < 0.0 ? LeftEar.Get() : RightEar.Get();
        TArray<FVector> EarC = bPip
            ? TArray<FVector>{ {0,0,0}, {-2,Side*1,10}, {-4,Side*2,22} }
            : TArray<FVector>{ {0,0,0}, {-3,Side*2,6}, {-6,Side*3,11} };
        TArray<FVector2D> EarR = bPip
            ? TArray<FVector2D>{ {6.8,5.2}, {5.0,3.8}, {1.5,1.2} }
            : TArray<FVector2D>{ {5.5,4.2}, {4.4,3.1}, {1.8,1.4} };
        TArray<FLinearColor> EarCols = { FLinearColor(0.95f, 0.90f, 0.86f), FLinearColor(0.75f, 0.70f, 0.68f), FLinearColor(0.32f, 0.28f, 0.28f) };
        ReedShapes::TaperedLoft(this, EarP, FVector::ZeroVector, FRotator::ZeroRotator, EarC, EarR, CoatTint, CoatPreset, 1.f, &EarCols, 10);

        if (!bPip)
        {
            Plumes.Add(ReedShapes::TexturedPart(this, HeadPivot, TEXT("Sphere"), FVector(14, Side * 18, -4), FVector(0.05, 0.22, 0.04), Accent, CoatPreset, 1.f));
        }
    }

    // Articulated bent 2-segment canine/mustelid legs + dark paws touching Z ~ 0!
    USceneComponent* Legs[4] = { FrontLeftLeg, FrontRightLeg, BackLeftLeg, BackRightLeg };
    for (int32 i = 0; i < 4; ++i)
    {
        const bool bBack = (i >= 2);
        TArray<FVector> LegC = bBack
            ? TArray<FVector>{ {0,0,0}, {-4,0,-9}, {2,0,-18}, {3,0,-22} }
            : TArray<FVector>{ {0,0,0}, {2,0,-10}, {1,0,-18}, {3,0,-22} };
        TArray<FVector2D> LegR = bBack
            ? TArray<FVector2D>{ {7.5,7.0}, {6.2,5.8}, {4.8,4.6}, {4.5,4.2} }
            : TArray<FVector2D>{ {6.4,6.0}, {5.2,5.0}, {4.6,4.4}, {4.4,4.0} };
        TArray<FLinearColor> LegCols = {
            FLinearColor(0.95f, 0.92f, 0.88f),
            FLinearColor(0.75f, 0.72f, 0.70f),
            FLinearColor(0.32f, 0.30f, 0.32f),
            FLinearColor(0.24f, 0.22f, 0.24f)
        };
        ReedShapes::TaperedLoft(this, Legs[i], FVector::ZeroVector, FRotator::ZeroRotator, LegC, LegR, CoatTint, CoatPreset, 1.f, &LegCols, 8);
        ReedShapes::TexturedPart(this, Legs[i], TEXT("Sphere"), FVector(4, 0, -22), FVector(0.17, bPip ? 0.12 : 0.16, 0.08), Ink, EReedMaterialPreset::SmoothSkin, 1.f);
    }

    // Seamless overlapping 6-segment tail (each segment tucks +4 cm into its parent to eliminate flat caps!).
    const float SegLens[6] = { 12.f, 12.f, 11.f, 10.f, 9.f, 9.f };
    const float PipR[7]    = { 7.f, 11.5f, 13.f, 12.f, 9.5f, 6.f, 2.2f };
    const float MossR[7]   = { 9.f, 8.5f,  7.5f, 6.0f, 4.5f, 3.0f, 1.6f };
    USceneComponent* Parent = Body;
    for (int32 Idx = 0; Idx < 6; ++Idx)
    {
        USceneComponent* Seg = NewObject<USceneComponent>(this);
        Seg->SetupAttachment(Parent);
        Seg->SetRelativeLocation(Idx == 0 ? FVector(-28.0, 0.0, 24.0) : FVector(-SegLens[Idx - 1] + 2.0, 0.0, 0.0));
        Seg->RegisterComponent();
        const float L = SegLens[Idx];
        const float R0 = bPip ? PipR[Idx] : MossR[Idx];
        const float R1 = bPip ? PipR[Idx + 1] : MossR[Idx + 1];
        const FLinearColor SegTint = (bPip && Idx >= 4) ? Cream : CoatTint;
        TArray<FVector> TC = { {4,0,0}, {-L * 0.5f,0,0}, {-L - 1.f,0,0} };
        TArray<FVector2D> TR = {
            {R0 * 0.94f, R0 * (bPip ? 0.94f : 0.62f)},
            {(R0 + R1) * 0.54f, (R0 + R1) * (bPip ? 0.54f : 0.36f)},
            {R1, R1 * (bPip ? 1.0f : 0.64f)}
        };
        ReedShapes::TaperedLoft(this, Seg, FVector::ZeroVector, FRotator::ZeroRotator, TC, TR, SegTint, CoatPreset, 1.f, nullptr, 10);
        TailPivots.Add(Seg);
        Parent = Seg;
    }

    Pose(0.f);
}

void AReedCreature::Pose(float DeltaSeconds)
{
    AnimClock += DeltaSeconds;
    const FVector CurPos = GetActorLocation();
    float RawSpeed = 0.f;
    if (bHasLastPos && DeltaSeconds > KINDA_SMALL_NUMBER)
    {
        RawSpeed = FVector::Dist2D(CurPos, LastActorPos) / DeltaSeconds;
    }
    LastActorPos = CurPos;
    bHasLastPos = true;
    SmoothedSpeed = FMath::FInterpTo(SmoothedSpeed, RawSpeed, DeltaSeconds, 10.f);

    const bool bChasing = Reaction == TEXT("chase");
    const bool bCrouching = Slot == 1 && (Reaction == TEXT("crouch") || Reaction == TEXT("invite"));
    const bool bDrumming = Reaction == TEXT("drum");
    const bool bAnswering = Reaction == TEXT("answer");
    int32 Beat = 0;
    float BeatPulse = 0.f;
    if (bDrumming)
    {
        if (const AReedJam* Jam = AReedJam::Get(GetWorld())) BeatPulse = Jam->GetBeat(Beat);
    }
    const bool bTapping = Slot == 1 && Reaction == TEXT("tap");
    const bool bSensing = Reaction == TEXT("sense_current");
    const bool bGuiding = Reaction == TEXT("guide");
    const bool bSpotting = Reaction == TEXT("spot");
    const bool bWarning = Reaction == TEXT("warn");
    const bool bInspect = Reaction == TEXT("inspect");
    const bool bGallop = bChasing || SmoothedSpeed > 320.f;
    const bool bTrot = !bGallop && SmoothedSpeed > 30.f;

    const float PhaseRate = bCrouching ? 22.f
        : bWarning ? 18.f
        : bGallop ? 15.f
        : bTrot ? 10.f
        : bTapping ? 14.f
        : bSpotting ? 11.f
        : bSensing ? 8.f
        : 2.6f;
    Phase += DeltaSeconds * PhaseRate;
    const float Wave = FMath::Sin(Phase);
    const float CosW = FMath::Cos(Phase);

    float BodyPitch = 0.f;
    float BodyZ = 1.f + Wave * 0.8f;
    float SpinePitch = 0.f;
    float HeadPitch = 0.f;
    float HeadYaw = 0.f;
    float HeadRoll = 0.f;
    float EarPitch = 0.f;
    float FL = 0.f, FR = 0.f, BL = 0.f, BR = 0.f;

    if (bCrouching)
    {
        // Play-bow! Forequarters drop low, rump high, ears pinned forward, rapid wag.
        BodyPitch = -10.f;
        BodyZ = -6.f + Wave * 1.2f;
        SpinePitch = -16.f;
        HeadPitch = 18.f;
        EarPitch = 18.f;
        FL = 42.f; FR = 42.f;
        BL = -14.f; BR = -14.f;
    }
    else if (bTapping)
    {
        BodyPitch = 12.f;
        BodyZ = 8.f;
        SpinePitch = 10.f;
        FL = 38.f; FR = -24.f;
        BL = -30.f; BR = 20.f;
    }
    else if (bDrumming)
    {
        // Paws take alternate beats. Each one waits in the air and lands on the hit.
        const float Raised = 58.f - 46.f * BeatPulse;
        BodyPitch = 9.f;
        BodyZ = 1.f + 2.f * BeatPulse;
        HeadPitch = 6.f - 14.f * BeatPulse;
        EarPitch = 12.f * BeatPulse;
        FL = (Beat & 1) ? Raised : 30.f;
        FR = (Beat & 1) ? 30.f : Raised;
    }
    else if (bAnswering)
    {
        SpinePitch = 8.f;
        HeadPitch = 20.f + Wave * 4.f;
        HeadRoll = Wave * 6.f;
        EarPitch = 10.f;
    }
    else if (bWarning)
    {
        BodyPitch = 6.f + 5.f * Wave;
        BodyZ = 6.f * FMath::Abs(Wave);
        HeadPitch = 10.f;
        EarPitch = 16.f;
        FL = 22.f * Wave; FR = -22.f * Wave;
        BL = -16.f * Wave; BR = 16.f * Wave;
    }
    else if (bGallop)
    {
        // Paired bounding gallop cycle (WoW quadruped style).
        BodyPitch = CosW * 8.f;
        BodyZ = 6.5f * FMath::Abs(Wave);
        SpinePitch = Wave * 14.f;
        HeadPitch = -CosW * 8.f;
        EarPitch = -24.f;
        FL = FMath::Sin(Phase) * 44.f;
        FR = FMath::Sin(Phase + 0.45f) * 44.f;
        BL = FMath::Sin(Phase + PI) * 44.f;
        BR = FMath::Sin(Phase + PI + 0.45f) * 44.f;
    }
    else if (bTrot)
    {
        // Diagonal trot gait (FL+BR vs FR+BL).
        BodyZ = 3.2f * FMath::Abs(Wave);
        HeadPitch = Wave * 5.f;
        EarPitch = -6.f;
        FL = Wave * 30.f; BR = Wave * 30.f;
        FR = -Wave * 30.f; BL = -Wave * 30.f;
    }
    else if (bSensing || bInspect)
    {
        BodyPitch = -10.f;
        BodyZ = 2.f + Wave * 1.5f;
        HeadPitch = bSensing ? -18.f : -12.f;
        HeadRoll = bInspect ? 18.f + Wave * 5.f : Wave * 10.f;
        EarPitch = 14.f;
    }
    else if (bSpotting || bGuiding)
    {
        BodyPitch = -6.f;
        BodyZ = 3.f + FMath::Abs(Wave) * 3.f;
        HeadYaw = Wave * 14.f;
        EarPitch = 12.f;
    }
    else
    {
        // Calm idle breathing, ear twitch & curious glance.
        SpinePitch = FMath::Sin(AnimClock * 2.1f) * 2.2f;
        const float Twitch = FMath::Max(0.f, FMath::Sin(AnimClock * 1.7f + Slot * 2.3f));
        EarPitch = FMath::Pow(Twitch, 8.f) * 18.f;
        if (IsValid(Target))
        {
            const float ToTargetYaw = FRotator::NormalizeAxis((Target->GetActorLocation() - CurPos).Rotation().Yaw - GetActorRotation().Yaw);
            HeadYaw = FMath::Clamp(ToTargetYaw * 0.6f, -38.f, 38.f);
            HeadRoll = FMath::Clamp(ToTargetYaw * 0.12f, -12.f, 12.f);
        }
        else
        {
            HeadYaw = FMath::Sin(AnimClock * 0.65f + Slot) * 12.f;
        }
    }

    if (Body)
    {
        Body->SetRelativeRotation(FRotator(BodyPitch, 0.f, 0.f));
        Body->SetRelativeLocation(FVector(0.0, 0.0, BodyZ));
    }
    if (SpineFront) SpineFront->SetRelativeRotation(FRotator(SpinePitch, 0.f, 0.f));
    if (HeadPivot) HeadPivot->SetRelativeRotation(FRotator(HeadPitch, HeadYaw, HeadRoll));
    if (LeftEar) LeftEar->SetRelativeRotation(FRotator(EarPitch, 0.f, Slot == 1 ? -10.f : -18.f));
    if (RightEar) RightEar->SetRelativeRotation(FRotator(EarPitch * 0.85f, 0.f, Slot == 1 ? 10.f : 18.f));
    if (FrontLeftLeg) FrontLeftLeg->SetRelativeRotation(FRotator(FL, 0.f, 0.f));
    if (FrontRightLeg) FrontRightLeg->SetRelativeRotation(FRotator(FR, 0.f, 0.f));
    if (BackLeftLeg) BackLeftLeg->SetRelativeRotation(FRotator(BL, 0.f, 0.f));
    if (BackRightLeg) BackRightLeg->SetRelativeRotation(FRotator(BR, 0.f, 0.f));

    if (SenseCrest)
    {
        SenseCrest->SetVisibility(bHasCurrentSense || bSensing || bWarning);
    }

    const float TailFreq = bCrouching ? 20.f : (bWarning ? 14.f : (bGallop ? 10.f : (bTrot ? 6.f : 2.6f)));
    const float TailAmp = bCrouching ? 22.f : (bWarning ? 20.f : (bGallop ? 8.f : 12.f));
    const float TailBasePitch = (Slot == 1) ? (bDrumming ? 34.f - 40.f * BeatPulse : (bGallop ? 4.f : (bCrouching ? 28.f : 18.f))) : -4.f;
    for (int32 i = 0; i < TailPivots.Num(); ++i)
    {
        if (USceneComponent* Seg = TailPivots[i])
        {
            const float TPhase = AnimClock * TailFreq - i * 0.55f;
            const float YawW = FMath::Sin(TPhase) * TailAmp * (0.65f + i * 0.14f);
            const float PitchW = (i == 0 ? TailBasePitch : FMath::Cos(TPhase * 0.7f) * 6.f);
            Seg->SetRelativeRotation(FRotator(PitchW, YawW, 0.f));
        }
    }

    if (Slot != 1 && Plumes.Num() >= 2)
    {
        const float Spread = bWarning ? 28.f + 10.f * Wave : (bSensing ? 20.f + 8.f * Wave : 6.f);
        Plumes[0]->SetRelativeRotation(FRotator(0.f, Spread, -12.f));
        Plumes[1]->SetRelativeRotation(FRotator(0.f, -Spread, 12.f));
    }
}
