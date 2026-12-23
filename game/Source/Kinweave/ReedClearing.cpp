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
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Clearing")));
    UBoxComponent* Ground = CreateDefaultSubobject<UBoxComponent>(TEXT("Ground"));
    Ground->SetupAttachment(RootComponent);
    Ground->InitBoxExtent(FVector(2800, 2800, 25));
    Ground->SetRelativeLocation(FVector(0, 0, -25));
    Ground->SetCollisionProfileName(TEXT("BlockAll"));

    // A low bank keeps the partners in the clearing without blocking throws above it.
    // Push the eastern arc outward behind the shallow river and far shore.
    for (int32 Side = 0; Side < 24; ++Side)
    {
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
        FVector(6.00, 23.0, 0.03), FLinearColor(.14f, .38f, .44f));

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
            Part(this, RootComponent, TEXT("Cube"), FVector(SX, SY, 3.05),
                FVector(bBright ? 0.14 : 0.09, bBright ? 1.35 : 0.95, 0.006),
                bBright ? FLinearColor(.42f, .67f, .70f) : FLinearColor(.30f, .55f, .60f));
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
}
