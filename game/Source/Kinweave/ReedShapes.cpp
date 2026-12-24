#include "ReedShapes.h"

#include "Components/MeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

namespace
{
struct FPresetSpec
{
    const TCHAR* ColorTex = nullptr;
    const TCHAR* NormalTex = nullptr;
    float Roughness = 0.78f;
    float Specular = 0.42f;
    float Metallic = 0.f;
    float NormalStrength = 0.75f;
    float Emissive = 0.f;
};

FPresetSpec GetPresetSpec(EReedMaterialPreset Preset)
{
    switch (Preset)
    {
    case EReedMaterialPreset::MeadowGrass:
        return { TEXT("/Game/Textures/T_MeadowGrass.T_MeadowGrass"), TEXT("/Game/Textures/T_MeadowGrass_N.T_MeadowGrass_N"), 0.88f, 0.28f, 0.f, 0.82f, 0.f };
    case EReedMaterialPreset::WetClay:
        return { TEXT("/Game/Textures/T_WetClay.T_WetClay"), TEXT("/Game/Textures/T_WetClay_N.T_WetClay_N"), 0.34f, 0.68f, 0.f, 0.85f, 0.f };
    case EReedMaterialPreset::CliffStone:
        return { TEXT("/Game/Textures/T_CliffStone.T_CliffStone"), TEXT("/Game/Textures/T_CliffStone_N.T_CliffStone_N"), 0.82f, 0.36f, 0.f, 0.90f, 0.f };
    case EReedMaterialPreset::TreeBark:
        return { TEXT("/Game/Textures/T_TreeBark.T_TreeBark"), TEXT("/Game/Textures/T_TreeBark_N.T_TreeBark_N"), 0.88f, 0.25f, 0.f, 0.90f, 0.f };
    case EReedMaterialPreset::FoliageCanopy:
        return { TEXT("/Game/Textures/T_FoliageCanopy.T_FoliageCanopy"), TEXT("/Game/Textures/T_FoliageCanopy_N.T_FoliageCanopy_N"), 0.82f, 0.24f, 0.f, 0.78f, 0.f };
    case EReedMaterialPreset::WovenRush:
        return { TEXT("/Game/Textures/T_WovenRush.T_WovenRush"), TEXT("/Game/Textures/T_WovenRush_N.T_WovenRush_N"), 0.82f, 0.32f, 0.f, 0.88f, 0.f };
    case EReedMaterialPreset::WyrmScales:
        return { TEXT("/Game/Textures/T_WyrmScales.T_WyrmScales"), TEXT("/Game/Textures/T_WyrmScales_N.T_WyrmScales_N"), 0.38f, 0.70f, 0.14f, 0.92f, 0.f };
    case EReedMaterialPreset::WovenCloth:
        return { TEXT("/Game/Textures/T_WovenCloth.T_WovenCloth"), TEXT("/Game/Textures/T_WovenCloth_N.T_WovenCloth_N"), 0.86f, 0.22f, 0.f, 0.65f, 0.f };
    case EReedMaterialPreset::NorseTunic:
        return { TEXT("/Game/Textures/T_NorseTunic.T_NorseTunic"), TEXT("/Game/Textures/T_NorseTunic_N.T_NorseTunic_N"), 0.80f, 0.28f, 0.f, 0.80f, 0.f };
    case EReedMaterialPreset::PipFur:
        return { TEXT("/Game/Textures/T_PipFoxFur.T_PipFoxFur"), TEXT("/Game/Textures/T_PipFoxFur_N.T_PipFoxFur_N"), 0.86f, 0.22f, 0.f, 0.42f, 0.f };
    case EReedMaterialPreset::MossFur:
        return { TEXT("/Game/Textures/T_MossOtterFur.T_MossOtterFur"), TEXT("/Game/Textures/T_MossOtterFur_N.T_MossOtterFur_N"), 0.54f, 0.50f, 0.f, 0.42f, 0.f };
    case EReedMaterialPreset::WyrmWing:
        return { TEXT("/Game/Textures/T_WyrmWing.T_WyrmWing"), TEXT("/Game/Textures/T_WyrmWing_N.T_WyrmWing_N"), 0.50f, 0.56f, 0.04f, 0.82f, 0.f };
    case EReedMaterialPreset::SmoothSkin:
        return { TEXT("/Game/Textures/T_SmoothSkin.T_SmoothSkin"), TEXT("/Game/Textures/T_SmoothSkin_N.T_SmoothSkin_N"), 0.62f, 0.36f, 0.f, 0.14f, 0.f };
    case EReedMaterialPreset::ArmorMetal:
        return { TEXT("/Game/Textures/T_CliffStone.T_CliffStone"), TEXT("/Game/Textures/T_CliffStone_N.T_CliffStone_N"), 0.32f, 0.65f, 0.68f, 0.35f, 0.f };
    case EReedMaterialPreset::CarvedRune:
        return { TEXT("/Game/Textures/T_SmoothSkin.T_SmoothSkin"), TEXT("/Game/Textures/T_SmoothSkin_N.T_SmoothSkin_N"), 0.38f, 0.50f, 0.f, 0.10f, 1.6f };
    default:
        return {};
    }
}

void ApplyPresetMaterial(UMeshComponent* Comp, FLinearColor Tint, EReedMaterialPreset Preset,
    float UVScale, float RoughnessOverride = -1.f, float OpacityOverride = -1.f,
    float MetallicOverride = -1.f)
{
    if (!Comp) return;
    if (Preset == EReedMaterialPreset::RiverWater || Preset == EReedMaterialPreset::FjordWater)
    {
        if (UMaterialInterface* WaterMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_ReedWater.M_ReedWater")))
        {
            if (UMaterialInstanceDynamic* MID = Comp->CreateDynamicMaterialInstance(0, WaterMat))
            {
                const bool bRiver = (Preset == EReedMaterialPreset::RiverWater);
                MID->SetScalarParameterValue(TEXT("UVScale"), UVScale);
                MID->SetScalarParameterValue(TEXT("FlowSpeed"), bRiver ? 0.16f : 0.06f);
                MID->SetScalarParameterValue(TEXT("NormalStrength"), bRiver ? 0.85f : 0.72f);
                MID->SetScalarParameterValue(TEXT("Roughness"), RoughnessOverride >= 0.f ? RoughnessOverride : (bRiver ? 0.06f : 0.08f));
                MID->SetScalarParameterValue(TEXT("Specular"), 0.92f);
                MID->SetScalarParameterValue(TEXT("Metallic"), bRiver ? 0.06f : 0.10f);
                MID->SetScalarParameterValue(TEXT("EmissiveStrength"), bRiver ? 0.18f : 0.10f);
                MID->SetVectorParameterValue(TEXT("DeepColor"), bRiver ? FLinearColor(0.05f, 0.25f, 0.30f) : FLinearColor(0.03f, 0.14f, 0.24f));
                MID->SetVectorParameterValue(TEXT("ShallowColor"), bRiver ? FLinearColor(0.24f, 0.62f, 0.70f) : FLinearColor(0.14f, 0.42f, 0.56f));
                if (UTexture2D* WaterTex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Textures/T_WaterRipples.T_WaterRipples")))
                {
                    MID->SetTextureParameterValue(TEXT("WaterTex"), WaterTex);
                }
                if (UTexture2D* WaterNorm = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Textures/T_WaterRipples_N.T_WaterRipples_N")))
                {
                    MID->SetTextureParameterValue(TEXT("WaterNormal"), WaterNorm);
                }
                return;
            }
        }
    }
    else if (Preset == EReedMaterialPreset::WindMist)
    {
        if (UMaterialInterface* MistMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_ReedMist.M_ReedMist")))
        {
            if (UMaterialInstanceDynamic* MID = Comp->CreateDynamicMaterialInstance(0, MistMat))
            {
                MID->SetScalarParameterValue(TEXT("UVScale"), UVScale);
                MID->SetVectorParameterValue(TEXT("Color"), Tint);
                MID->SetScalarParameterValue(TEXT("EmissiveStrength"), 0.85f);
                MID->SetScalarParameterValue(TEXT("Opacity"), OpacityOverride >= 0.f ? OpacityOverride : 0.28f);
                if (UTexture2D* MistTex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Textures/T_WaterRipples.T_WaterRipples")))
                {
                    MID->SetTextureParameterValue(TEXT("MistTex"), MistTex);
                }
                return;
            }
        }
    }
    else if (Preset != EReedMaterialPreset::Default)
    {
        const FPresetSpec Spec = GetPresetSpec(Preset);
        if (UMaterialInterface* SurfMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_ReedSurface.M_ReedSurface")))
        {
            UTexture2D* ColorTex = Spec.ColorTex ? LoadObject<UTexture2D>(nullptr, Spec.ColorTex) : nullptr;
            UTexture2D* NormalTex = Spec.NormalTex ? LoadObject<UTexture2D>(nullptr, Spec.NormalTex) : nullptr;
            if (ColorTex && NormalTex)
            {
                if (UMaterialInstanceDynamic* MID = Comp->CreateDynamicMaterialInstance(0, SurfMat))
                {
                    MID->SetTextureParameterValue(TEXT("BaseColorTex"), ColorTex);
                    MID->SetTextureParameterValue(TEXT("NormalTex"), NormalTex);
                    MID->SetVectorParameterValue(TEXT("Color"), Tint);
                    MID->SetScalarParameterValue(TEXT("UVScale"), UVScale);
                    MID->SetScalarParameterValue(TEXT("NormalStrength"), Spec.NormalStrength);
                    MID->SetScalarParameterValue(TEXT("Roughness"), RoughnessOverride >= 0.f ? RoughnessOverride : Spec.Roughness);
                    MID->SetScalarParameterValue(TEXT("Specular"), Spec.Specular);
                    MID->SetScalarParameterValue(TEXT("Metallic"), MetallicOverride >= 0.f ? MetallicOverride : Spec.Metallic);
                    MID->SetScalarParameterValue(TEXT("Emissive"), Spec.Emissive);
                    return;
                }
            }
        }
    }

    if (UMaterialInstanceDynamic* Material = Comp->CreateDynamicMaterialInstance(0,
        LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"))))
    {
        Material->SetVectorParameterValue(TEXT("Color"), Tint);
    }
}

UProceduralMeshComponent* NewProcComp(AActor* Owner, USceneComponent* Parent,
    FVector RelativeLocation, FRotator Rotation, bool bCastShadow = true)
{
    UProceduralMeshComponent* Proc = NewObject<UProceduralMeshComponent>(Owner);
    Proc->SetupAttachment(Parent);
    Proc->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Proc->SetCanEverAffectNavigation(false);
    Proc->SetCastShadow(bCastShadow);
    Proc->SetRelativeLocation(RelativeLocation);
    Proc->SetRelativeRotation(Rotation);
    Proc->RegisterComponent();
    return Proc;
}

void BuildLoftMesh(UProceduralMeshComponent* Proc,
    const TArray<FVector>& Centers, const TArray<FVector2D>& RadiiYZ,
    int32 RadialSegs, float UVScale, const TArray<FLinearColor>* PerRingColors = nullptr)
{
    const int32 Rings = Centers.Num();
    if (Rings < 2 || RadiiYZ.Num() != Rings || RadialSegs < 3) return;

    TArray<FVector> Verts;
    TArray<FVector> Normals;
    TArray<FVector2D> UVs;
    TArray<FLinearColor> Colors;
    TArray<FProcMeshTangent> Tangents;
    TArray<int32> Tris;

    const int32 Stride = RadialSegs + 1;
    Verts.Reserve(Rings * Stride + 2);
    Normals.Reserve(Rings * Stride + 2);
    UVs.Reserve(Rings * Stride + 2);
    Colors.Reserve(Rings * Stride + 2);
    Tangents.Reserve(Rings * Stride + 2);

    for (int32 r = 0; r < Rings; ++r)
    {
        const FVector Prev = Centers[FMath::Max(0, r - 1)];
        const FVector Next = Centers[FMath::Min(Rings - 1, r + 1)];
        FVector Dir = (Next - Prev).GetSafeNormal();
        if (Dir.IsNearlyZero()) Dir = FVector::ForwardVector;
        const FVector RefUp = FMath::Abs(Dir.Z) > 0.92f ? FVector::ForwardVector : FVector::UpVector;
        const FVector Right = FVector::CrossProduct(RefUp, Dir).GetSafeNormal();
        const FVector Up = FVector::CrossProduct(Dir, Right).GetSafeNormal();
        const float VCoord = (static_cast<float>(r) / static_cast<float>(Rings - 1)) * UVScale;
        const float RY = static_cast<float>(RadiiYZ[r].X);
        const float RZ = static_cast<float>(RadiiYZ[r].Y);
        const FLinearColor RingCol = (PerRingColors && PerRingColors->Num() == Rings)
            ? (*PerRingColors)[r]
            : FLinearColor::White;

        for (int32 s = 0; s <= RadialSegs; ++s)
        {
            const float UFrac = static_cast<float>(s) / static_cast<float>(RadialSegs);
            const float Angle = UFrac * 2.f * PI;
            const float CA = FMath::Cos(Angle);
            const float SA = FMath::Sin(Angle);
            const FVector Offset = Right * (CA * RY) + Up * (SA * RZ);
            Verts.Add(Centers[r] + Offset);
            const FVector N = (Right * (CA / FMath::Max(RY, 0.5f)) + Up * (SA / FMath::Max(RZ, 0.5f))).GetSafeNormal();
            Normals.Add(N);
            UVs.Add(FVector2D(UFrac * UVScale, VCoord));
            Colors.Add(RingCol);
            Tangents.Add(FProcMeshTangent(Dir, false));
        }
    }

    // UE5 ProceduralMeshComponent front-face invariant (matches KismetProceduralMeshLibrary::GenerateBoxMesh):
    // For triangle (P0, P1, P2), Cross(P2 - P0, P1 - P0) points outward.
    // Side quad: B-A = +Up, C-A = +Dir -> Cross(B-A, C-A) = +Right (outward), so emit (A, C, B) and (B, C, D).
    for (int32 r = 0; r < Rings - 1; ++r)
    {
        for (int32 s = 0; s < RadialSegs; ++s)
        {
            const int32 A = r * Stride + s;
            const int32 B = A + 1;
            const int32 C = (r + 1) * Stride + s;
            const int32 D = C + 1;
            Tris.Add(A); Tris.Add(C); Tris.Add(B);
            Tris.Add(B); Tris.Add(C); Tris.Add(D);
        }
    }

    // End caps with matching outward winding.
    const int32 StartCap = Verts.Num();
    const FVector StartDir = (Centers[0] - Centers[1]).GetSafeNormal();
    const FLinearColor StartCol = (PerRingColors && PerRingColors->Num() == Rings) ? (*PerRingColors)[0] : FLinearColor::White;
    Verts.Add(Centers[0]);
    Normals.Add(StartDir);
    UVs.Add(FVector2D(0.5f, 0.5f));
    Colors.Add(StartCol);
    Tangents.Add(FProcMeshTangent(FVector::RightVector, false));
    for (int32 s = 0; s < RadialSegs; ++s)
    {
        Tris.Add(StartCap); Tris.Add(s); Tris.Add(s + 1);
    }

    const int32 EndCap = Verts.Num();
    const FVector EndDir = (Centers[Rings - 1] - Centers[Rings - 2]).GetSafeNormal();
    const FLinearColor EndCol = (PerRingColors && PerRingColors->Num() == Rings) ? (*PerRingColors)[Rings - 1] : FLinearColor::White;
    Verts.Add(Centers[Rings - 1]);
    Normals.Add(EndDir);
    UVs.Add(FVector2D(0.5f, 0.5f));
    Colors.Add(EndCol);
    Tangents.Add(FProcMeshTangent(FVector::RightVector, false));
    const int32 LastRing = (Rings - 1) * Stride;
    for (int32 s = 0; s < RadialSegs; ++s)
    {
        Tris.Add(EndCap); Tris.Add(LastRing + s + 1); Tris.Add(LastRing + s);
    }

    Proc->CreateMeshSection_LinearColor(0, Verts, Tris, Normals, UVs, Colors, Tangents, false);
}

// Builds a physically thin (0.8 cm) two-sided surface so VSM/Lumen never self-shadow black!
void AddDoubleSidedQuadGrid(TArray<FVector>& Verts, TArray<FVector>& Normals,
    TArray<FVector2D>& UVs, TArray<FLinearColor>& Colors,
    TArray<FProcMeshTangent>& Tangents, TArray<int32>& Tris,
    const TArray<FVector>& GridPts, const TArray<FLinearColor>& GridColors,
    int32 Rows, int32 Cols, float HalfThickness = 0.45f)
{
    auto SamplePt = [&](int32 R, int32 C) -> const FVector&
    {
        return GridPts[FMath::Clamp(R, 0, Rows - 1) * Cols + FMath::Clamp(C, 0, Cols - 1)];
    };

    const int32 FrontBase = Verts.Num();
    const int32 Count = Rows * Cols;
    Verts.Reserve(FrontBase + Count * 2);
    Normals.Reserve(FrontBase + Count * 2);
    UVs.Reserve(FrontBase + Count * 2);
    Colors.Reserve(FrontBase + Count * 2);
    Tangents.Reserve(FrontBase + Count * 2);

    TArray<FVector> SmoothNormals;
    SmoothNormals.Reserve(Count);
    for (int32 r = 0; r < Rows; ++r)
    {
        const float V = static_cast<float>(r) / static_cast<float>(Rows - 1);
        for (int32 c = 0; c < Cols; ++c)
        {
            const float U = static_cast<float>(c) / static_cast<float>(Cols - 1);
            const FVector dU = SamplePt(r, c + 1) - SamplePt(r, c - 1);
            const FVector dV = SamplePt(r + 1, c) - SamplePt(r - 1, c);
            // Match UE5 ProceduralMeshComponent front-face rule (A, B=+U, C=+V): Cross(dV, dU) is outward front normal.
            FVector N = FVector::CrossProduct(dV, dU).GetSafeNormal();
            if (N.IsNearlyZero()) N = FVector::UpVector;
            SmoothNormals.Add(N);
            const FLinearColor Col = (GridColors.Num() == Count) ? GridColors[r * Cols + c] : FLinearColor::White;
            Verts.Add(SamplePt(r, c) + N * HalfThickness);
            Normals.Add(N);
            UVs.Add(FVector2D(U, V));
            Colors.Add(Col);
            Tangents.Add(FProcMeshTangent(dU.GetSafeNormal(), false));
        }
    }

    const int32 BackBase = Verts.Num();
    for (int32 i = 0; i < Count; ++i)
    {
        const FVector VCopy = GridPts[i] - SmoothNormals[i] * HalfThickness;
        const FVector NCopy = -SmoothNormals[i];
        const FVector2D UVCopy = UVs[FrontBase + i];
        const FLinearColor ColCopy = Colors[FrontBase + i];
        const FProcMeshTangent TanCopy = Tangents[FrontBase + i];
        Verts.Add(VCopy);
        Normals.Add(NCopy);
        UVs.Add(UVCopy);
        Colors.Add(ColCopy);
        Tangents.Add(TanCopy);
    }

    for (int32 r = 0; r < Rows - 1; ++r)
    {
        for (int32 c = 0; c < Cols - 1; ++c)
        {
            const int32 A = r * Cols + c;
            const int32 B = A + 1;
            const int32 C = (r + 1) * Cols + c;
            const int32 D = C + 1;
            Tris.Add(FrontBase + A); Tris.Add(FrontBase + B); Tris.Add(FrontBase + C);
            Tris.Add(FrontBase + B); Tris.Add(FrontBase + D); Tris.Add(FrontBase + C);
            Tris.Add(BackBase + A);  Tris.Add(BackBase + C);  Tris.Add(BackBase + B);
            Tris.Add(BackBase + B);  Tris.Add(BackBase + C);  Tris.Add(BackBase + D);
        }
    }
}

void AppendTri(TArray<FVector>& Verts, TArray<FVector>& Normals, TArray<FVector2D>& UVs,
    TArray<FLinearColor>& Colors, TArray<FProcMeshTangent>& Tangents, TArray<int32>& Tris,
    const FVector& A, const FVector& B, const FVector& C,
    const FVector2D& UVA, const FVector2D& UVB, const FVector2D& UVC,
    const FLinearColor& ColA, const FLinearColor& ColB, const FLinearColor& ColC)
{
    const FVector N = FVector::CrossProduct(C - A, B - A).GetSafeNormal();
    const FVector T = (B - A).GetSafeNormal();
    const int32 Base = Verts.Num();
    Verts.Add(A); Verts.Add(B); Verts.Add(C);
    Normals.Add(N); Normals.Add(N); Normals.Add(N);
    UVs.Add(UVA); UVs.Add(UVB); UVs.Add(UVC);
    Colors.Add(ColA); Colors.Add(ColB); Colors.Add(ColC);
    Tangents.Add(FProcMeshTangent(T, false));
    Tangents.Add(FProcMeshTangent(T, false));
    Tangents.Add(FProcMeshTangent(T, false));
    Tris.Add(Base); Tris.Add(Base + 1); Tris.Add(Base + 2);
}
}

UStaticMeshComponent* ReedShapes::Part(AActor* Owner, USceneComponent* Parent, const TCHAR* Mesh,
    FVector RelativeLocation, FVector Scale, FLinearColor Color, FRotator Rotation, bool bCastShadow)
{
    UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(Owner);
    Comp->SetupAttachment(Parent);
    Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Comp->SetCanEverAffectNavigation(false);
    Comp->SetCastShadow(bCastShadow);
    Comp->SetRelativeTransform(FTransform(Rotation, RelativeLocation, Scale));
    const FString Path = FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Mesh, Mesh);
    Comp->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *Path));
    Comp->RegisterComponent();
    ApplyPresetMaterial(Comp, Color, EReedMaterialPreset::Default, 1.f);
    return Comp;
}

UStaticMeshComponent* ReedShapes::TexturedPart(AActor* Owner, USceneComponent* Parent, const TCHAR* Mesh,
    FVector RelativeLocation, FVector Scale, FLinearColor Tint,
    EReedMaterialPreset Preset, float UVScale, FRotator Rotation, bool bCastShadow,
    float RoughnessOverride, float OpacityOverride)
{
    UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(Owner);
    Comp->SetupAttachment(Parent);
    Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Comp->SetCanEverAffectNavigation(false);
    Comp->SetCastShadow(bCastShadow);
    Comp->SetRelativeTransform(FTransform(Rotation, RelativeLocation, Scale));
    const FString Path = FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Mesh, Mesh);
    Comp->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *Path));
    Comp->RegisterComponent();
    ApplyPresetMaterial(Comp, Tint, Preset, UVScale, RoughnessOverride, OpacityOverride);
    return Comp;
}

UProceduralMeshComponent* ReedShapes::CurvedHorn(AActor* Owner, USceneComponent* Parent,
    FVector RelativeLocation, FRotator Rotation,
    float Length, float BaseRadius, float CurveUp, float CurveOut,
    FLinearColor Tint, EReedMaterialPreset Preset)
{
    constexpr int32 Rings = 8;
    TArray<FVector> Centers;
    TArray<FVector2D> Radii;
    TArray<FLinearColor> RingColors;
    for (int32 i = 0; i < Rings; ++i)
    {
        const float T = static_cast<float>(i) / static_cast<float>(Rings - 1);
        const float X = -Length * T;
        const float Y = CurveOut * FMath::Pow(T, 1.45f);
        const float Z = CurveUp * (T * 0.45f + 0.55f * T * T);
        const float R = FMath::Max(0.45f, BaseRadius * FMath::Pow(1.f - T * 0.88f, 1.15f));
        Centers.Add(FVector(X, Y, Z));
        Radii.Add(FVector2D(R, R * 0.92f));
        const float Shade = FMath::Lerp(0.55f, 1.0f, T);
        RingColors.Add(FLinearColor(Shade, Shade * 0.98f, Shade * 0.94f));
    }
    UProceduralMeshComponent* Proc = NewProcComp(Owner, Parent, RelativeLocation, Rotation, true);
    BuildLoftMesh(Proc, Centers, Radii, 10, 1.f, &RingColors);
    ApplyPresetMaterial(Proc, Tint, Preset, 1.f);
    return Proc;
}

UProceduralMeshComponent* ReedShapes::TaperedLoft(AActor* Owner, USceneComponent* Parent,
    FVector RelativeLocation, FRotator Rotation,
    const TArray<FVector>& Centers, const TArray<FVector2D>& RadiiYZ,
    FLinearColor Tint, EReedMaterialPreset Preset, float UVScale,
    const TArray<FLinearColor>* PerRingColors, int32 RadialSegs)
{
    UProceduralMeshComponent* Proc = NewProcComp(Owner, Parent, RelativeLocation, Rotation, true);
    BuildLoftMesh(Proc, Centers, RadiiYZ, RadialSegs, UVScale, PerRingColors);
    ApplyPresetMaterial(Proc, Tint, Preset, UVScale);
    return Proc;
}

UProceduralMeshComponent* ReedShapes::DrapedCloak(AActor* Owner, USceneComponent* Parent,
    FVector RelativeLocation, FRotator Rotation,
    float TopWidth, float BottomWidth, float Length, float FlareBack,
    FLinearColor Tint, EReedMaterialPreset Preset,
    FLinearColor TopVertColor, FLinearColor BottomVertColor)
{
    constexpr int32 Rows = 6;
    constexpr int32 Cols = 5;
    TArray<FVector> Grid;
    TArray<FLinearColor> GridColors;
    Grid.Reserve(Rows * Cols);
    GridColors.Reserve(Rows * Cols);
    for (int32 r = 0; r < Rows; ++r)
    {
        const float V = static_cast<float>(r) / static_cast<float>(Rows - 1);
        const float W = FMath::Lerp(TopWidth, BottomWidth, FMath::Pow(V, 0.85f));
        const float X = -FlareBack * FMath::Pow(V, 1.25f);
        const float Z = -Length * V;
        const FLinearColor RowCol = FMath::Lerp(TopVertColor, BottomVertColor, V);
        for (int32 c = 0; c < Cols; ++c)
        {
            const float U = static_cast<float>(c) / static_cast<float>(Cols - 1);
            const float Y = (U - 0.5f) * W;
            const float Arch = -FMath::Abs(U - 0.5f) * 8.f * (0.4f + 0.6f * V);
            const float Pleat = FMath::Sin(U * PI * 4.f) * 1.8f * V;
            Grid.Add(FVector(X + Arch + Pleat, Y, Z));
            GridColors.Add(RowCol);
        }
    }
    TArray<FVector> Verts, Normals;
    TArray<FVector2D> UVs;
    TArray<FLinearColor> Colors;
    TArray<FProcMeshTangent> Tangents;
    TArray<int32> Tris;
    AddDoubleSidedQuadGrid(Verts, Normals, UVs, Colors, Tangents, Tris, Grid, GridColors, Rows, Cols, 0.55f);
    UProceduralMeshComponent* Proc = NewProcComp(Owner, Parent, RelativeLocation, Rotation, true);
    Proc->CreateMeshSection_LinearColor(0, Verts, Tris, Normals, UVs, Colors, Tangents, false);
    ApplyPresetMaterial(Proc, Tint, Preset, 1.f);
    return Proc;
}

UProceduralMeshComponent* ReedShapes::WingMembrane(AActor* Owner, USceneComponent* Parent,
    const TArray<FVector>& LeadingPts, const TArray<FVector>& TrailingPts,
    float ScallopDepth, FLinearColor Tint, EReedMaterialPreset Preset,
    FLinearColor LeadVertColor, FLinearColor TrailVertColor)
{
    const int32 Cols = LeadingPts.Num();
    if (Cols < 2 || TrailingPts.Num() != Cols) return nullptr;

    constexpr int32 Rows = 5;
    TArray<FVector> Grid;
    TArray<FLinearColor> GridColors;
    Grid.Reserve(Rows * Cols);
    GridColors.Reserve(Rows * Cols);
    for (int32 r = 0; r < Rows; ++r)
    {
        const float V = static_cast<float>(r) / static_cast<float>(Rows - 1);
        const FLinearColor RowCol = FMath::Lerp(LeadVertColor, TrailVertColor, V);
        for (int32 c = 0; c < Cols; ++c)
        {
            const FVector Lead = LeadingPts[c];
            const FVector Trail = TrailingPts[c];
            const float Scallop = (c > 0 && c < Cols - 1)
                ? FMath::Sin(static_cast<float>(c) / static_cast<float>(Cols - 1) * PI * 2.f)
                : 0.f;
            const float Arc = FMath::Abs(Scallop) * ScallopDepth * V * V;
            FVector Pt = FMath::Lerp(Lead, Trail, V);
            Pt.X += Arc;
            Pt.Z += FMath::Sin(V * PI) * 3.5f;
            Grid.Add(Pt);
            GridColors.Add(RowCol);
        }
    }
    TArray<FVector> Verts, Normals;
    TArray<FVector2D> UVs;
    TArray<FLinearColor> Colors;
    TArray<FProcMeshTangent> Tangents;
    TArray<int32> Tris;
    AddDoubleSidedQuadGrid(Verts, Normals, UVs, Colors, Tangents, Tris, Grid, GridColors, Rows, Cols, 0.45f);
    UProceduralMeshComponent* Proc = NewProcComp(Owner, Parent, FVector::ZeroVector, FRotator::ZeroRotator, true);
    Proc->CreateMeshSection_LinearColor(0, Verts, Tris, Normals, UVs, Colors, Tangents, false);
    ApplyPresetMaterial(Proc, Tint, Preset, 1.f);
    return Proc;
}

UProceduralMeshComponent* ReedShapes::NordicPine(AActor* Owner, USceneComponent* Parent,
    FVector RelativeLocation, FRotator Rotation, float Height, float CrownRadius, int32 Seed)
{
    FRandomStream Rand(Seed);
    // 1. Flared tapering bark trunk with grounded AO gradient.
    const float TrunkR = FMath::Clamp(Height * 0.052f, 22.f, 44.f);
    TArray<FVector> TrunkC = {
        FVector(0, 0, -25),
        FVector(0, 0, Height * 0.08f),
        FVector(Rand.FRandRange(-8.f, 8.f), Rand.FRandRange(-8.f, 8.f), Height * 0.35f),
        FVector(Rand.FRandRange(-12.f, 12.f), Rand.FRandRange(-12.f, 12.f), Height * 0.72f),
        FVector(0, 0, Height * 0.96f)
    };
    TArray<FVector2D> TrunkRList = {
        FVector2D(TrunkR * 1.65f, TrunkR * 1.65f),
        FVector2D(TrunkR * 1.05f, TrunkR * 1.05f),
        FVector2D(TrunkR * 0.78f, TrunkR * 0.78f),
        FVector2D(TrunkR * 0.45f, TrunkR * 0.45f),
        FVector2D(TrunkR * 0.14f, TrunkR * 0.14f)
    };
    TArray<FLinearColor> TrunkCols = {
        FLinearColor(0.38f, 0.32f, 0.28f),
        FLinearColor(0.62f, 0.56f, 0.50f),
        FLinearColor(0.86f, 0.80f, 0.74f),
        FLinearColor(0.95f, 0.90f, 0.84f),
        FLinearColor(1.0f, 0.96f, 0.90f)
    };
    TaperedLoft(Owner, Parent, RelativeLocation, Rotation, TrunkC, TrunkRList,
        FLinearColor(0.90f, 0.82f, 0.74f), EReedMaterialPreset::TreeBark, 2.2f, &TrunkCols, 9);

    // 2. 6-tier drooping serrated Nordic spruce bough skirts in one batched procedural mesh!
    constexpr int32 Tiers = 6;
    constexpr int32 Points = 20; // alternating outer tips & inner notches (10 branches per tier)
    TArray<FVector> Verts, Normals;
    TArray<FVector2D> UVs;
    TArray<FLinearColor> Colors;
    TArray<FProcMeshTangent> Tangents;
    TArray<int32> Tris;

    for (int32 t = 0; t < Tiers; ++t)
    {
        const float TF = static_cast<float>(t) / static_cast<float>(Tiers - 1);
        const float ApexZ = Height * FMath::Lerp(0.46f, 1.08f, TF);
        const float TierR = CrownRadius * FMath::Lerp(1.08f, 0.24f, FMath::Pow(TF, 0.92f));
        const float TierDrop = FMath::Lerp(Height * 0.20f, Height * 0.12f, TF);
        const float PhaseOff = Rand.FRandRange(0.f, 2.f * PI);
        const FVector Apex(Rand.FRandRange(-8.f, 8.f), Rand.FRandRange(-8.f, 8.f), ApexZ);
        const FLinearColor InnerCol(0.30f, 0.42f, 0.34f);
        const FLinearColor MidCol = FMath::Lerp(FLinearColor(0.56f, 0.72f, 0.56f), FLinearColor(0.84f, 0.96f, 0.76f), TF);
        const FLinearColor TipCol = FMath::Lerp(FLinearColor(0.72f, 0.86f, 0.66f), FLinearColor(0.98f, 1.0f, 0.86f), TF);

        TArray<FVector> RingPts;
        RingPts.Reserve(Points);
        for (int32 p = 0; p < Points; ++p)
        {
            const bool bTip = (p % 2 == 0);
            const float Angle = (static_cast<float>(p) / static_cast<float>(Points)) * 2.f * PI + PhaseOff;
            const float Jitter = Rand.FRandRange(0.86f, 1.14f);
            const float R = TierR * (bTip ? 1.0f : 0.54f) * Jitter;
            const float Drop = TierDrop * (bTip ? Rand.FRandRange(0.92f, 1.18f) : 0.62f);
            RingPts.Add(FVector(FMath::Cos(Angle) * R, FMath::Sin(Angle) * R, ApexZ - Drop));
        }

        const FVector UnderCenter(Apex.X, Apex.Y, ApexZ - TierDrop * 0.55f);
        for (int32 p = 0; p < Points; ++p)
        {
            const int32 Next = (p + 1) % Points;
            const FLinearColor C1 = (p % 2 == 0) ? TipCol : MidCol;
            const FLinearColor C2 = (Next % 2 == 0) ? TipCol : MidCol;
            const float U1 = static_cast<float>(p) / static_cast<float>(Points) * 2.f;
            const float U2 = static_cast<float>(p + 1) / static_cast<float>(Points) * 2.f;
            // Top sunlit needle skirt face (CW outward looking from above)
            AppendTri(Verts, Normals, UVs, Colors, Tangents, Tris,
                Apex, RingPts[Next], RingPts[p],
                FVector2D(0.5f, 0.f), FVector2D(U2, 1.f), FVector2D(U1, 1.f),
                MidCol, C2, C1);
            // Underside shaded bough closure so looking up feels dense and dark-spruce
            AppendTri(Verts, Normals, UVs, Colors, Tangents, Tris,
                UnderCenter, RingPts[p], RingPts[Next],
                FVector2D(0.5f, 0.f), FVector2D(U1, 1.f), FVector2D(U2, 1.f),
                InnerCol, InnerCol, InnerCol);
        }
    }

    UProceduralMeshComponent* Foliage = NewProcComp(Owner, Parent, RelativeLocation, Rotation, true);
    Foliage->CreateMeshSection_LinearColor(0, Verts, Tris, Normals, UVs, Colors, Tangents, false);
    ApplyPresetMaterial(Foliage, FLinearColor(0.84f, 0.96f, 0.80f), EReedMaterialPreset::FoliageCanopy, 1.f);
    return Foliage;
}

UProceduralMeshComponent* ReedShapes::SculptedRock(AActor* Owner, USceneComponent* Parent,
    FVector RelativeLocation, FRotator Rotation, FVector ScaleXYZ, int32 Seed,
    FLinearColor Tint, EReedMaterialPreset Preset, float UVScale)
{
    FRandomStream Rand(Seed);
    constexpr int32 LatSteps = 6;
    constexpr int32 LonSteps = 10;
    TArray<FVector> RingDirs;
    RingDirs.Reserve((LatSteps + 1) * (LonSteps + 1));

    // Precompute low-freq displacement directions for sharp angular granite strata.
    float LonJit[LonSteps];
    for (int32 l = 0; l < LonSteps; ++l) LonJit[l] = Rand.FRandRange(0.76f, 1.24f);

    for (int32 lat = 0; lat <= LatSteps; ++lat)
    {
        const float V = static_cast<float>(lat) / static_cast<float>(LatSteps);
        const float Phi = V * PI; // 0 = top pole, PI = bottom pole
        const float Strata = 1.0f + 0.14f * FMath::Sin(V * PI * 3.5f + Seed * 0.7f);
        for (int32 lon = 0; lon <= LonSteps; ++lon)
        {
            const int32 LW = lon % LonSteps;
            const float Theta = (static_cast<float>(LW) / static_cast<float>(LonSteps)) * 2.f * PI;
            float R = 1.0f;
            if (lat > 0 && lat < LatSteps)
            {
                const float J = (LW == lon ? LonJit[LW] : LonJit[0]) * Strata;
                R = FMath::Lerp(0.84f, 1.18f, FMath::Frac(J * 0.73f + lat * 0.29f));
                // Flatten slightly on the underside for solid ground seating.
                if (V > 0.78f) R *= 0.85f;
            }
            const FVector Dir(
                FMath::Sin(Phi) * FMath::Cos(Theta),
                FMath::Sin(Phi) * FMath::Sin(Theta),
                FMath::Cos(Phi));
            RingDirs.Add(FVector(Dir.X * R * ScaleXYZ.X, Dir.Y * R * ScaleXYZ.Y, Dir.Z * R * ScaleXYZ.Z));
        }
    }

    TArray<FVector> Verts, Normals;
    TArray<FVector2D> UVs;
    TArray<FLinearColor> Colors;
    TArray<FProcMeshTangent> Tangents;
    TArray<int32> Tris;
    const int32 Stride = LonSteps + 1;
    auto ColorForZ = [&](const FVector& P) -> FLinearColor
    {
        const float T = FMath::Clamp((P.Z / FMath::Max(1.0, ScaleXYZ.Z) + 1.f) * 0.5f, 0.f, 1.f);
        return FMath::Lerp(FLinearColor(0.42f, 0.48f, 0.42f), FLinearColor(1.0f, 0.98f, 0.94f), T);
    };

    // Flat-faceted angular triangles give crisp chiseled Nordic cliff shading!
    for (int32 lat = 0; lat < LatSteps; ++lat)
    {
        for (int32 lon = 0; lon < LonSteps; ++lon)
        {
            const FVector& A = RingDirs[lat * Stride + lon];
            const FVector& B = RingDirs[lat * Stride + lon + 1];
            const FVector& C = RingDirs[(lat + 1) * Stride + lon];
            const FVector& D = RingDirs[(lat + 1) * Stride + lon + 1];
            const FVector2D UVA(lon * UVScale / LonSteps, lat * UVScale / LatSteps);
            const FVector2D UVB((lon + 1) * UVScale / LonSteps, lat * UVScale / LatSteps);
            const FVector2D UVC(lon * UVScale / LonSteps, (lat + 1) * UVScale / LatSteps);
            const FVector2D UVD((lon + 1) * UVScale / LonSteps, (lat + 1) * UVScale / LatSteps);
            if (lat > 0)
            {
                AppendTri(Verts, Normals, UVs, Colors, Tangents, Tris, A, B, C, UVA, UVB, UVC,
                    ColorForZ(A), ColorForZ(B), ColorForZ(C));
            }
            if (lat < LatSteps - 1)
            {
                AppendTri(Verts, Normals, UVs, Colors, Tangents, Tris, B, D, C, UVB, UVD, UVC,
                    ColorForZ(B), ColorForZ(D), ColorForZ(C));
            }
        }
    }

    UProceduralMeshComponent* Rock = NewProcComp(Owner, Parent, RelativeLocation, Rotation, true);
    Rock->CreateMeshSection_LinearColor(0, Verts, Tris, Normals, UVs, Colors, Tangents, false);
    ApplyPresetMaterial(Rock, Tint, Preset, 1.f);
    return Rock;
}

void ReedShapes::RuneStone(AActor* Owner, USceneComponent* Parent,
    FVector RelativeLocation, FRotator Rotation, float Height, float Width, FLinearColor RuneGlowColor)
{
    // Mossy stone plinth anchoring the monolith cleanly into the meadow.
    SculptedRock(Owner, Parent, RelativeLocation + FVector(0.f, 0.f, 8.f), Rotation,
        FVector(Width * 0.56f, Width * 0.86f, 24.f), static_cast<int32>(Width * 7.f),
        FLinearColor(0.68f, 0.74f, 0.68f), EReedMaterialPreset::CliffStone, 1.8f);

    TArray<FVector> C = {
        FVector(0, 0, -15),
        FVector(0, 0, Height * 0.25f),
        FVector(4, -3, Height * 0.65f),
        FVector(2, 2, Height * 0.90f),
        FVector(0, 0, Height)
    };
    TArray<FVector2D> R = {
        FVector2D(Width * 0.65f, Width * 0.34f),
        FVector2D(Width * 0.56f, Width * 0.28f),
        FVector2D(Width * 0.48f, Width * 0.24f),
        FVector2D(Width * 0.34f, Width * 0.18f),
        FVector2D(Width * 0.14f, Width * 0.10f)
    };
    TArray<FLinearColor> Cols = {
        FLinearColor(0.38f, 0.46f, 0.40f),
        FLinearColor(0.68f, 0.72f, 0.70f),
        FLinearColor(0.88f, 0.90f, 0.92f),
        FLinearColor(0.96f, 0.96f, 0.98f),
        FLinearColor(1.0f, 1.0f, 1.0f)
    };
    TaperedLoft(Owner, Parent, RelativeLocation, Rotation, C, R,
        FLinearColor(0.84f, 0.88f, 0.92f), EReedMaterialPreset::CliffStone, 2.f, &Cols, 6);

    // Crisp inlaid geometric Elder Futhark Norse rune strokes (steady CarvedRune glow, protruding ~2 cm from +X face).
    auto AddStroke = [&](FVector LocalOffset, float LengthCm, float ThicknessCm, float RollDeg)
    {
        TexturedPart(Owner, Parent, TEXT("Cube"),
            RelativeLocation + Rotation.RotateVector(LocalOffset),
            FVector(0.025f, ThicknessCm / 100.f, LengthCm / 100.f), RuneGlowColor,
            EReedMaterialPreset::CarvedRune, 1.f, Rotation + FRotator(0.f, 0.f, RollDeg), false);
    };
    const float FaceX = Width * 0.27f + 2.5f;
    const float MidZ = Height * 0.52f;
    // Central stave
    AddStroke(FVector(FaceX + 1.5f, -1.5f, MidZ), Height * 0.36f, 4.2f, 0.f);
    // Upper forked branches (Algiz / protection rune crown)
    AddStroke(FVector(FaceX + 2.2f,  10.f, MidZ + Height * 0.12f), Height * 0.13f, 3.6f, -38.f);
    AddStroke(FVector(FaceX + 2.2f, -13.f, MidZ + Height * 0.12f), Height * 0.13f, 3.6f,  38.f);
    // Mid angled cross-ward arms
    AddStroke(FVector(FaceX + 1.8f,   8.f, MidZ - Height * 0.01f), Height * 0.11f, 3.4f,  46.f);
    AddStroke(FVector(FaceX + 1.8f, -11.f, MidZ - Height * 0.05f), Height * 0.11f, 3.4f, -46.f);
    // Lower notched base bar
    AddStroke(FVector(FaceX + 0.5f,  -1.5f, MidZ - Height * 0.17f), 20.f, 3.6f, 90.f);
}

UProceduralMeshComponent* ReedShapes::GrassTuft(AActor* Owner, USceneComponent* Parent,
    FVector RelativeLocation, float Yaw, float Scale, FLinearColor Tint)
{
    TArray<FVector> Verts, Normals;
    TArray<FVector2D> UVs;
    TArray<FLinearColor> Colors;
    TArray<FProcMeshTangent> Tangents;
    TArray<int32> Tris;
    const FLinearColor RootCol(0.42f, 0.50f, 0.32f);
    const FLinearColor TipCol(1.0f, 1.0f, 0.82f);

    const float Angles[3] = { 0.f, 62.f, 124.f };
    for (int32 i = 0; i < 3; ++i)
    {
        const FRotator R(0.f, Angles[i], 0.f);
        const float W = 18.f * Scale;
        const float H = (26.f + i * 5.f) * Scale;
        const FVector Right = R.RotateVector(FVector(0.f, W, 0.f));
        const FVector Lean = R.RotateVector(FVector(7.f * Scale, 0.f, 0.f));
        const FVector B0 = -Right;
        const FVector B1 = Right;
        const FVector T0 = -Right * 0.55f + Lean + FVector(0.f, 0.f, H);
        const FVector T1 =  Right * 0.55f + Lean + FVector(0.f, 0.f, H);
        AppendTri(Verts, Normals, UVs, Colors, Tangents, Tris, B0, B1, T1, FVector2D(0,1), FVector2D(1,1), FVector2D(1,0), RootCol, RootCol, TipCol);
        AppendTri(Verts, Normals, UVs, Colors, Tangents, Tris, B0, T1, T0, FVector2D(0,1), FVector2D(1,0), FVector2D(0,0), RootCol, TipCol, TipCol);
        // Opposite side so grass blades catch light from any angle.
        AppendTri(Verts, Normals, UVs, Colors, Tangents, Tris, B0, T1, B1, FVector2D(0,1), FVector2D(1,0), FVector2D(1,1), RootCol, TipCol, RootCol);
        AppendTri(Verts, Normals, UVs, Colors, Tangents, Tris, B0, T0, T1, FVector2D(0,1), FVector2D(0,0), FVector2D(1,0), RootCol, TipCol, TipCol);
    }

    UProceduralMeshComponent* Tuft = NewProcComp(Owner, Parent, RelativeLocation, FRotator(0.f, Yaw, 0.f), false);
    Tuft->CreateMeshSection_LinearColor(0, Verts, Tris, Normals, UVs, Colors, Tangents, false);
    ApplyPresetMaterial(Tuft, Tint, EReedMaterialPreset::MeadowGrass, 1.f);
    return Tuft;
}
