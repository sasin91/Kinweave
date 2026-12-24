#include "ReedInstrument.h"

#include "Components/AudioComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "Misc/App.h"
#include "Net/UnrealNetwork.h"
#include "ReedClearing.h"
#include "ReedJam.h"
#include "ReedPlayer.h"
#include "ReedSettings.h"
#include "ReedShapes.h"
#include "Sound/SoundWave.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    constexpr double PickUpReach = 170.0;
    constexpr double NotesPerSecond = 12.0;
    constexpr double LocalBurst = 3.0;
    constexpr double ServerBurst = 5.0;
    // The recordings run out of breath after 6.7 seconds at their highest pitch shift.
    constexpr double MaxBreath = 6.4;
    constexpr double RefreshEvery = 0.3;
    constexpr double RemoteTimeout = 1.0;
    constexpr float FluteAttack = 0.015f;
    constexpr float FluteRelease = 0.14f;
    constexpr int32 VoiceCount = 6;
    constexpr uint8 ScaleDegrees = 5;
    // Five bands of ten degrees around a level view.
    constexpr float LookBand = 10.f;

    const int32 FluteRoots[] = { 0, 7, 12, 19 };
}

AReedInstrument::AReedInstrument()
{
    PrimaryActorTick.bCanEverTick = true;
    bReplicates = true;
    bAlwaysRelevant = true;
    SetReplicateMovement(true);
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Instrument")));

    static ConstructorHelpers::FObjectFinder<USoundWave> Low(TEXT("/Game/Audio/SW_DrumLow.SW_DrumLow"));
    static ConstructorHelpers::FObjectFinder<USoundWave> Rim(TEXT("/Game/Audio/SW_DrumRim.SW_DrumRim"));
    static ConstructorHelpers::FObjectFinder<USoundWave> A3(TEXT("/Game/Audio/SW_FluteA3.SW_FluteA3"));
    static ConstructorHelpers::FObjectFinder<USoundWave> E4(TEXT("/Game/Audio/SW_FluteE4.SW_FluteE4"));
    static ConstructorHelpers::FObjectFinder<USoundWave> A4(TEXT("/Game/Audio/SW_FluteA4.SW_FluteA4"));
    static ConstructorHelpers::FObjectFinder<USoundWave> E5(TEXT("/Game/Audio/SW_FluteE5.SW_FluteE5"));
    DrumSounds = { Low.Object, Rim.Object };
    FluteSounds = { A3.Object, E4.Object, A4.Object, E5.Object };

    // About 12 dB quieter from the middle of the meadow, still audible at the far bank.
    FSoundAttenuationSettings Range;
    Range.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
    Range.dBAttenuationAtMax = -42.f;
    Range.AttenuationShapeExtents.X = 350.f;
    Range.FalloffDistance = 5500.f;
    for (int32 Index = 0; Index < VoiceCount; ++Index)
    {
        UAudioComponent* Part = CreateDefaultSubobject<UAudioComponent>(*FString::Printf(TEXT("Voice%d"), Index));
        Part->SetupAttachment(RootComponent);
        Part->bAutoActivate = false;
        Part->SetAttenuationOverrides(Range);
        Voices.Add(Part);
    }
}

void AReedInstrument::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME_CONDITION(AReedInstrument, Kind, COND_InitialOnly);
}

void AReedInstrument::BeginPlay()
{
    Super::BeginPlay();
    if (GetNetMode() == NM_DedicatedServer || !FApp::CanEverRender()) return;

    using ReedShapes::TexturedPart;
    const FLinearColor Ash(.66f, .48f, .32f);
    const FLinearColor Hide(.94f, .84f, .66f);
    const FLinearColor Cord(.36f, .21f, .12f);
    const FLinearColor Ochre(.72f, .24f, .10f);
    if (Kind == EReedInstrumentKind::Drum)
    {
        // Bent ash hoop, laced hide and a painted sun. Local Z faces the player's hand.
        TexturedPart(this, RootComponent, TEXT("Cylinder"), FVector(0, 0, 0), FVector(.46, .46, .09), Ash,
            EReedMaterialPreset::TreeBark, 2.f);
        TexturedPart(this, RootComponent, TEXT("Cylinder"), FVector(0, 0, .8), FVector(.43, .43, .09), Hide,
            EReedMaterialPreset::SmoothSkin, 1.f);
        TexturedPart(this, RootComponent, TEXT("Cylinder"), FVector(0, 0, 1.1), FVector(.17, .17, .09), Ochre,
            EReedMaterialPreset::SmoothSkin, 1.f, FRotator::ZeroRotator, false);
        TexturedPart(this, RootComponent, TEXT("Cylinder"), FVector(0, 0, 1.3), FVector(.12, .12, .09), Hide,
            EReedMaterialPreset::SmoothSkin, 1.f, FRotator::ZeroRotator, false);
        for (int32 Knot = 0; Knot < 10; ++Knot)
        {
            const FRotator Turn(0, Knot * 36.f, 0);
            TexturedPart(this, RootComponent, TEXT("Cube"), Turn.Vector() * 22.6, FVector(.025, .03, .10), Cord,
                EReedMaterialPreset::TreeBark, 1.f, Turn);
        }
    }
    else
    {
        // The mouthpiece is at local -X.
        ReedShapes::TaperedLoft(this, RootComponent, FVector::ZeroVector, FRotator::ZeroRotator,
            {{-27,0,0}, {-24,0,0}, {0,0,0}, {27,0,0}}, {{1.3,1.3}, {1.9,1.9}, {2.0,2.0}, {2.2,2.2}},
            FLinearColor(.90f, .72f, .38f), EReedMaterialPreset::WovenRush, 1.f);
        for (double Band : { -21., -5., 21. })
        {
            TexturedPart(this, RootComponent, TEXT("Cylinder"), FVector(Band, 0, 0), FVector(.05, .05, .025), Cord,
                EReedMaterialPreset::TreeBark, 1.f, FRotator(90, 0, 0));
        }
        for (int32 Hole = 0; Hole < 5; ++Hole)
        {
            TexturedPart(this, RootComponent, TEXT("Sphere"), FVector(-1 + Hole * 4.5, 0, 1.9),
                FVector(.013, .013, .008), FLinearColor(.06f, .04f, .03f), EReedMaterialPreset::SmoothSkin, 1.f,
                FRotator::ZeroRotator, false);
        }
    }
}

AReedInstrument* AReedInstrument::HeldBy(const APawn* Pawn)
{
    if (!Pawn) return nullptr;
    TArray<AActor*> Attached;
    Pawn->GetAttachedActors(Attached);
    for (AActor* Actor : Attached)
    {
        if (AReedInstrument* Instrument = Cast<AReedInstrument>(Actor)) return Instrument;
    }
    return nullptr;
}

AReedInstrument* AReedInstrument::FindLoose(const APawn* Pawn, double MaxDistance)
{
    AReedInstrument* Nearest = nullptr;
    double Best = FMath::Min(MaxDistance, PickUpReach);
    for (TActorIterator<AReedInstrument> It(Pawn->GetWorld()); It; ++It)
    {
        const FVector Offset = It->GetActorLocation() - Pawn->GetActorLocation();
        if (!It->GetHolder() && Offset.Size2D() <= Best && FMath::Abs(Offset.Z) <= 150.0)
        {
            Best = Offset.Size2D();
            Nearest = *It;
        }
    }
    return Nearest;
}

int32 AReedInstrument::FluteSemitones(uint8 Degree)
{
    constexpr int32 Pentatonic[ScaleDegrees] = { 0, 3, 5, 7, 10 };
    return Pentatonic[Degree % ScaleDegrees] + 12 * (Degree / ScaleDegrees);
}

APawn* AReedInstrument::GetHolder() const
{
    return Cast<APawn>(GetAttachParentActor());
}

bool AReedInstrument::TryPickUp(AReedPlayer* Player)
{
    if (!HasAuthority() || !IsValid(Player) || GetHolder() || HeldBy(Player) || FindLoose(Player, PickUpReach) != this)
    {
        return false;
    }
    AttachToActor(Player, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
    if (Kind == EReedInstrumentKind::Drum)
    {
        SetActorRelativeLocation(FVector(42, -6, 16));
        SetActorRelativeRotation(FRotator(-50.f, 0.f, 0.f));
    }
    else
    {
        SetActorRelativeLocation(FVector(34, 0, 28));
        SetActorRelativeRotation(FRotator(-50.f, 0.f, 0.f));
    }
    // The holder's connection may now call the note RPCs.
    SetOwner(Player);
    ForceNetUpdate();
    return true;
}

bool AReedInstrument::TryPlace(APawn* Pawn)
{
    if (!HasAuthority() || !IsValid(Pawn) || GetHolder() != Pawn) return false;
    const FVector Here = Pawn->GetActorLocation();
    SetDown(Here, Here + Pawn->GetActorForwardVector().GetSafeNormal2D() * 75.0, Pawn->GetActorRotation().Yaw);
    return true;
}

void AReedInstrument::DropIfHeldBy(APawn* Pawn)
{
    if (!HasAuthority() || !IsValid(Pawn) || GetHolder() != Pawn) return;
    SetDown(Pawn->GetActorLocation(), Pawn->GetActorLocation(), Pawn->GetActorRotation().Yaw);
}

void AReedInstrument::SetDown(const FVector& From, const FVector& Wanted, float Yaw)
{
    EndServerNote();
    FCollisionQueryParams Query(SCENE_QUERY_STAT(InstrumentRest), false, this);
    Query.AddIgnoredActor(GetHolder());
    DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
    SetOwner(nullptr);

    // Rest on the ground here, including up on the cliff. Stay on this side of a bank.
    FHitResult Hit;
    const FVector Spot = GetWorld()->LineTraceTestByChannel(From, Wanted, ECC_Visibility, Query) ? From : Wanted;
    const bool bGround = GetWorld()->LineTraceSingleByChannel(
        Hit, Spot, Spot - FVector(0, 0, 1500), ECC_Visibility, Query);
    const double Height = Kind == EReedInstrumentKind::Drum ? 5.0 : 2.5;
    SetActorLocationAndRotation(FVector(Spot.X, Spot.Y, (bGround ? Hit.ImpactPoint.Z : 0.0) + Height),
        FRotator(0.f, Yaw + (Kind == EReedInstrumentKind::Flute ? 75.f : 0.f), 0.f));
    ForceNetUpdate();
}

bool AReedInstrument::FNoteRate::Take(double Now, double Burst)
{
    Tokens = FMath::Min(Burst, Tokens + (Now - LastAt) * NotesPerSecond);
    LastAt = Now;
    if (Tokens < 1.0) return false;
    Tokens -= 1.0;
    return true;
}

void AReedInstrument::Press(bool bHigh, float LookPitch)
{
    AReedPlayer* Player = Cast<AReedPlayer>(GetHolder());
    if (!Player || !Player->IsLocallyControlled() || Player->IsGameMenuOpen() || Player->IsMounted()) return;
    const double Now = GetWorld()->GetTimeSeconds();
    if (!LocalRate.Take(Now, LocalBurst)) return;

    uint8 Degree = bHigh ? 1 : 0;
    if (Kind == EReedInstrumentKind::Flute)
    {
        const float Band = FRotator::NormalizeAxis(LookPitch) / LookBand + ScaleDegrees * 0.5f;
        Degree = static_cast<uint8>(FMath::Clamp(FMath::FloorToInt32(Band), 0, ScaleDegrees - 1) +
            (bHigh ? ScaleDegrees : 0));
        bLocalNote = true;
        bLocalHigh = bHigh;
        LocalNoteAt = Now;
        bLocalAppActive = FSlateApplication::IsInitialized() && FSlateApplication::Get().IsActive();
    }
    SoundNote(Player, Degree);
    ServerNoteOn(Degree);
}

void AReedInstrument::Release(bool bHigh)
{
    // With both buttons down, only the newer one owns the note.
    if (bLocalNote && bLocalHigh == bHigh) EndLocalNote();
}

void AReedInstrument::EndLocalNote()
{
    if (!bLocalNote) return;
    bLocalNote = false;
    StopSounding();
    // After a drop the server has already ended it.
    if (GetHolder() && GetHolder() == SoundingPlayer.Get()) ServerNoteOff();
}

void AReedInstrument::ServerNoteOn_Implementation(uint8 Degree)
{
    EndServerNote();
    AReedPlayer* Player = Cast<AReedPlayer>(GetHolder());
    const bool bFlute = Kind == EReedInstrumentKind::Flute;
    const double Now = GetWorld()->GetTimeSeconds();
    if (!Player || !Player->Slot || Player->IsMounted() || Degree >= (bFlute ? ScaleDegrees * 2 : 2) ||
        !ServerRate.Take(Now, ServerBurst)) return;

    ServerPlayer = Player;
    ServerDegree = Degree;
    ++ServerSerial;
    bServerNote = bFlute;
    ServerNoteAt = Now;
    NextRefreshAt = Now + RefreshEvery;
    if (AReedJam* Jam = AReedJam::Get(GetWorld())) Jam->NoteStarted(Kind, Degree, GetActorLocation());
    RelayNote(Player, Degree, ServerSerial, true);
    ForceNetUpdate();
}

void AReedInstrument::ServerNoteOff_Implementation()
{
    EndServerNote();
}

void AReedInstrument::EndServerNote()
{
    if (!HasAuthority() || !bServerNote) return;
    bServerNote = false;
    if (AReedJam* Jam = AReedJam::Get(GetWorld())) Jam->NoteEnded();
    RelayNote(ServerPlayer.Get(), ServerDegree, ServerSerial, false);
    ForceNetUpdate();
}

void AReedInstrument::RelayNote_Implementation(AReedPlayer* Player, uint8 Degree, uint8 Serial, bool bOn)
{
    // The originator heard this when the button went down.
    if (GetNetMode() == NM_DedicatedServer || (Player && Player->IsLocallyControlled())) return;
    if (!bOn)
    {
        // Remember the serial so a late refresh cannot revive the note.
        const bool bCurrent = Serial == RemoteSerial;
        RemoteSerial = Serial;
        if (bCurrent) StopSounding();
        return;
    }
    RemoteExpiresAt = GetWorld()->GetTimeSeconds() + RemoteTimeout;
    if (Serial == RemoteSerial) return;
    RemoteSerial = Serial;
    SoundNote(Player, Degree);
}

void AReedInstrument::SoundNote(AReedPlayer* Player, uint8 Degree)
{
    StopSounding();
    const bool bFlute = Kind == EReedInstrumentKind::Flute;
    SoundingPlayer = Player;
    bSounding = bFlute;
    bLastNoteHigh = bFlute ? Degree >= ScaleDegrees : Degree > 0;
    LastNoteAt = GetWorld()->GetTimeSeconds();
    if (AReedJam* Jam = AReedJam::Get(GetWorld())) Jam->HearNote(Kind);
    for (TActorIterator<AReedClearing> It(GetWorld()); It; ++It) It->OnInstrumentHeard(GetActorLocation());
#if WITH_EDITOR
    UE_LOG(LogTemp, Display, TEXT("ReedTest note-heard p%d kind=%s degree=%d"), Player ? Player->Slot : 0,
        bFlute ? TEXT("flute") : TEXT("drum"), Degree);
#endif

    Voice = (Voice + 1) % Voices.Num();
    UAudioComponent* Part = Voices[Voice];
    if (bFlute)
    {
        const int32 Semitones = FluteSemitones(Degree);
        int32 Root = 0;
        for (int32 Index = 1; Index < UE_ARRAY_COUNT(FluteRoots); ++Index)
        {
            if (FMath::Abs(Semitones - FluteRoots[Index]) < FMath::Abs(Semitones - FluteRoots[Root])) Root = Index;
        }
        Part->SetSound(FluteSounds[Root]);
        Part->SetPitchMultiplier(FMath::Pow(2.f, (Semitones - FluteRoots[Root]) / 12.f));
        Part->SetVolumeMultiplier((bLastNoteHigh ? .40f : .48f) * UReedSettings::Volume(EReedSound::Instruments));
        Part->FadeIn(FluteAttack);
    }
    else
    {
        // No two strokes of a hand land quite alike.
        Part->SetSound(DrumSounds[Degree]);
        Part->SetPitchMultiplier(FMath::FRandRange(.985f, 1.015f));
        Part->SetVolumeMultiplier(FMath::FRandRange(.50f, .57f) * UReedSettings::Volume(EReedSound::Instruments));
        Part->Play();
    }
}

void AReedInstrument::StopSounding()
{
    if (!bSounding) return;
    bSounding = false;
    Voices[Voice]->FadeOut(FluteRelease, 0.f);
}

float AReedInstrument::GetStrike() const
{
    return FMath::Clamp(1.f - static_cast<float>(GetWorld()->GetTimeSeconds() - LastNoteAt) / .2f, 0.f, 1.f);
}

void AReedInstrument::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const double Now = GetWorld()->GetTimeSeconds();
    APawn* Holder = GetHolder();

    if (bServerNote)
    {
        if (!Holder || Now - ServerNoteAt > MaxBreath)
        {
            EndServerNote();
        }
        else
        {
            if (AReedJam* Jam = AReedJam::Get(GetWorld())) Jam->NoteHeld(GetActorLocation());
            if (Now >= NextRefreshAt)
            {
                NextRefreshAt = Now + RefreshEvery;
                RelayNote(ServerPlayer.Get(), ServerDegree, ServerSerial, true);
            }
        }
    }
    if (GetNetMode() == NM_DedicatedServer) return;

    if (bLocalNote)
    {
        // Covers every way of losing the release: a menu, a mount, a drop, a new controller or another window.
        const AReedPlayer* Player = SoundingPlayer.Get();
        const bool bLeftApp = bLocalAppActive && !FSlateApplication::Get().IsActive();
        if (!Player || Holder != Player || !Player->IsLocallyControlled() || Player->IsGameMenuOpen() ||
            Player->IsMounted() || bLeftApp || Now - LocalNoteAt > MaxBreath)
        {
            EndLocalNote();
        }
    }
    else if (bSounding && (Holder != SoundingPlayer.Get() || Now > RemoteExpiresAt))
    {
        StopSounding();
    }
    if (bSounding)
    {
        for (TActorIterator<AReedClearing> It(GetWorld()); It; ++It) It->OnInstrumentHeard(GetActorLocation());
    }

    if (LastHolder.Get() != Holder)
    {
        const AReedPlayer* Player = Cast<AReedPlayer>(Holder);
        // A late joiner can see the attachment before the partner's seat.
        if (Holder && (!Player || !Player->Slot)) return;
        LastHolder = Holder;
#if WITH_EDITOR
        if (Player)
        {
            UE_LOG(LogTemp, Display, TEXT("ReedTest instrument-held p%d kind=%s"), Player->Slot,
                Kind == EReedInstrumentKind::Flute ? TEXT("flute") : TEXT("drum"));
        }
#endif
    }
}
