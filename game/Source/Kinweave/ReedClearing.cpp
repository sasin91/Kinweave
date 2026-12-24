#include "ReedClearing.h"

#include "Components/BoxComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "EngineUtils.h"
#include "Misc/App.h"
#include "ReedMat.h"
#include "ReedShapes.h"

AReedClearing::AReedClearing()
{
    bReplicates = true;
    bAlwaysRelevant = true;
    PrimaryActorTick.bCanEverTick = true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Clearing")));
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
    if (GetNetMode() == NM_DedicatedServer || !FApp::CanEverRender())
    {
        return;
    }

    auto* Sun = NewObject<UDirectionalLightComponent>(this);
    Sun->SetMobility(EComponentMobility::Movable);
    Sun->SetWorldRotation(FRotator(-34.f, 40.f, 0.f));
    Sun->SetIntensity(4.2f);
    Sun->SetLightColor(FLinearColor(1.f, .86f, .68f));
    Sun->SetAtmosphereSunLight(true);
    Sun->RegisterComponent();
    NewObject<USkyAtmosphereComponent>(this)->RegisterComponent();
    auto* Sky = NewObject<USkyLightComponent>(this);
    Sky->SetMobility(EComponentMobility::Movable);
    Sky->bRealTimeCapture = true;
    Sky->SetIntensity(0.85f);
    Sky->RegisterComponent();
    auto* Mist = NewObject<UExponentialHeightFogComponent>(this);
    Mist->SetFogDensity(.008f);
    Mist->SetStartDistance(1600.f);
    Mist->SetFogHeightFalloff(0.15f);
    Mist->SetFogInscatteringColor(FLinearColor(.54f, .72f, .82f));
    Mist->RegisterComponent();

    using ReedShapes::Part;
    // Outer valley floor beneath the clearing meadow to frame high-altitude views.
    Part(this, RootComponent, TEXT("Cylinder"), FVector(0, 0, -28), FVector(165, 165, .5), FLinearColor(.12f,.24f,.15f));
    Part(this, RootComponent, TEXT("Cylinder"), FVector(0, 0, -26), FVector(79, 79, .5), FLinearColor(.18f,.34f,.15f));
    Part(this, RootComponent, TEXT("Cylinder"), FVector(0, 0, -10), FVector(35, 35, .2), FLinearColor(.22f,.39f,.13f));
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
        Part(this, RootComponent, TEXT("Sphere"), Bank,
            FVector(3.0, bEasternArc ? 9.6 : 7.6, 3.2), FLinearColor(.2f,.37f,.18f), Turn);
        Part(this, RootComponent, TEXT("Sphere"), Out * (Seeds.FRandRange(3500, 4800) + ExtraRadius),
            FVector(30, 37, Seeds.FRandRange(5, 15)), FLinearColor(.08f,.23f,.23f), Turn);

        const FVector Trunk = Out * (Seeds.FRandRange(2050, 2670) + ExtraRadius);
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
            const FVector Stem = Out * (Seeds.FRandRange(1550, 1680) + ExtraRadius) + Across * (Reed * 30 + 70);
            const float Length = Seeds.FRandRange(65, 145);
            Part(this, RootComponent, TEXT("Cylinder"), Stem + FVector(0, 0, Length / 2),
                FVector(.061, .061, Length / 100), FLinearColor(.37f,.41f,.085f));
            Part(this, RootComponent, TEXT("Sphere"), Stem + FVector(0, 0, Length),
                FVector(.15, .15, .38), FLinearColor(.86f,.47f,.12f));
        }
    }

    // Matching visual mounds for the NE and SE radial step connectors.
    const float GapAngles[] = { 52.5f, 307.5f };
    for (float Angle : GapAngles)
    {
        const FRotator Turn(0.f, Angle, 0.f);
        Part(this, RootComponent, TEXT("Sphere"), Turn.Vector() * 2100.0,
            FVector(7.2, 3.0, 3.2), FLinearColor(.2f, .37f, .18f), Turn);
    }

    // Wet clay bank (X in [920, 1380], |Y| <= 950).
    FRandomStream RiverSeeds(881);
    Part(this, RootComponent, TEXT("Cube"), FVector(1150, 0, 0.25),
        FVector(4.60, 19.0, 0.015), FLinearColor(.33f, .21f, .11f));
    Part(this, RootComponent, TEXT("Cube"), FVector(1335, 0, 0.35),
        FVector(0.90, 18.8, 0.015), FLinearColor(.25f, .16f, .09f));
    for (int32 Patch = 0; Patch < 14; ++Patch)
    {
        const double PX = RiverSeeds.FRandRange(970, 1320);
        const double PY = RiverSeeds.FRandRange(-840, 840);
        const double SX = RiverSeeds.FRandRange(1.0, 2.1);
        const double SY = RiverSeeds.FRandRange(1.4, 3.0);
        const bool bPuddle = (Patch % 3) == 0;
        Part(this, RootComponent, TEXT("Cylinder"), FVector(PX, PY, bPuddle ? 0.90 : 0.65),
            FVector(SX, SY, 0.012),
            bPuddle ? FLinearColor(.16f, .15f, .14f) : FLinearColor(.39f, .25f, .12f),
            FRotator(0, RiverSeeds.FRandRange(-20, 20), 0));
    }

    // Shallow river (X in [1380, 1980], |Y| <= 1150) with teal-slate water sheet at Z = 3.0.
    Part(this, RootComponent, TEXT("Cube"), FVector(1680, 0, 1.5),
        FVector(6.00, 23.0, 0.03), FLinearColor(.14f, .38f, .44f), FRotator::ZeroRotator, false);

    // Lighter current streaks elongated along +Y to telegraph downstream drift.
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
            UStaticMeshComponent* Streak = Part(this, RootComponent, TEXT("Cube"), FVector(SX, SY, 3.05),
                FVector(bBright ? 0.14 : 0.09, bBright ? 1.35 : 0.95, 0.006),
                bBright ? FLinearColor(.42f, .67f, .70f) : FLinearColor(.30f, .55f, .60f),
                FRotator::ZeroRotator, false);
            RiverStreaks.Add({ Streak, SX, SY, 3.05 });
        }
    }

    // Smooth river pebbles and low stepping stones.
    for (int32 Stone = 0; Stone < 16; ++Stone)
    {
        const double SX = RiverSeeds.FRandRange(1420, 1940);
        const double SY = RiverSeeds.FRandRange(-1040, 1040);
        const float ScaleXY = RiverSeeds.FRandRange(0.28f, 0.62f);
        Part(this, RootComponent, TEXT("Sphere"), FVector(SX, SY, 1.6),
            FVector(ScaleXY * 1.15f, ScaleXY, RiverSeeds.FRandRange(0.10f, 0.18f)),
            (Stone % 2) == 0 ? FLinearColor(.31f, .32f, .30f) : FLinearColor(.39f, .36f, .30f),
            FRotator(0, RiverSeeds.FRandRange(0, 180), 0));
    }

    // Subtle pale gravel-shoal bar marking the calmer ford (X in [1380, 1980], |Y| <= 140).
    Part(this, RootComponent, TEXT("Cube"), FVector(1680.0, 0.0, 3.5),
        FVector(5.90, 2.70, 0.008), FLinearColor(.52f, .59f, .54f));
    for (int32 Shoal = 0; Shoal < 10; ++Shoal)
    {
        const double GX = RiverSeeds.FRandRange(1410, 1950);
        const double GY = RiverSeeds.FRandRange(-125, 125);
        const float GScale = RiverSeeds.FRandRange(0.24f, 0.52f);
        Part(this, RootComponent, TEXT("Cylinder"), FVector(GX, GY, 3.5),
            FVector(GScale * 1.2f, GScale, 0.01f),
            (Shoal % 2) == 0 ? FLinearColor(.62f, .64f, .56f) : FLinearColor(.55f, .60f, .52f),
            FRotator(0, RiverSeeds.FRandRange(0, 180), 0));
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
                Part(this, RootComponent, TEXT("Cylinder"), FVector(OX, OY, Height / 2.f),
                    FVector(.06f, .06f, Height / 100.f), FLinearColor(.34f, .42f, .10f));
                Part(this, RootComponent, TEXT("Sphere"), FVector(OX, OY, Height),
                    FVector(.14f, .14f, .36f), FLinearColor(.80f, .45f, .13f));
            }
        }
    }

    // Far shore (X in [1980, 2320], |Y| <= 1050): mossy green-gold strip.
    Part(this, RootComponent, TEXT("Cube"), FVector(2150, 0, 0.1),
        FVector(3.40, 21.0, 0.018), FLinearColor(.26f, .42f, .16f));
    for (int32 Moss = 0; Moss < 10; ++Moss)
    {
        const double MX = RiverSeeds.FRandRange(2030, 2260);
        const double MY = RiverSeeds.FRandRange(-920, 920);
        Part(this, RootComponent, TEXT("Cylinder"), FVector(MX, MY, 0.72),
            FVector(RiverSeeds.FRandRange(0.9, 1.8), RiverSeeds.FRandRange(1.2, 2.5), 0.012),
            FLinearColor(.38f, .49f, .17f),
            FRotator(0, RiverSeeds.FRandRange(-25, 25), 0));
    }

    // Northern Launch Ramp slab matching LaunchRamp collision box exactly.
    Part(this, RootComponent, TEXT("Cube"), FVector(0, -2450, 425),
        FVector(17.5, 5.6, 0.5), FLinearColor(.36f, .34f, .30f), FRotator(31.f, -90.f, 0.f));
    // Soft stone apron guiding the eye north from the clearing edge to the ramp foot.
    Part(this, RootComponent, TEXT("Cube"), FVector(0, -1580, 0.35),
        FVector(5.2, 3.2, 0.015), FLinearColor(.38f, .35f, .28f));

    // Launch Cliff Plateau rock block and mossy overlook cap (top at Z = 900).
    Part(this, RootComponent, TEXT("Cube"), FVector(0, -3650, 450),
        FVector(14.0, 10.0, 9.0), FLinearColor(.27f, .30f, .29f));
    Part(this, RootComponent, TEXT("Cube"), FVector(0, -3650, 899.0),
        FVector(13.8, 9.8, 0.04), FLinearColor(.24f, .40f, .17f));
    // Flank buttresses anchoring the cliff visually into the fjord basin (kept below Z = 885).
    Part(this, RootComponent, TEXT("Cube"), FVector(-760, -3620, 320),
        FVector(3.4, 7.6, 6.4), FLinearColor(.22f, .26f, .27f), FRotator(0.f, 12.f, 0.f));
    Part(this, RootComponent, TEXT("Cube"), FVector(780, -3600, 350),
        FVector(3.6, 7.2, 7.0), FLinearColor(.23f, .27f, .28f), FRotator(0.f, -10.f, 0.f));
    Part(this, RootComponent, TEXT("Cube"), FVector(40, -4220, 290),
        FVector(10.5, 3.8, 5.8), FLinearColor(.21f, .25f, .26f));

    // Two warm woven launch pennants/poles flanking the cliff overlook at (+-280, -3180, 900).
    for (int32 SideIdx = 0; SideIdx < 2; ++SideIdx)
    {
        const double PX = SideIdx == 0 ? -280.0 : 280.0;
        const FLinearColor BannerColor = SideIdx == 0
            ? FLinearColor(.86f, .47f, .12f)
            : FLinearColor(.82f, .68f, .28f);
        Part(this, RootComponent, TEXT("Cylinder"), FVector(PX, -3180.0, 1030.0),
            FVector(0.11, 0.11, 2.60), FLinearColor(.24f, .15f, .09f));
        UStaticMeshComponent* Banner = Part(this, RootComponent, TEXT("Cube"), FVector(PX, -3238.0, 1135.0),
            FVector(0.05, 1.15, 0.34), BannerColor, FRotator(-4.f, 0.f, 0.f));
        Pennants.Add({ Banner, static_cast<float>(SideIdx * 1.7f) });
        Part(this, RootComponent, TEXT("Sphere"), FVector(PX, -3180.0, 1166.0),
            FVector(0.18, 0.18, 0.18), FLinearColor(.88f, .72f, .34f));
    }

    // Extended northern fjord water sheet beyond the cliff base (X in [-7000, 7000], Y in [-8200, -2800]).
    Part(this, RootComponent, TEXT("Cube"), FVector(0, -5500, 1.5),
        FVector(140.0, 54.0, 0.03), FLinearColor(.10f, .29f, .38f), FRotator::ZeroRotator, false);

    // Three thermals: stacked open pale mist rings ascending from Z = 250 to 2400 (shadowless).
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
                Part(this, RingPivot, TEXT("Cube"), Offset,
                    FVector(0.16, ArcScaleY, 0.14), MistColor, Rot, false);
            }
        }
    }

    // Ridge-lift band: subtle pale horizontal wind-ribbon strips along Y = -2550, Z = 750..1200 (shadowless).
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
            UStaticMeshComponent* Ribbon = Part(this, RootComponent, TEXT("Cube"), BasePos,
                FVector(3.2, 0.12, 0.08),
                Row == 1 ? FLinearColor(.86f, .94f, .98f) : FLinearColor(.75f, .89f, .95f),
                FRotator(0.f, BaseYaw, 0.f), false);
            WindRibbons.Add({ Ribbon, BasePos, static_cast<float>(Row * 1.1f + Col * 0.7f), BaseYaw });
        }
    }

    // Rocky spires and sea-stacks framing the wider fjord valley flight circuit.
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
    for (const FVector& Base : Spires)
    {
        const float SpireHeight = FjordSeeds.FRandRange(950.f, 2100.f);
        const float SpireWidth = FjordSeeds.FRandRange(4.8f, 8.2f);
        Part(this, RootComponent, TEXT("Cylinder"), Base + FVector(0, 0, SpireHeight * 0.5f),
            FVector(SpireWidth, SpireWidth * 0.85f, SpireHeight / 100.f),
            FLinearColor(.20f, .25f, .28f), FRotator(0.f, FjordSeeds.FRandRange(0.f, 180.f), 0.f));
        Part(this, RootComponent, TEXT("Sphere"), Base + FVector(0, 0, SpireHeight),
            FVector(SpireWidth * 0.95f, SpireWidth * 0.82f, FjordSeeds.FRandRange(2.4f, 4.5f)),
            FLinearColor(.17f, .31f, .22f));
    }

    // High soft cloud puffs framing the valley horizon (Z = 2200..3000).
    const FVector Clouds[] = {
        FVector(-2600, -4200, 2450),
        FVector(2400, -4700, 2650),
        FVector(-4800, -1800, 2350),
        FVector(4600, -2100, 2750),
        FVector(-400, -6100, 2850),
        FVector(3400, 1200, 2550),
        FVector(-3800, 1400, 2400),
        FVector(600, 3600, 2900),
    };
    for (const FVector& CloudCenter : Clouds)
    {
        const float ScaleX = FjordSeeds.FRandRange(10.0f, 17.0f);
        const float ScaleY = FjordSeeds.FRandRange(6.5f, 11.0f);
        Part(this, RootComponent, TEXT("Sphere"), CloudCenter,
            FVector(ScaleX, ScaleY, FjordSeeds.FRandRange(2.0f, 3.4f)),
            FLinearColor(.91f, .93f, .95f), FRotator::ZeroRotator, false);
        Part(this, RootComponent, TEXT("Sphere"), CloudCenter + FVector(280.f, 140.f, 95.f),
            FVector(ScaleX * 0.62f, ScaleY * 0.68f, FjordSeeds.FRandRange(1.6f, 2.6f)),
            FLinearColor(.95f, .96f, .97f), FRotator::ZeroRotator, false);
    }
}

void AReedClearing::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (GetNetMode() == NM_DedicatedServer || !FApp::CanEverRender())
    {
        return;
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
}
