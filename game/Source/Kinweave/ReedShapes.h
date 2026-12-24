#pragma once

#include "CoreMinimal.h"

class UMeshComponent;
class UProceduralMeshComponent;
class UStaticMeshComponent;

enum class EReedMaterialPreset : uint8
{
    Default,
    MeadowGrass,
    WetClay,
    CliffStone,
    TreeBark,
    FoliageCanopy,
    WovenRush,
    WyrmScales,
    WovenCloth,
    NorseTunic,
    PipFur,
    MossFur,
    WyrmWing,
    SmoothSkin,
    ArmorMetal,
    CarvedRune,
    RiverWater,
    FjordWater,
    WindMist
};

namespace ReedShapes
{
    UStaticMeshComponent* Part(AActor* Owner, USceneComponent* Parent, const TCHAR* Mesh,
        FVector RelativeLocation, FVector Scale, FLinearColor Color,
        FRotator Rotation = FRotator::ZeroRotator, bool bCastShadow = true);

    UStaticMeshComponent* TexturedPart(AActor* Owner, USceneComponent* Parent, const TCHAR* Mesh,
        FVector RelativeLocation, FVector Scale, FLinearColor Tint,
        EReedMaterialPreset Preset, float UVScale = 1.f,
        FRotator Rotation = FRotator::ZeroRotator, bool bCastShadow = true,
        float RoughnessOverride = -1.f, float OpacityOverride = -1.f);

    UProceduralMeshComponent* CurvedHorn(AActor* Owner, USceneComponent* Parent,
        FVector RelativeLocation, FRotator Rotation,
        float Length, float BaseRadius, float CurveUp, float CurveOut,
        FLinearColor Tint, EReedMaterialPreset Preset = EReedMaterialPreset::CliffStone);

    UProceduralMeshComponent* TaperedLoft(AActor* Owner, USceneComponent* Parent,
        FVector RelativeLocation, FRotator Rotation,
        const TArray<FVector>& Centers, const TArray<FVector2D>& RadiiYZ,
        FLinearColor Tint, EReedMaterialPreset Preset, float UVScale = 1.f,
        const TArray<FLinearColor>* PerRingColors = nullptr,
        int32 RadialSegs = 12);

    UProceduralMeshComponent* DrapedCloak(AActor* Owner, USceneComponent* Parent,
        FVector RelativeLocation, FRotator Rotation,
        float TopWidth, float BottomWidth, float Length, float FlareBack,
        FLinearColor Tint, EReedMaterialPreset Preset = EReedMaterialPreset::NorseTunic,
        FLinearColor TopVertColor = FLinearColor::White,
        FLinearColor BottomVertColor = FLinearColor(0.55f, 0.52f, 0.50f));

    UProceduralMeshComponent* WingMembrane(AActor* Owner, USceneComponent* Parent,
        const TArray<FVector>& LeadingPts, const TArray<FVector>& TrailingPts,
        float ScallopDepth, FLinearColor Tint, EReedMaterialPreset Preset = EReedMaterialPreset::WyrmWing,
        FLinearColor LeadVertColor = FLinearColor(0.75f, 0.72f, 0.70f),
        FLinearColor TrailVertColor = FLinearColor::White);

    UProceduralMeshComponent* NordicPine(AActor* Owner, USceneComponent* Parent,
        FVector RelativeLocation, FRotator Rotation,
        float Height, float CrownRadius, int32 Seed);

    UProceduralMeshComponent* SculptedRock(AActor* Owner, USceneComponent* Parent,
        FVector RelativeLocation, FRotator Rotation,
        FVector ScaleXYZ, int32 Seed, FLinearColor Tint,
        EReedMaterialPreset Preset = EReedMaterialPreset::CliffStone,
        float UVScale = 2.5f);

    void RuneStone(AActor* Owner, USceneComponent* Parent,
        FVector RelativeLocation, FRotator Rotation,
        float Height, float Width, FLinearColor RuneGlowColor);

    UProceduralMeshComponent* GrassTuft(AActor* Owner, USceneComponent* Parent,
        FVector RelativeLocation, float Yaw, float Scale, FLinearColor Tint);
}
