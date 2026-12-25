#include "ReedJam.h"

#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/App.h"
#include "Net/UnrealNetwork.h"
#include "ReedPlayer.h"
#include "ReedShapes.h"

namespace
{
    constexpr float RiseSeconds = 45.f;
    constexpr float FadeSeconds = 180.f;
    constexpr double RecentMusic = 4.0;
    constexpr double FireHearing = 1500.0;
    constexpr double FireCompany = 900.0;
    constexpr double PhraseSilence = 1.5;
    constexpr double PhraseForgotten = 4.0;
    constexpr double PhraseHearing = 1800.0;
    constexpr int32 PhraseNotes = 5;
}

// West of the pennant, clear of the meadow's throws, the spawns, both homes and the way to the river.
const FVector AReedJam::FireLocation(80, 800, 0);

AReedJam::AReedJam()
{
    PrimaryActorTick.bCanEverTick = true;
    bReplicates = true;
    bAlwaysRelevant = true;
    SetNetUpdateFrequency(5.f);
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Campfire")));
}

AReedJam* AReedJam::Get(UWorld* World)
{
    if (!World) return nullptr;
    TActorIterator<AReedJam> It(World);
    return It ? *It : nullptr;
}

void AReedJam::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AReedJam, Morale);
}

void AReedJam::BeginPlay()
{
    Super::BeginPlay();
    if (GetNetMode() == NM_DedicatedServer || !FApp::CanEverRender()) return;

    using ReedShapes::TexturedPart;
    for (int32 Stone = 0; Stone < 9; ++Stone)
    {
        const FRotator Turn(0, Stone * 40.f, 0);
        ReedShapes::SculptedRock(this, RootComponent, Turn.Vector() * 46.0 + FVector(0, 0, 4), Turn,
            FVector(11.f, 15.f, 10.f + Stone % 3 * 2.f), 1400 + Stone * 7, FLinearColor(.62f, .64f, .62f),
            EReedMaterialPreset::CliffStone, 1.f);
    }
    for (int32 Log = 0; Log < 4; ++Log)
    {
        const FRotator Turn(0, Log * 90.f + 20.f, 0);
        TexturedPart(this, RootComponent, TEXT("Cylinder"), Turn.Vector() * 15.0 + FVector(0, 0, 13),
            FVector(.10, .10, .52), FLinearColor(.40f, .28f, .20f), EReedMaterialPreset::TreeBark, 1.f,
            Turn + FRotator(58.f, 0.f, 0.f));
    }
    // The launch braziers' ember bed and flame core, at camp size.
    TexturedPart(this, RootComponent, TEXT("Sphere"), FVector(0, 0, 4), FVector(.66, .66, .14),
        FLinearColor(.95f, .36f, .06f), EReedMaterialPreset::CarvedRune, 1.f, FRotator::ZeroRotator, false);
    const FVector FlameAt[] = { {0, 0, 32}, {9, 7, 25}, {-8, 6, 23}, {1, -10, 24} };
    for (int32 Flame = 0; Flame < UE_ARRAY_COUNT(FlameAt); ++Flame)
    {
        USceneComponent* Pivot = NewObject<USceneComponent>(this);
        Pivot->SetupAttachment(RootComponent);
        Pivot->SetRelativeLocation(FVector(FlameAt[Flame].X, FlameAt[Flame].Y, 6));
        Pivot->RegisterComponent();
        Flames.Add(Pivot);
        const double Tall = (FlameAt[Flame].Z - 6) * 2 / 100;
        TexturedPart(this, Pivot, TEXT("Cone"), FVector(0, 0, Tall * 50), FVector(.17, .17, Tall),
            FLinearColor(1.f, .72f, .22f), EReedMaterialPreset::CarvedRune, 1.f, FRotator::ZeroRotator, false);
    }
    TexturedPart(this, RootComponent, TEXT("Sphere"), FVector(0, 0, 30), FVector(.46, .46, .60),
        FLinearColor(1.f, .56f, .14f), EReedMaterialPreset::WindMist, 1.f, FRotator::ZeroRotator, false, -1.f, .30f);
    FireLight = NewObject<UPointLightComponent>(this);
    FireLight->SetupAttachment(RootComponent);
    FireLight->SetRelativeLocation(FVector(0, 0, 70));
    FireLight->SetLightColor(FLinearColor(1.f, .52f, .14f));
    FireLight->SetAttenuationRadius(750.f);
    FireLight->SetCastShadows(false);
    FireLight->RegisterComponent();
}

void AReedJam::NoteStarted(EReedInstrumentKind Kind, uint8 Degree, const FVector& At)
{
    const double Now = GetWorld()->GetTimeSeconds();
    if (!bPhraseWaiting || Now - LastSoundAt >= PhraseSilence) Phrase.Reset();
    if (Phrase.Num() >= 32) Phrase.RemoveAt(0);
    Phrase.Add({ Now, Degree, Kind == EReedInstrumentKind::Flute });
    bPhraseWaiting = true;
    PhraseAt = At;
    NoteHeld(At);
}

void AReedJam::NoteHeld(const FVector& At)
{
    LastSoundAt = GetWorld()->GetTimeSeconds();
    if (FVector::Dist2D(At, FireLocation) <= FireHearing) LastFireMusicAt = LastSoundAt;
}

void AReedJam::NoteEnded()
{
    LastSoundAt = GetWorld()->GetTimeSeconds();
}

bool AReedJam::IsMusicAtFire() const
{
    return GetWorld()->GetTimeSeconds() - LastFireMusicAt <= RecentMusic;
}

bool AReedJam::IsStirring() const
{
    return Morale > 0.f || bPhraseWaiting || IsMusicAtFire();
}

bool AReedJam::TakePhrase(const FVector& Listener, TArray<uint8>& Degrees, TArray<uint8>& Delays)
{
    const double Silence = GetWorld()->GetTimeSeconds() - LastSoundAt;
    if (!bPhraseWaiting || Silence < PhraseSilence || FVector::Dist2D(Listener, PhraseAt) > PhraseHearing) return false;
    bPhraseWaiting = false;

    // Prefer the flute's line. A drum on its own gets its rhythm back on two pitches.
    const bool bMelody = Phrase.ContainsByPredicate([](const FPhraseNote& Note) { return Note.bFlute; });
    TArray<FPhraseNote> Line = Phrase.FilterByPredicate([=](const FPhraseNote& Note) { return Note.bFlute == bMelody; });
    if (Line.Num() > PhraseNotes) Line.RemoveAt(0, Line.Num() - PhraseNotes);
    for (int32 Index = 0; Index < Line.Num(); ++Index)
    {
        const double Gap = Index ? FMath::Clamp(Line[Index].At - Line[Index - 1].At, .14, .75) : .1;
        Degrees.Add(bMelody ? Line[Index].Degree : (Line[Index].Degree ? 3 : 0));
        Delays.Add(static_cast<uint8>(FMath::RoundToInt32(Gap * 100)));
    }
    return Line.Num() > 0;
}

void AReedJam::HearNote(EReedInstrumentKind Kind)
{
    const double Now = GetWorld()->GetTimeSeconds();
    LastHeardAt = Now;
    // The drum leads. A flute alone can still set the pace.
    if (Kind == EReedInstrumentKind::Drum) LastDrumAt = Now;
    else if (Now - LastDrumAt < 3.0) return;
    const double Gap = Now - LastBeatAt;
    BeatEvery = Gap <= 1.5 ? FMath::Max(Gap, .16) : 0;
    LastBeatAt = Now;
    ++Beats;
}

float AReedJam::GetBeat(int32& OutBeat) const
{
    double Since = GetWorld()->GetTimeSeconds() - LastBeatAt;
    OutBeat = Beats;
    if (BeatEvery > 0 && Since < 2.5)
    {
        const int32 Missed = FMath::FloorToInt32(Since / BeatEvery);
        OutBeat += Missed;
        Since -= Missed * BeatEvery;
    }
    return FMath::Clamp(1.f - static_cast<float>(Since) / .2f, 0.f, 1.f);
}

bool AReedJam::HasCompany() const
{
    // Playing, dancing and just listening all count the same.
    for (TActorIterator<AReedPlayer> It(GetWorld()); It; ++It)
    {
        const FVector Offset = It->GetActorLocation() - FireLocation;
        if (!It->IsMounted() && Offset.Size2D() <= FireCompany && Offset.Z < 400.0) return true;
    }
    return false;
}

void AReedJam::OnRep_Morale(float Previous)
{
#if WITH_EDITOR
    const int32 From = FMath::FloorToInt32(Previous * 4.f);
    const int32 To = FMath::FloorToInt32(Morale * 4.f);
    for (int32 Step = From + 1; Step <= To; ++Step) UE_LOG(LogTemp, Display, TEXT("ReedTest morale=%.2f"), Step * .25f);
    for (int32 Step = From; Step > To; --Step) UE_LOG(LogTemp, Display, TEXT("ReedTest morale=%.2f"), Step * .25f);
#endif
}

void AReedJam::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (HasAuthority())
    {
        if (bPhraseWaiting && GetWorld()->GetTimeSeconds() - LastSoundAt > PhraseForgotten) bPhraseWaiting = false;
        const float Previous = Morale;
        const bool bLively = IsMusicAtFire() && HasCompany();
        Morale = FMath::Clamp(Morale + (bLively ? DeltaSeconds / RiseSeconds : -DeltaSeconds / FadeSeconds), 0.f, 1.f);
        if (Morale != Previous) OnRep_Morale(Previous);
    }
    if (!FireLight) return;

    const float Time = static_cast<float>(GetWorld()->GetTimeSeconds());
    for (int32 Flame = 0; Flame < Flames.Num(); ++Flame)
    {
        const float Lick = FMath::Sin(Time * (7.f + Flame) + Flame * 2.1f) * .14f + FMath::Sin(Time * 13.f + Flame) * .07f;
        Flames[Flame]->SetRelativeScale3D(FVector(1.f - Lick * .4f, 1.f - Lick * .4f, .9f + .3f * Morale + Lick));
        Flames[Flame]->SetRelativeRotation(FRotator(Lick * 30.f, Flame * 90.f, 0.f));
    }
    FireLight->SetIntensity((2400.f + 1400.f * Morale) * (1.f + .10f * FMath::Sin(Time * 9.f) + .05f * FMath::Sin(Time * 23.f)));
}
