#include "ReedClearing.h"

#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/PostProcessVolume.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInterface.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/App.h"
#include "ReedMat.h"
#include "ReedSettings.h"
#include "ReedShapes.h"
#include "Sound/SoundWave.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
TAutoConsoleVariable<float> WindVolume(TEXT("kinweave.WindVolume"), 1.f,
    TEXT("Local wind ambience level, from 0 (silent) to 1 (default)."));
TAutoConsoleVariable<float> MusicVolume(TEXT("kinweave.MusicVolume"), 1.f,
    TEXT("Local music level, from 0 (wind only) to 1 (default)."));

// Homewind leaves room for players within earshot, then drifts back in.
constexpr float BaseExposure = 0.35f;

constexpr double JamEarshot = 3500.;
constexpr float JamRest = 6.f;
constexpr float JamFloor = .01f;

float ExposureAt(const FVector& Location)
{
    // The fjord stays exposed even down at the water. A rider can also climb above the trees.
    const double North = FMath::SmoothStep(1700., 3300., -Location.Y);
    const double Height = FMath::SmoothStep(220., 1250., Location.Z);
    return static_cast<float>(FMath::Max(North, Height));
}

struct FRuneStoneDef
{
    FVector Location;
    FRotator Rotation;
    float Height;
    float Width;
    FLinearColor GlowColor;
};

static const FRuneStoneDef GRuneStones[] = {
    { FVector(-660, 660, 0),  FRotator(3.f, -45.f, -2.f),  245.f, 76.f, FLinearColor(1.0f, 0.68f, 0.24f) },
    { FVector(820, 740, 0),   FRotator(-3.f, -140.f, 2.f), 235.f, 72.f, FLinearColor(0.42f, 0.88f, 1.0f) },
    { FVector(-660, -660, 0), FRotator(2.f, 45.f, 3.f),    250.f, 78.f, FLinearColor(0.42f, 0.88f, 1.0f) },
    { FVector(740, -740, 0),  FRotator(-3.f, 135.f, -2.f), 235.f, 72.f, FLinearColor(1.0f, 0.68f, 0.24f) },
};

struct FHouseDef
{
    FVector Location;
    FRotator Rotation;
    float Length;
    float Width;
    float WallHeight;
    FLinearColor RoofTint;
    bool bHasPorchHearth;
};

static const FHouseDef GHouses[] = {
    { FVector(-1080, -860, 0), FRotator(0.f, 35.f, 0.f),   480.f, 290.f, 175.f, FLinearColor(0.54f, 0.68f, 0.46f), true },
    { FVector(-1080,  860, 0), FRotator(0.f, -35.f, 0.f),  500.f, 300.f, 180.f, FLinearColor(0.76f, 0.56f, 0.36f), true },
    { FVector(  640, 1280, 0), FRotator(0.f, -125.f, 0.f), 440.f, 270.f, 168.f, FLinearColor(0.56f, 0.70f, 0.48f), false },
    { FVector(  780,-1220, 0), FRotator(0.f, 130.f, 0.f),  440.f, 270.f, 168.f, FLinearColor(0.52f, 0.58f, 0.62f), false },
    { FVector( 2170, -640, 0), FRotator(0.f, 180.f, 0.f),  420.f, 240.f, 160.f, FLinearColor(0.74f, 0.60f, 0.40f), false },
};
}

AReedClearing::AReedClearing()
{
    bReplicates = true;
    bAlwaysRelevant = true;
    PrimaryActorTick.bCanEverTick = true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Clearing")));

    static ConstructorHelpers::FObjectFinder<USoundWave> Breeze(TEXT("/Game/Audio/SW_Breeze.SW_Breeze"));
    static ConstructorHelpers::FObjectFinder<USoundWave> Icewind(TEXT("/Game/Audio/SW_Icewind.SW_Icewind"));
    static ConstructorHelpers::FObjectFinder<USoundWave> Music(TEXT("/Game/Audio/SW_Homewind.SW_Homewind"));
    MeadowBreeze = CreateDefaultSubobject<UAudioComponent>(TEXT("MeadowBreeze"));
    RidgeWind = CreateDefaultSubobject<UAudioComponent>(TEXT("RidgeWind"));
    Homewind = CreateDefaultSubobject<UAudioComponent>(TEXT("Homewind"));
    for (UAudioComponent* Layer : {MeadowBreeze.Get(), RidgeWind.Get(), Homewind.Get()})
    {
        Layer->SetupAttachment(RootComponent);
        Layer->bAutoActivate = false;
        Layer->bAllowSpatialization = false;
        Layer->bStopWhenOwnerDestroyed = true;
    }
    MeadowBreeze->SetSound(Breeze.Object);
    RidgeWind->SetSound(Icewind.Object);
    Homewind->SetSound(Music.Object);

    UBoxComponent* Ground = CreateDefaultSubobject<UBoxComponent>(TEXT("Ground"));
    Ground->SetupAttachment(RootComponent);
    Ground->InitBoxExtent(FVector(8500, 8500, 25));
    Ground->SetRelativeLocation(FVector(0, 0, -25));
    Ground->SetCollisionProfileName(TEXT("BlockAll"));

    // A low bank keeps the partners in the clearing without blocking throws above it.
    // Push the eastern arc outward behind the shallow river and far shore.
    // Leave Side 18 (Yaw 270, North / -Y) open for the northern Launch Cliff ramp.
    for (int32 Side = 0; Side < 24; ++Side)
    {
        if (Side == 18)
        {
            continue;
        }
        const FRotator Turn(0, 15.f * Side, 0);
        const FVector Out = Turn.Vector();
        const bool bEasternArc = Out.X > 0.55;
        const FName Name(*FString::Printf(TEXT("Bank%d"), Side));
        UBoxComponent* Bank = CreateDefaultSubobject<UBoxComponent>(Name);
        Bank->SetupAttachment(RootComponent);
        Bank->InitBoxExtent(bEasternArc ? FVector(45, 340, 75) : FVector(45, 255, 75));
        Bank->SetRelativeLocationAndRotation(Out * (bEasternArc ? 2350.0 : 1850.0) + FVector(0, 0, 65), Turn);
        Bank->SetCollisionProfileName(TEXT("BlockAll"));
    }

    // Close the NE and SE radial step gaps between the 1850 cm and 2350 cm banks.
    const float GapAngles[] = { 52.5f, 307.5f };
    for (int32 GapIdx = 0; GapIdx < 2; ++GapIdx)
    {
        const FRotator Turn(0.f, GapAngles[GapIdx], 0.f);
        const FName Name(*FString::Printf(TEXT("BankConnector%d"), GapIdx));
        UBoxComponent* Connector = CreateDefaultSubobject<UBoxComponent>(Name);
        Connector->SetupAttachment(RootComponent);
        Connector->InitBoxExtent(FVector(280, 45, 75));
        Connector->SetRelativeLocationAndRotation(Turn.Vector() * 2100.0 + FVector(0, 0, 65), Turn);
        Connector->SetCollisionProfileName(TEXT("BlockAll"));
    }

    // Walkable Northern Launch Ramp rising from the north clearing gate (-Y = -1700, Z ~ 0)
    // up to the Launch Cliff plateau (-Y = -3200, top Z ~ 900).
    UBoxComponent* LaunchRamp = CreateDefaultSubobject<UBoxComponent>(TEXT("LaunchRamp"));
    LaunchRamp->SetupAttachment(RootComponent);
    LaunchRamp->InitBoxExtent(FVector(875, 280, 25));
    LaunchRamp->SetRelativeLocationAndRotation(FVector(0, -2450, 425), FRotator(31.f, -90.f, 0.f));
    LaunchRamp->SetCollisionProfileName(TEXT("BlockAll"));

    // Walkable Launch Cliff Plateau (top surface at Z = 900, X in [-700, 700], Y in [-4150, -3150]).
    UBoxComponent* LaunchCliff = CreateDefaultSubobject<UBoxComponent>(TEXT("LaunchCliff"));
    LaunchCliff->SetupAttachment(RootComponent);
    LaunchCliff->InitBoxExtent(FVector(700, 500, 450));
    LaunchCliff->SetRelativeLocation(FVector(0, -3650, 450));
    LaunchCliff->SetCollisionProfileName(TEXT("BlockAll"));

    // Server-authoritative colliders matching the 4 standing Norse runestones.
    for (int32 i = 0; i < UE_ARRAY_COUNT(GRuneStones); ++i)
    {
        const FName Name(*FString::Printf(TEXT("RuneStoneCol%d"), i));
        UBoxComponent* Col = CreateDefaultSubobject<UBoxComponent>(Name);
        Col->SetupAttachment(RootComponent);
        Col->InitBoxExtent(FVector(46, 52, 145));
        Col->SetRelativeLocationAndRotation(GRuneStones[i].Location + FVector(0, 0, 130), GRuneStones[i].Rotation);
        Col->SetCollisionProfileName(TEXT("BlockAll"));
    }

    // Server-authoritative colliders matching the 5 Trelleborg cottages / boathouse.
    for (int32 i = 0; i < UE_ARRAY_COUNT(GHouses); ++i)
    {
        const FName Name(*FString::Printf(TEXT("HouseCol%d"), i));
        UBoxComponent* Col = CreateDefaultSubobject<UBoxComponent>(Name);
        Col->SetupAttachment(RootComponent);
        const FHouseDef& H = GHouses[i];
        Col->InitBoxExtent(FVector(H.Width * 0.58f, H.Length * 0.52f, H.WallHeight * 0.9f));
        Col->SetRelativeLocationAndRotation(H.Location + FVector(0, 0, H.WallHeight * 0.9f), H.Rotation);
        Col->SetCollisionProfileName(TEXT("BlockAll"));
    }

    // North Gate tunnel side wall colliders (leaves 610 cm clear center for Launch Ramp).
    for (int32 i = 0; i < 2; ++i)
    {
        const FName Name(*FString::Printf(TEXT("NorthGateCol%d"), i));
        UBoxComponent* Col = CreateDefaultSubobject<UBoxComponent>(Name);
        Col->SetupAttachment(RootComponent);
        Col->InitBoxExtent(FVector(55, 110, 180));
        Col->SetRelativeLocation(FVector(i == 0 ? -360 : 360, -1740, 180));
        Col->SetCollisionProfileName(TEXT("BlockAll"));
    }

    // East River Gate timber post colliders (leaves 840 cm clear avenue to clay/ford).
    for (int32 i = 0; i < 2; ++i)
    {
        const FName Name(*FString::Printf(TEXT("EastGatePostCol%d"), i));
        UBoxComponent* Col = CreateDefaultSubobject<UBoxComponent>(Name);
        Col->SetupAttachment(RootComponent);
        Col->InitBoxExtent(FVector(28, 28, 130));
        Col->SetRelativeLocation(FVector(920, i == 0 ? -420 : 420, 130));
        Col->SetCollisionProfileName(TEXT("BlockAll"));
    }

    // Beached riverbank faering skiff collider.
    UBoxComponent* RiverBoatCol = CreateDefaultSubobject<UBoxComponent>(TEXT("RiverBoatCol"));
    RiverBoatCol->SetupAttachment(RootComponent);
    RiverBoatCol->InitBoxExtent(FVector(205, 68, 45));
    RiverBoatCol->SetRelativeLocationAndRotation(FVector(1290, 620, 45), FRotator(0.f, 165.f, 0.f));
    RiverBoatCol->SetCollisionProfileName(TEXT("BlockAll"));
}

FReedWind AReedClearing::WindAt(const FVector& Location)
{
    FReedWind Wind;
    auto CheckThermal = [&](double CX, double CY, double Radius, double MinZ, double MaxZ, double LiftZ)
    {
        if (Location.Z < MinZ || Location.Z > MaxZ)
        {
            return;
        }
        const double DX = Location.X - CX;
        const double DY = Location.Y - CY;
        if (DX * DX + DY * DY <= Radius * Radius)
        {
            Wind.bInThermal = true;
            Wind.LiftVelocity.Z = FMath::Max(Wind.LiftVelocity.Z, LiftZ);
        }
    };

    // Thermal 1 (Clearing), Thermal 2 (River), Thermal 3 (Fjord).
    CheckThermal(-900.0, -1500.0, 480.0, 100.0, 2600.0, 520.0);
    CheckThermal(1650.0, -900.0, 480.0, 100.0, 2800.0, 560.0);
    CheckThermal(900.0, -3400.0, 520.0, 100.0, 3000.0, 580.0);

    // Ridge-lift band along the north cliff face.
    if (Location.X >= -1600.0 && Location.X <= 1600.0
        && Location.Y >= -3200.0 && Location.Y <= -2100.0
        && Location.Z >= 300.0 && Location.Z <= 1600.0)
    {
        Wind.bInRidgeLift = true;
        Wind.LiftVelocity.Z = FMath::Max(Wind.LiftVelocity.Z, 320.0);
    }

    return Wind;
}

bool AReedClearing::IsFord(const FVector& Location)
{
    return Location.X >= 1380.0 && Location.X <= 1980.0 && FMath::Abs(Location.Y) <= 140.0;
}

bool AReedClearing::IsSurgeWarning(double TimeSeconds)
{
    const double Phase = FMath::Fmod(FMath::Max(0.0, TimeSeconds), 10.0);
    return Phase >= 6.0 && Phase < 7.5;
}

bool AReedClearing::IsSurgeActive(double TimeSeconds)
{
    const double Phase = FMath::Fmod(FMath::Max(0.0, TimeSeconds), 10.0);
    return Phase >= 7.5;
}

EReedSurface AReedClearing::SurfaceAt(UWorld* World, const FVector& Location)
{
    if (World)
    {
        for (TActorIterator<AReedMat> It(World); It; ++It)
        {
            const AReedMat* Mat = *It;
            if (IsValid(Mat) && !Mat->GetHolder() && Mat->ContainsPoint(Location))
            {
                return EReedSurface::Mat;
            }
        }
    }
    if (Location.X >= 1380.0 && Location.X <= 1980.0 && FMath::Abs(Location.Y) <= 1150.0)
    {
        return EReedSurface::Shallows;
    }
    if (Location.X >= 920.0 && Location.X < 1380.0 && FMath::Abs(Location.Y) <= 950.0)
    {
        return EReedSurface::Clay;
    }
    return EReedSurface::Grass;
}

void AReedClearing::BeginPlay()
{
    Super::BeginPlay();
    // Loading a map resets the audio device's master volume.
    if (const UReedSettings* Settings = GetNetMode() == NM_DedicatedServer ? nullptr : UReedSettings::Get()) Settings->ApplySound();
    if (GetNetMode() != NM_DedicatedServer && GetWorld()->AllowAudioPlayback() && GetWorld()->GetAudioDeviceRaw())
    {
        bPlayingWind = true;
        UpdateWindAudio(0.f);
        MeadowBreeze->FadeIn(1.5f);
        RidgeWind->FadeIn(1.5f);
    }
    if (GetNetMode() == NM_DedicatedServer || !FApp::CanEverRender())
    {
        return;
    }

    // WoW: Howling Fjord golden-hour sun with god rays, soft skylight fill & real volumetric clouds.
    auto* Sun = NewObject<UDirectionalLightComponent>(this);
    Sun->SetMobility(EComponentMobility::Movable);
    Sun->SetWorldRotation(FRotator(-24.f, 38.f, 0.f));
    Sun->SetIntensity(4.8f);
    Sun->SetLightColor(FLinearColor(1.0f, 0.87f, 0.68f));
    Sun->SetIndirectLightingIntensity(1.45f);
    Sun->SetVolumetricScatteringIntensity(2.2f);
    Sun->SetAtmosphereSunLight(true);
    Sun->bEnableLightShaftOcclusion = true;
    Sun->OcclusionMaskDarkness = 0.30f;
    Sun->OcclusionDepthRange = 80000.f;
    Sun->bEnableLightShaftBloom = true;
    Sun->BloomScale = 0.42f;
    Sun->BloomThreshold = 1.15f;
    Sun->BloomMaxBrightness = 4.2f;
    Sun->BloomTint = FColor(255, 224, 168);
    Sun->LightSourceAngle = 1.5f;
    Sun->DynamicShadowDistanceMovableLight = 16000.f;
    Sun->DynamicShadowCascades = 4;
    Sun->CascadeDistributionExponent = 2.5f;
    Sun->ContactShadowLength = 0.06f;
    Sun->RegisterComponent();

    NewObject<USkyAtmosphereComponent>(this)->RegisterComponent();

    // Real UE 5.9 volumetric clouds replacing placeholder UFO spheres!
    auto* Clouds = NewObject<UVolumetricCloudComponent>(this);
    Clouds->LayerBottomAltitude = 2.5f;
    Clouds->LayerHeight = 4.0f;
    Clouds->TracingStartMaxDistance = 350.f;
    if (UMaterialInterface* CloudMat = LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Engine/EngineSky/VolumetricClouds/m_SimpleVolumetricCloud_Inst.m_SimpleVolumetricCloud_Inst")))
    {
        Clouds->Material = CloudMat;
    }
    Clouds->RegisterComponent();

    auto* Sky = NewObject<USkyLightComponent>(this);
    Sky->SetMobility(EComponentMobility::Movable);
    Sky->bRealTimeCapture = true;
    Sky->SetIntensity(1.15f);
    Sky->SetIndirectLightingIntensity(1.35f);
    Sky->SetVolumetricScatteringIntensity(1.0f);
    Sky->RegisterComponent();

    auto* Mist = NewObject<UExponentialHeightFogComponent>(this);
    Mist->SetFogDensity(0.012f);
    Mist->SetFogHeightFalloff(0.18f);
    Mist->SetStartDistance(450.f);
    Mist->SetFogInscatteringColor(FLinearColor(0.56f, 0.74f, 0.86f));
    Mist->DirectionalInscatteringExponent = 6.0f;
    Mist->DirectionalInscatteringLuminance = FLinearColor(1.0f, 0.84f, 0.56f);
    Mist->bEnableVolumetricFog = true;
    Mist->VolumetricFogScatteringDistribution = 0.45f;
    Mist->VolumetricFogAlbedo = FColor(232, 240, 248);
    Mist->VolumetricFogExtinctionScale = 1.35f;
    Mist->VolumetricFogDistance = 9500.f;
    Mist->VolumetricFogStartDistance = 120.f;
    Mist->RegisterComponent();

    // Unbound post-process volume for Lumen GI/reflections, warm vibrancy & subtle bloom.
    if (UWorld* World = GetWorld())
    {
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        if (APostProcessVolume* PPV = World->SpawnActor<APostProcessVolume>(FVector::ZeroVector, FRotator::ZeroRotator, Params))
        {
            PPV->bUnbound = true;
            PPV->bEnabled = true;
            PPV->Priority = 1.f;
            PPV->Settings.bOverride_BloomIntensity = true;
            PPV->Settings.BloomIntensity = 0.55f;
            PPV->Settings.bOverride_BloomThreshold = true;
            PPV->Settings.BloomThreshold = 1.05f;
            PPV->Settings.bOverride_AutoExposureMethod = true;
            PPV->Settings.AutoExposureMethod = AEM_Manual;
            // The stylized sun uses a fixed exposure independent of shutter speed, ISO and aperture.
            PPV->Settings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
            PPV->Settings.AutoExposureApplyPhysicalCameraExposure = false;
            PPV->Settings.bOverride_AutoExposureBias = true;
            PPV->Settings.AutoExposureBias = BaseExposure;
            ViewSettings = PPV;
            PPV->Settings.bOverride_ColorSaturation = true;
            PPV->Settings.ColorSaturation = FVector4(1.10, 1.10, 1.06, 1.0);
            PPV->Settings.bOverride_ColorContrast = true;
            PPV->Settings.ColorContrast = FVector4(1.04, 1.04, 1.04, 1.0);
            PPV->Settings.bOverride_VignetteIntensity = true;
            PPV->Settings.VignetteIntensity = 0.22f;
            PPV->Settings.bOverride_DynamicGlobalIlluminationMethod = true;
            PPV->Settings.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::Lumen;
            PPV->Settings.bOverride_ReflectionMethod = true;
            PPV->Settings.ReflectionMethod = EReflectionMethod::Lumen;
        }
    }

    using ReedShapes::Part;
    using ReedShapes::TexturedPart;
    // Outer valley floor beneath the clearing meadow to frame high-altitude views.
    TexturedPart(this, RootComponent, TEXT("Cylinder"), FVector(0, 0, -28), FVector(165, 165, .5),
        FLinearColor(.68f, .80f, .70f), EReedMaterialPreset::MeadowGrass, 28.f);
    TexturedPart(this, RootComponent, TEXT("Cylinder"), FVector(0, 0, -26), FVector(79, 79, .5),
        FLinearColor(.86f, .92f, .82f), EReedMaterialPreset::MeadowGrass, 16.f);
    TexturedPart(this, RootComponent, TEXT("Cylinder"), FVector(0, 0, -10), FVector(35, 35, .2),
        FLinearColor(.94f, .98f, .90f), EReedMaterialPreset::MeadowGrass, 9.f);
    FRandomStream Seeds(614);
    for (int32 Side = 0; Side < 24; ++Side)
    {
        if (Side == 18)
        {
            continue;
        }
        const FRotator Turn(0, 15.f * Side, 0);
        const FVector Out = Turn.Vector();
        const FVector Across = Turn.RotateVector(FVector::RightVector);
        const bool bEasternArc = Out.X > 0.55;
        const float ExtraRadius = bEasternArc ? 500.f : 0.f;
        const FVector Bank = Out * (1870.f + ExtraRadius);
        if (bEasternArc)
        {
            // Keep mossy angular granite crags framing the far shore behind the river.
            ReedShapes::SculptedRock(this, RootComponent, Bank + FVector(0, 0, -25), Turn,
                FVector(210.f, 440.f, Seeds.FRandRange(125.f, 205.f)),
                100 + Side * 7, FLinearColor(.74f, .80f, .76f), EReedMaterialPreset::CliffStone, 3.0f);
        }
        else
        {
            // Trelleborg turf-and-timber ring rampart framing the clearing perimeter.
            ReedShapes::RingRampartSegment(this, RootComponent, Bank, Turn,
                510.f, 240.f, 165.f, 100 + Side * 7);
        }
        // Towering distant Nordic fjord cliff walls framing the horizon.
        ReedShapes::SculptedRock(this, RootComponent, Out * (Seeds.FRandRange(3700, 5000) + ExtraRadius),
            Turn + FRotator(0, Seeds.FRandRange(-15.f, 15.f), 0),
            FVector(950.f, 1350.f, Seeds.FRandRange(520.f, 1250.f)),
            200 + Side * 13, FLinearColor(.56f, .64f, .70f), EReedMaterialPreset::CliffStone, 5.5f);

        // Tall sculpted Nordic spruce pines (6-tier drooping serrated boughs) replacing broccoli spheres!
        const FVector Trunk = Out * (Seeds.FRandRange(2050, 2670) + ExtraRadius);
        const float TreeH = Seeds.FRandRange(480.f, 880.f);
        const float CrownR = TreeH * Seeds.FRandRange(0.32f, 0.42f);
        const FRotator TreeRot(Seeds.FRandRange(-3.f, 3.f), Seeds.FRandRange(0.f, 360.f), Seeds.FRandRange(-3.f, 3.f));
        ReedShapes::NordicPine(this, RootComponent, Trunk, TreeRot, TreeH, CrownR, 300 + Side * 17);

        // Scatter 3D wild-grass tufts around each tree base & clearing rim.
        for (int32 gt = 0; gt < 2; ++gt)
        {
            const FVector TuftPos = Out * (Seeds.FRandRange(1280, 1680) + (bEasternArc ? 350.f : 0.f)) + Across * Seeds.FRandRange(-190, 190);
            if (TuftPos.X < 900.0 || TuftPos.X > 2020.0)
            {
                ReedShapes::GrassTuft(this, RootComponent, TuftPos, Seeds.FRandRange(0.f, 360.f),
                    Seeds.FRandRange(0.85f, 1.45f), FLinearColor(0.92f, 0.98f, 0.84f));
            }
        }
        for (int32 Reed = -1; Reed <= 1; ++Reed)
        {
            const FVector Stem = Out * (Seeds.FRandRange(1550, 1680) + ExtraRadius) + Across * (Reed * 30 + 70);
            const float Length = Seeds.FRandRange(65, 145);
            TexturedPart(this, RootComponent, TEXT("Cylinder"), Stem + FVector(0, 0, Length / 2),
                FVector(.061, .061, Length / 100), FLinearColor(.68f, .78f, .36f),
                EReedMaterialPreset::WovenRush, 1.f);
            TexturedPart(this, RootComponent, TEXT("Sphere"), Stem + FVector(0, 0, Length),
                FVector(.15, .15, .38), FLinearColor(.92f, .58f, .24f),
                EReedMaterialPreset::WovenRush, 1.f);
        }
    }

    // Matching mossy crags for the NE and SE radial step connectors.
    const float GapAngles[] = { 52.5f, 307.5f };
    for (int32 GIdx = 0; GIdx < 2; ++GIdx)
    {
        const FRotator Turn(0.f, GapAngles[GIdx], 0.f);
        ReedShapes::SculptedRock(this, RootComponent, Turn.Vector() * 2100.0 + FVector(0, 0, -25), Turn,
            FVector(340.f, 220.f, 165.f), 500 + GIdx * 11, FLinearColor(.74f, .80f, .76f), EReedMaterialPreset::CliffStone, 3.0f);
    }

    // Iconic Trelleborg Viking ring fortress landmarks (strictly outside gameplay/smoke corridors!):
    // 1. Cardinal Trelleborg Timber Gates:
    //    North Gate (open tunnel leading onto the Launch Ramp, with twin ember braziers)
    ReedShapes::TrelleborgGate(this, RootComponent, FVector(0.0, -1740.0, 0.0), FRotator(0.f, 90.f, 0.f),
        640.f, 200.f, 350.f, false, true);
    //    South Gate & West Gate (recessed barred oak doors + twin ember braziers)
    ReedShapes::TrelleborgGate(this, RootComponent, FVector(0.0, 1800.0, 0.0), FRotator(0.f, -90.f, 0.f),
        340.f, 180.f, 290.f, true, true);
    ReedShapes::TrelleborgGate(this, RootComponent, FVector(-1800.0, 0.0, 0.0), FRotator(0.f, 0.f, 0.f),
        340.f, 180.f, 290.f, true, true);
    //    East River Gateposts framing the wide avenue toward the clay bank & river ford
    for (double SideY : { -420.0, 420.0 })
    {
        TexturedPart(this, RootComponent, TEXT("Cylinder"), FVector(920.0, SideY, 130.0),
            FVector(0.28, 0.28, 2.70), FLinearColor(0.56f, 0.42f, 0.30f), EReedMaterialPreset::TreeBark, 2.f);
        ReedShapes::CurvedHorn(this, RootComponent, FVector(920.0, SideY, 260.0),
            FRotator(16.f, SideY < 0 ? -90.f : 90.f, 0.f), 58.f, 7.5f, 32.f, 0.f,
            FLinearColor(0.46f, 0.34f, 0.24f), EReedMaterialPreset::TreeBark);
        TexturedPart(this, RootComponent, TEXT("Cube"), FVector(920.0, SideY + (SideY < 0 ? 34.0 : -34.0), 215.0),
            FVector(0.18, 0.18, 0.26), FLinearColor(1.0f, 0.68f, 0.24f),
            EReedMaterialPreset::CarvedRune, 1.f, FRotator::ZeroRotator, false);
        auto* GateGlow = NewObject<UPointLightComponent>(this);
        GateGlow->SetupAttachment(RootComponent);
        GateGlow->SetRelativeLocation(FVector(920.0, SideY + (SideY < 0 ? 40.0 : -40.0), 215.0));
        GateGlow->SetIntensity(1400.f);
        GateGlow->SetLightColor(FLinearColor(1.0f, 0.58f, 0.20f));
        GateGlow->SetAttenuationRadius(650.f);
        GateGlow->SetCastShadows(false);
        GateGlow->RegisterComponent();
    }

    // 2. Axial Trelleborg plank cross-avenue & inner ring-street (ground-level, shadowless).
    const FLinearColor RoadWood(0.68f, 0.54f, 0.40f);
    TexturedPart(this, RootComponent, TEXT("Cube"), FVector(0.0, 20.0, 0.4),
        FVector(32.40, 2.20, 0.012), RoadWood, EReedMaterialPreset::TreeBark, 8.f, FRotator(0.f, 90.f, 0.f), false);
    TexturedPart(this, RootComponent, TEXT("Cube"), FVector(-375.0, 0.0, 0.42),
        FVector(25.30, 2.20, 0.012), RoadWood, EReedMaterialPreset::TreeBark, 8.f, FRotator::ZeroRotator, false);
    TexturedPart(this, RootComponent, TEXT("Cylinder"), FVector(0.0, 0.0, 0.45),
        FVector(5.20, 5.20, 0.010), FLinearColor(0.76f, 0.78f, 0.76f), EReedMaterialPreset::CliffStone, 3.f, FRotator::ZeroRotator, false);
    for (int32 rs = 0; rs < 18; ++rs)
    {
        const float AngleDeg = 82.f + rs * (180.f / 17.f);
        const FRotator Rot(0.f, AngleDeg, 0.f);
        TexturedPart(this, RootComponent, TEXT("Cube"), Rot.Vector() * 1520.0 + FVector(0, 0, 0.38),
            FVector(1.30, 3.10, 0.010), RoadWood, EReedMaterialPreset::TreeBark, 2.f, Rot, false);
    }

    // 3. Cozy Pallet-Town-scale curved Trelleborg cottages & far-shore boathouse (shared with HouseCol0..4).
    for (const FHouseDef& H : GHouses)
    {
        ReedShapes::VikingHouse(this, RootComponent, H.Location, H.Rotation,
            H.Length, H.Width, H.WallHeight, H.RoofTint, H.bHasPorchHearth);
    }
    // Yrsa's wooden net-drying frame & woven reed baskets beside the SW cottage.
    TexturedPart(this, RootComponent, TEXT("Cylinder"), FVector(-820.0, 960.0, 68.0),
        FVector(0.09, 0.09, 1.36), FLinearColor(0.54f, 0.40f, 0.28f), EReedMaterialPreset::TreeBark, 1.f);
    TexturedPart(this, RootComponent, TEXT("Cylinder"), FVector(-730.0, 910.0, 68.0),
        FVector(0.09, 0.09, 1.36), FLinearColor(0.54f, 0.40f, 0.28f), EReedMaterialPreset::TreeBark, 1.f);
    TexturedPart(this, RootComponent, TEXT("Cube"), FVector(-775.0, 935.0, 126.0),
        FVector(0.08, 1.24, 0.08), FLinearColor(0.54f, 0.40f, 0.28f), EReedMaterialPreset::TreeBark, 1.f, FRotator(0.f, -28.f, 0.f));
    TexturedPart(this, RootComponent, TEXT("Cube"), FVector(-775.0, 935.0, 74.0),
        FVector(0.04, 0.96, 0.92), FLinearColor(0.84f, 0.78f, 0.62f), EReedMaterialPreset::WovenCloth, 2.f, FRotator(0.f, -28.f, 0.f));
    for (int32 bk = 0; bk < 2; ++bk)
    {
        TexturedPart(this, RootComponent, TEXT("Cylinder"), FVector(-805.0 + bk * 44.0, 1005.0 - bk * 18.0, 20.0),
            FVector(0.32, 0.32, 0.38), FLinearColor(0.88f, 0.72f, 0.40f), EReedMaterialPreset::WovenRush, 1.5f);
    }

    // 4. Four carved Norse standing RuneStone monoliths framing the inner cross-plaza corners (shared with RuneStoneCol0..3).
    for (const FRuneStoneDef& Def : GRuneStones)
    {
        ReedShapes::RuneStone(this, RootComponent, Def.Location, Def.Rotation, Def.Height, Def.Width, Def.GlowColor);
    }

    // 5. Weathered wooden riverbank mooring posts, low landing pier & beached clinker faering skiff.
    for (double PostY : { -780.0, -340.0, 340.0, 780.0 })
    {
        TexturedPart(this, RootComponent, TEXT("Cylinder"), FVector(1365.0, PostY, 48.0),
            FVector(0.18, 0.18, 1.15), FLinearColor(0.62f, 0.48f, 0.36f),
            EReedMaterialPreset::TreeBark, 1.5f, FRotator(0.f, 0.f, PostY < 0 ? 4.f : -4.f));
    }
    TexturedPart(this, RootComponent, TEXT("Cube"), FVector(1410.0, 480.0, 10.0),
        FVector(2.20, 0.96, 0.10), FLinearColor(0.66f, 0.50f, 0.36f), EReedMaterialPreset::TreeBark, 2.f);
    for (double px : { 1320.0, 1500.0 })
    {
        for (double py : { 438.0, 522.0 })
        {
            TexturedPart(this, RootComponent, TEXT("Cylinder"), FVector(px, py, 16.0),
                FVector(0.14, 0.14, 0.56), FLinearColor(0.46f, 0.34f, 0.24f), EReedMaterialPreset::TreeBark, 1.f);
        }
    }
    ReedShapes::VikingBoat(this, RootComponent, FVector(1290.0, 620.0, 10.0),
        FRotator(4.f, 165.f, 6.f), 420.f, 135.f, 62.f, false);

    // Wet clay bank (X in [920, 1380], |Y| <= 950).
    FRandomStream RiverSeeds(881);
    TexturedPart(this, RootComponent, TEXT("Cube"), FVector(1150, 0, 0.25),
        FVector(4.60, 19.0, 0.015), FLinearColor(.92f, .82f, .72f),
        EReedMaterialPreset::WetClay, 6.f);
    TexturedPart(this, RootComponent, TEXT("Cube"), FVector(1335, 0, 0.35),
        FVector(0.90, 18.8, 0.015), FLinearColor(.72f, .64f, .56f),
        EReedMaterialPreset::WetClay, 3.f, FRotator::ZeroRotator, true, 0.22f);
    for (int32 Patch = 0; Patch < 14; ++Patch)
    {
        const double PX = RiverSeeds.FRandRange(970, 1320);
        const double PY = RiverSeeds.FRandRange(-840, 840);
        const double SX = RiverSeeds.FRandRange(1.0, 2.1);
        const double SY = RiverSeeds.FRandRange(1.4, 3.0);
        const bool bPuddle = (Patch % 3) == 0;
        TexturedPart(this, RootComponent, TEXT("Cylinder"), FVector(PX, PY, bPuddle ? 0.90 : 0.65),
            FVector(SX, SY, 0.012),
            bPuddle ? FLinearColor(.42f, .46f, .48f) : FLinearColor(.98f, .84f, .70f),
            EReedMaterialPreset::WetClay, 2.f,
            FRotator(0, RiverSeeds.FRandRange(-20, 20), 0), true,
            bPuddle ? 0.08f : 0.38f);
    }

    // Shallow river (X in [1380, 1980], |Y| <= 1150) using WoW: Forever flowing PBR water shader.
    TexturedPart(this, RootComponent, TEXT("Cube"), FVector(1680, 0, 1.5),
        FVector(6.00, 23.0, 0.03), FLinearColor::White,
        EReedMaterialPreset::RiverWater, 6.f, FRotator::ZeroRotator, false);

    // Subtle translucent foam/current streaks drifting along +Y to telegraph downstream flow.
    for (int32 Col = 0; Col < 5; ++Col)
    {
        const double SX = 1455.0 + Col * 112.0;
        for (int32 Row = -4; Row <= 4; ++Row)
        {
            const double SY = Row * 235.0 + ((Col % 2) * 85.0);
            if (FMath::Abs(SY) > 1030.0)
            {
                continue;
            }
            const bool bBright = ((Col + Row) & 1) == 0;
            UStaticMeshComponent* Streak = TexturedPart(this, RootComponent, TEXT("Cube"), FVector(SX, SY, 3.05),
                FVector(bBright ? 0.14 : 0.09, bBright ? 1.35 : 0.95, 0.006),
                bBright ? FLinearColor(.78f, .96f, 1.0f) : FLinearColor(.56f, .86f, .94f),
                EReedMaterialPreset::WindMist, 1.f, FRotator::ZeroRotator, false, -1.f,
                bBright ? 0.34f : 0.20f);
            RiverStreaks.Add({ Streak, SX, SY, 3.05 });
        }
    }

    // Smooth river pebbles and low stepping stones.
    for (int32 Stone = 0; Stone < 16; ++Stone)
    {
        const double SX = RiverSeeds.FRandRange(1420, 1940);
        const double SY = RiverSeeds.FRandRange(-1040, 1040);
        const float ScaleXY = RiverSeeds.FRandRange(0.28f, 0.62f);
        TexturedPart(this, RootComponent, TEXT("Sphere"), FVector(SX, SY, 1.6),
            FVector(ScaleXY * 1.15f, ScaleXY, RiverSeeds.FRandRange(0.10f, 0.18f)),
            (Stone % 2) == 0 ? FLinearColor(.78f, .80f, .78f) : FLinearColor(.88f, .82f, .74f),
            EReedMaterialPreset::CliffStone, 1.5f,
            FRotator(0, RiverSeeds.FRandRange(0, 180), 0), true, 0.42f);
    }

    // Subtle pale gravel-shoal bar marking the calmer ford (X in [1380, 1980], |Y| <= 140).
    TexturedPart(this, RootComponent, TEXT("Cube"), FVector(1680.0, 0.0, 3.5),
        FVector(5.90, 2.70, 0.008), FLinearColor(.86f, .92f, .86f),
        EReedMaterialPreset::CliffStone, 4.f, FRotator::ZeroRotator, false);
    for (int32 Shoal = 0; Shoal < 10; ++Shoal)
    {
        const double GX = RiverSeeds.FRandRange(1410, 1950);
        const double GY = RiverSeeds.FRandRange(-125, 125);
        const float GScale = RiverSeeds.FRandRange(0.24f, 0.52f);
        TexturedPart(this, RootComponent, TEXT("Cylinder"), FVector(GX, GY, 3.5),
            FVector(GScale * 1.2f, GScale, 0.01f),
            (Shoal % 2) == 0 ? FLinearColor(.94f, .95f, .88f) : FLinearColor(.84f, .88f, .80f),
            EReedMaterialPreset::CliffStone, 1.2f,
            FRotator(0, RiverSeeds.FRandRange(0, 180), 0), false);
    }

    // Reed clumps flanking both banks, leaving the central crossing corridor open.
    for (int32 BankSide = 0; BankSide < 2; ++BankSide)
    {
        const double BaseX = BankSide == 0 ? 1360.0 : 2000.0;
        const double ClumpY[] = { -900.0, -640.0, -370.0, 370.0, 640.0, 900.0 };
        for (double CY : ClumpY)
        {
            for (int32 Stalk = -1; Stalk <= 1; ++Stalk)
            {
                const double OX = BaseX + RiverSeeds.FRandRange(-18.0, 18.0);
                const double OY = CY + Stalk * 26.0 + RiverSeeds.FRandRange(-10.0, 10.0);
                const float Height = RiverSeeds.FRandRange(80.f, 145.f);
                TexturedPart(this, RootComponent, TEXT("Cylinder"), FVector(OX, OY, Height / 2.f),
                    FVector(.06f, .06f, Height / 100.f), FLinearColor(.64f, .76f, .36f),
                    EReedMaterialPreset::WovenRush, 1.f);
                TexturedPart(this, RootComponent, TEXT("Sphere"), FVector(OX, OY, Height),
                    FVector(.14f, .14f, .36f), FLinearColor(.90f, .56f, .24f),
                    EReedMaterialPreset::WovenRush, 1.f);
            }
        }
    }

    // Far shore (X in [1980, 2320], |Y| <= 1050): mossy green-gold strip.
    TexturedPart(this, RootComponent, TEXT("Cube"), FVector(2150, 0, 0.1),
        FVector(3.40, 21.0, 0.018), FLinearColor(.88f, .96f, .78f),
        EReedMaterialPreset::MeadowGrass, 6.f);
    for (int32 Moss = 0; Moss < 10; ++Moss)
    {
        const double MX = RiverSeeds.FRandRange(2030, 2260);
        const double MY = RiverSeeds.FRandRange(-920, 920);
        TexturedPart(this, RootComponent, TEXT("Cylinder"), FVector(MX, MY, 0.72),
            FVector(RiverSeeds.FRandRange(0.9, 1.8), RiverSeeds.FRandRange(1.2, 2.5), 0.012),
            FLinearColor(.96f, 1.0f, .78f),
            EReedMaterialPreset::FoliageCanopy, 2.f,
            FRotator(0, RiverSeeds.FRandRange(-25, 25), 0));
    }

    // Northern Launch Ramp slab matching LaunchRamp collision box exactly.
    TexturedPart(this, RootComponent, TEXT("Cube"), FVector(0, -2450, 425),
        FVector(17.5, 5.6, 0.5), FLinearColor(.92f, .90f, .86f),
        EReedMaterialPreset::CliffStone, 5.f, FRotator(31.f, -90.f, 0.f));
    // Soft stone apron guiding the eye north from the clearing edge to the ramp foot.
    TexturedPart(this, RootComponent, TEXT("Cube"), FVector(0, -1580, 0.35),
        FVector(5.2, 3.2, 0.015), FLinearColor(.94f, .90f, .82f),
        EReedMaterialPreset::CliffStone, 3.f);

    // Launch Cliff Plateau rock block and mossy overlook cap (top at Z = 900).
    TexturedPart(this, RootComponent, TEXT("Cube"), FVector(0, -3650, 450),
        FVector(14.0, 10.0, 9.0), FLinearColor(.84f, .88f, .90f),
        EReedMaterialPreset::CliffStone, 6.f);
    TexturedPart(this, RootComponent, TEXT("Cube"), FVector(0, -3650, 899.0),
        FVector(13.8, 9.8, 0.04), FLinearColor(.92f, .98f, .88f),
        EReedMaterialPreset::MeadowGrass, 6.f);
    // Flank buttresses anchoring the cliff visually into the fjord basin (kept below Z = 885).
    TexturedPart(this, RootComponent, TEXT("Cube"), FVector(-760, -3620, 320),
        FVector(3.4, 7.6, 6.4), FLinearColor(.78f, .84f, .88f),
        EReedMaterialPreset::CliffStone, 5.f, FRotator(0.f, 12.f, 0.f));
    TexturedPart(this, RootComponent, TEXT("Cube"), FVector(780, -3600, 350),
        FVector(3.6, 7.2, 7.0), FLinearColor(.80f, .86f, .90f),
        EReedMaterialPreset::CliffStone, 5.f, FRotator(0.f, -10.f, 0.f));
    TexturedPart(this, RootComponent, TEXT("Cube"), FVector(40, -4220, 290),
        FVector(10.5, 3.8, 5.8), FLinearColor(.76f, .82f, .86f),
        EReedMaterialPreset::CliffStone, 5.f);

    // Two warm woven launch pennants/poles flanking the cliff overlook at (+-280, -3180, 900).
    for (int32 SideIdx = 0; SideIdx < 2; ++SideIdx)
    {
        const double PX = SideIdx == 0 ? -280.0 : 280.0;
        const FLinearColor BannerColor = SideIdx == 0
            ? FLinearColor(.92f, .52f, .16f)
            : FLinearColor(.92f, .76f, .32f);
        TexturedPart(this, RootComponent, TEXT("Cylinder"), FVector(PX, -3180.0, 1030.0),
            FVector(0.11, 0.11, 2.60), FLinearColor(.76f, .64f, .54f),
            EReedMaterialPreset::TreeBark, 2.f);
        UStaticMeshComponent* Banner = TexturedPart(this, RootComponent, TEXT("Cube"), FVector(PX, -3238.0, 1135.0),
            FVector(0.05, 1.15, 0.34), BannerColor,
            EReedMaterialPreset::WovenCloth, 2.f, FRotator(-4.f, 0.f, 0.f));
        Pennants.Add({ Banner, static_cast<float>(SideIdx * 1.7f) });
        Part(this, RootComponent, TEXT("Sphere"), FVector(PX, -3180.0, 1166.0),
            FVector(0.18, 0.18, 0.18), FLinearColor(.92f, .76f, .36f));
    }

    // Extended northern fjord water sheet beyond the cliff base using flowing PBR water shader.
    TexturedPart(this, RootComponent, TEXT("Cube"), FVector(0, -5500, 1.5),
        FVector(140.0, 54.0, 0.03), FLinearColor::White,
        EReedMaterialPreset::FjordWater, 24.f, FRotator::ZeroRotator, false);

    // Moored Viking longship / knarr gently bobbing below the Launch Cliff overlook.
    FjordShipPivot = ReedShapes::VikingBoat(this, RootComponent, FVector(-680.0, -4850.0, 14.0),
        FRotator(0.f, 22.f, 0.f), 1150.f, 280.f, 125.f, true, FLinearColor(0.84f, 0.24f, 0.14f));

    // Three thermals: stacked translucent glowing mist rings ascending from Z = 250 to 2400.
    struct FThermalVisual
    {
        double X;
        double Y;
        double Radius;
    };
    const FThermalVisual ThermalVisuals[] = {
        { -900.0, -1500.0, 480.0 },
        { 1650.0, -900.0, 480.0 },
        { 900.0, -3400.0, 520.0 },
    };
    for (int32 TIdx = 0; TIdx < 3; ++TIdx)
    {
        const FThermalVisual& Thermal = ThermalVisuals[TIdx];
        for (int32 Ring = 0; Ring < 6; ++Ring)
        {
            const double HeightOffset = Ring * 360.0;
            const double RingRadius = Thermal.Radius * (0.94 + Ring * 0.018);
            const FLinearColor MistColor = (Ring % 2 == 0)
                ? FLinearColor(.78f, .92f, .97f)
                : FLinearColor(.89f, .96f, .99f);
            USceneComponent* RingPivot = NewObject<USceneComponent>(this);
            RingPivot->SetupAttachment(RootComponent);
            RingPivot->SetRelativeLocation(FVector(Thermal.X, Thermal.Y, 250.0 + HeightOffset));
            RingPivot->RegisterComponent();
            ThermalRings.Add({ RingPivot, Thermal.X, Thermal.Y, HeightOffset,
                (Ring % 2 == 0) ? 18.f : -14.f });
            constexpr int32 Segments = 12;
            const double ArcScaleY = (2.0 * PI * RingRadius / Segments) * 0.72 / 100.0;
            for (int32 Seg = 0; Seg < Segments; ++Seg)
            {
                const float AngleDeg = Seg * (360.f / Segments) + Ring * 14.f;
                const FRotator Rot(0.f, AngleDeg, 0.f);
                const FVector Offset = Rot.Vector() * RingRadius;
                TexturedPart(this, RingPivot, TEXT("Cube"), Offset,
                    FVector(0.16, ArcScaleY, 0.14), MistColor,
                    EReedMaterialPreset::WindMist, 1.f, Rot, false, -1.f, 0.28f);
            }
        }
    }

    // Ridge-lift band: translucent glowing horizontal wind-ribbon strips along Y = -2550, Z = 750..1200.
    const double RibbonHeights[] = { 750.0, 960.0, 1180.0 };
    for (int32 Row = 0; Row < 3; ++Row)
    {
        for (int32 Col = -2; Col <= 2; ++Col)
        {
            const double RX = Col * 580.0 + (Row % 2 == 0 ? -90.0 : 90.0);
            const double RY = -2550.0 + ((Col + Row) % 2 == 0 ? -95.0 : 75.0);
            const double RZ = RibbonHeights[Row] + (Col % 2 == 0 ? 0.0 : 35.0);
            const FVector BasePos(RX, RY, RZ);
            const float BaseYaw = Col * 4.f;
            UStaticMeshComponent* Ribbon = TexturedPart(this, RootComponent, TEXT("Cube"), BasePos,
                FVector(3.2, 0.12, 0.08),
                Row == 1 ? FLinearColor(.86f, .96f, 1.0f) : FLinearColor(.75f, .90f, .98f),
                EReedMaterialPreset::WindMist, 1.f, FRotator(0.f, BaseYaw, 0.f), false, -1.f, 0.26f);
            WindRibbons.Add({ Ribbon, BasePos, static_cast<float>(Row * 1.1f + Col * 0.7f), BaseYaw });
        }
    }

    // Jagged sculpted fjord sea-stacks framing the wider flight circuit (no flat cylinders or UFO clouds!).
    const FVector Spires[] = {
        FVector(-3200, -4900, 0),
        FVector(-5100, -3700, 0),
        FVector(-4700, -1350, 0),
        FVector(3250, -5200, 0),
        FVector(5000, -3500, 0),
        FVector(5200, -900, 0),
        FVector(-1200, -6300, 0),
        FVector(2100, -6400, 0),
        FVector(4300, 2700, 0),
        FVector(-4500, 2400, 0),
    };
    FRandomStream FjordSeeds(409);
    for (int32 SIdx = 0; SIdx < UE_ARRAY_COUNT(Spires); ++SIdx)
    {
        const FVector& Base = Spires[SIdx];
        const float SpireHeight = FjordSeeds.FRandRange(1100.f, 2200.f);
        const float SpireWidth = FjordSeeds.FRandRange(480.f, 820.f);
        ReedShapes::SculptedRock(this, RootComponent, Base + FVector(0, 0, SpireHeight * 0.42f),
            FRotator(FjordSeeds.FRandRange(-5.f, 5.f), FjordSeeds.FRandRange(0.f, 180.f), FjordSeeds.FRandRange(-5.f, 5.f)),
            FVector(SpireWidth, SpireWidth * 0.78f, SpireHeight * 0.56f), 800 + SIdx * 19,
            FLinearColor(.70f, .78f, .86f), EReedMaterialPreset::CliffStone, 5.0f);
        // Perched Nordic pines crowning distant sea-stacks.
        ReedShapes::NordicPine(this, RootComponent, Base + FVector(0, 0, SpireHeight * 0.88f),
            FRotator(0.f, FjordSeeds.FRandRange(0.f, 360.f), 0.f), 420.f, 165.f, 950 + SIdx * 7);
    }
}

void AReedClearing::OnInstrumentHeard(const FVector& At)
{
    if (!bPlayingWind) return;
    for (const ULocalPlayer* Local : GetGameInstance()->GetLocalPlayers())
    {
        const APlayerController* Controller = Local->GetPlayerController(GetWorld());
        const APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
        if (Pawn && FVector::Dist(Pawn->GetActorLocation(), At) <= JamEarshot) JamRemaining = JamRest;
    }
}

void AReedClearing::UpdateWindAudio(float DeltaSeconds)
{
    // One stereo mix per world. Local partners share the output, remote riders have their own.
    float TotalExposure = 0.f;
    int32 Listeners = 0;
    for (const ULocalPlayer* Local : GetGameInstance()->GetLocalPlayers())
    {
        const APlayerController* Controller = Local->GetPlayerController(GetWorld());
        if (const APawn* Pawn = Controller ? Controller->GetPawn() : nullptr)
        {
            TotalExposure += ExposureAt(Pawn->GetActorLocation());
            ++Listeners;
        }
    }
    const float Target = Listeners ? TotalExposure / Listeners : WindExposure;
    WindExposure = FMath::FInterpTo(WindExposure, Target, DeltaSeconds, 1.6f);
    const float Volume = FMath::Clamp(WindVolume.GetValueOnGameThread(), 0.f, 1.f) * UReedSettings::Volume(EReedSound::Ambience);
    // Equal-power crossfade. The two SoundWaves keep their place through silent stretches.
    const float Angle = WindExposure * HALF_PI;
    const float BreezeGain = Volume * .52f * FMath::Max(0.f, FMath::Cos(Angle));
    const float RidgeGain = Volume * .64f * FMath::Sin(Angle);
    if (!FMath::IsNearlyEqual(MeadowBreeze->VolumeMultiplier, BreezeGain))
        MeadowBreeze->SetVolumeMultiplier(BreezeGain);
    if (!FMath::IsNearlyEqual(RidgeWind->VolumeMultiplier, RidgeGain))
        RidgeWind->SetVolumeMultiplier(RidgeGain);

    // Let the horn carry over the same wind. Only the instruments make room for it.
    HornRemaining = FMath::Max(0.f, HornRemaining - DeltaSeconds);
    const bool bCalling = HornRemaining > 0.f;
    MusicGain = FMath::FInterpTo(MusicGain, bCalling ? .16f : 1.f, DeltaSeconds, bCalling ? 12.f : 1.1f);
    JamRemaining = FMath::Max(0.f, JamRemaining - DeltaSeconds);
    const bool bJamming = JamRemaining > 0.f;
    JamGain = FMath::FInterpTo(JamGain, bJamming ? JamFloor : 1.f, DeltaSeconds, bJamming ? 3.f : .35f);
    const float Gain = .18f * MusicGain * JamGain * FMath::Clamp(MusicVolume.GetValueOnGameThread(), 0.f, 1.f) * UReedSettings::Volume(EReedSound::Music);
    if (!FMath::IsNearlyEqual(Homewind->VolumeMultiplier, Gain))
        Homewind->SetVolumeMultiplier(Gain);

    // Count the quiet interval from the end of the piece, once for all local listeners.
    if (!Homewind->IsPlaying() && Listeners && Gain > 0.f && !bCalling && !bJamming)
    {
        QuietSeconds -= DeltaSeconds;
        if (QuietSeconds <= 0.f)
        {
            Homewind->Play();
            QuietSeconds = FMath::FRandRange(180.f, 300.f);
        }
    }
}

void AReedClearing::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (bPlayingWind) UpdateWindAudio(DeltaSeconds);
    if (GetNetMode() == NM_DedicatedServer || !FApp::CanEverRender())
    {
        return;
    }

    if (APostProcessVolume* View = ViewSettings.Get())
    {
        const UReedSettings* Settings = UReedSettings::Get();
        View->Settings.AutoExposureBias = BaseExposure + (Settings ? FMath::Clamp(Settings->Brightness, -1.f, 1.f) : 0.f);
    }

    VisualTime += DeltaSeconds;
    constexpr double ThermalSpan = 2160.0;
    for (FThermalRingAnim& Ring : ThermalRings)
    {
        if (USceneComponent* Pivot = Ring.Pivot.Get())
        {
            const double Z = 250.0 + FMath::Fmod(Ring.HeightOffset + VisualTime * 95.0, ThermalSpan);
            const float Yaw = FMath::Fmod(static_cast<float>(VisualTime) * Ring.SpinDegPerSec, 360.f);
            Pivot->SetRelativeLocation(FVector(Ring.BaseX, Ring.BaseY, Z));
            Pivot->SetRelativeRotation(FRotator(0.f, Yaw, 0.f));
        }
    }

    for (FWindRibbonAnim& Ribbon : WindRibbons)
    {
        if (UStaticMeshComponent* Mesh = Ribbon.Mesh.Get())
        {
            const float T = static_cast<float>(VisualTime) * 1.4f + Ribbon.Phase;
            const FVector Offset(FMath::Sin(T) * 75.f, FMath::Cos(T * 0.7f) * 28.f, FMath::Sin(T * 1.3f) * 18.f);
            Mesh->SetRelativeLocation(Ribbon.BasePos + Offset);
            Mesh->SetRelativeRotation(FRotator(0.f, Ribbon.BaseYaw + FMath::Sin(T * 0.8f) * 4.f, 0.f));
        }
    }

    for (FPennantAnim& Pennant : Pennants)
    {
        if (UStaticMeshComponent* Mesh = Pennant.Mesh.Get())
        {
            const float T = static_cast<float>(VisualTime) * 3.1f + Pennant.Phase;
            Mesh->SetRelativeRotation(FRotator(-4.f, FMath::Sin(T) * 12.f, FMath::Sin(T * 1.7f) * 4.f));
        }
    }

    const UWorld* World = GetWorld();
    const double DriftSpeed = (World && IsSurgeActive(World->GetTimeSeconds())) ? 165.0 : 65.0;
    for (FRiverStreakAnim& Streak : RiverStreaks)
    {
        if (UStaticMeshComponent* Mesh = Streak.Mesh.Get())
        {
            Streak.Y += DriftSpeed * DeltaSeconds;
            if (Streak.Y > 1030.0) Streak.Y = -1030.0 + (Streak.Y - 1030.0);
            Mesh->SetRelativeLocation(FVector(Streak.BaseX, Streak.Y, Streak.Z));
        }
    }

    if (USceneComponent* Ship = FjordShipPivot.Get())
    {
        Ship->SetRelativeLocation(FVector(-680.0, -4850.0, 14.0 + FMath::Sin(VisualTime * 1.1) * 5.0));
        Ship->SetRelativeRotation(FRotator(
            FMath::Sin(VisualTime * 0.85) * 1.6f,
            22.f,
            FMath::Cos(VisualTime * 1.15) * 2.6f));
    }
}
