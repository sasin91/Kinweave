#include "ReedShapes.h"

#include "Components/MeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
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
        return { TEXT("/Game/Textures/T_VrykulSteel.T_VrykulSteel"), TEXT("/Game/Textures/T_VrykulSteel_N.T_VrykulSteel_N"), 0.30f, 0.68f, 0.78f, 0.50f, 0.f };
    case EReedMaterialPreset::VrykulSteel:
        return { TEXT("/Game/Textures/T_VrykulSteel.T_VrykulSteel"), TEXT("/Game/Textures/T_VrykulSteel_N.T_VrykulSteel_N"), 0.28f, 0.72f, 0.82f, 0.55f, 0.f };
    case EReedMaterialPreset::VrykulBronze:
        return { TEXT("/Game/Textures/T_VrykulBronze.T_VrykulBronze"), TEXT("/Game/Textures/T_VrykulBronze_N.T_VrykulBronze_N"), 0.32f, 0.74f, 0.80f, 0.58f, 0.f };
    case EReedMaterialPreset::VrykulLeather:
        return { TEXT("/Game/Textures/T_VrykulLeather.T_VrykulLeather"), TEXT("/Game/Textures/T_VrykulLeather_N.T_VrykulLeather_N"), 0.58f, 0.38f, 0.04f, 0.62f, 0.f };
    case EReedMaterialPreset::WolfFur:
        return { TEXT("/Game/Textures/T_WolfFur.T_WolfFur"), TEXT("/Game/Textures/T_WolfFur_N.T_WolfFur_N"), 0.88f, 0.20f, 0.f, 0.72f, 0.f };
    case EReedMaterialPreset::CarvedRune:
        return { TEXT("/Game/Textures/T_SmoothSkin.T_SmoothSkin"), TEXT("/Game/Textures/T_SmoothSkin_N.T_SmoothSkin_N"), 0.38f, 0.50f, 0.f, 0.10f, 1.6f };
    default:
        return {};
    }
}

void ApplyPresetMaterialIndex(UMeshComponent* Comp, int32 MaterialIndex, FLinearColor Tint,
    EReedMaterialPreset Preset, float UVScale, float RoughnessOverride = -1.f,
    float OpacityOverride = -1.f, float MetallicOverride = -1.f)
{
    if (!Comp) return;
    if (Preset == EReedMaterialPreset::RiverWater || Preset == EReedMaterialPreset::FjordWater)
    {
        if (UMaterialInterface* WaterMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_ReedWater.M_ReedWater")))
        {
            if (UMaterialInstanceDynamic* MID = Comp->CreateDynamicMaterialInstance(MaterialIndex, WaterMat))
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
            if (UMaterialInstanceDynamic* MID = Comp->CreateDynamicMaterialInstance(MaterialIndex, MistMat))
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
                if (UMaterialInstanceDynamic* MID = Comp->CreateDynamicMaterialInstance(MaterialIndex, SurfMat))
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

    if (UMaterialInstanceDynamic* Material = Comp->CreateDynamicMaterialInstance(MaterialIndex,
        LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"))))
    {
        Material->SetVectorParameterValue(TEXT("Color"), Tint);
    }
}

void ApplyPresetMaterial(UMeshComponent* Comp, FLinearColor Tint, EReedMaterialPreset Preset,
    float UVScale, float RoughnessOverride = -1.f, float OpacityOverride = -1.f,
    float MetallicOverride = -1.f)
{
    ApplyPresetMaterialIndex(Comp, 0, Tint, Preset, UVScale, RoughnessOverride, OpacityOverride, MetallicOverride);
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

namespace
{
USceneComponent* NewPivot(AActor* Owner, USceneComponent* Parent, FVector RelativeLocation, FRotator Rotation)
{
    USceneComponent* Pivot = NewObject<USceneComponent>(Owner);
    Pivot->SetupAttachment(Parent);
    Pivot->SetRelativeLocation(RelativeLocation);
    Pivot->SetRelativeRotation(Rotation);
    Pivot->RegisterComponent();
    return Pivot;
}

void AddRoundShield(AActor* Owner, USceneComponent* Parent, FVector LocalPos, FRotator FacingRot,
    float DiameterCm, FLinearColor FaceColor)
{
    const float D = DiameterCm / 100.f;
    // Cylinder flat face is along local Z; caller passes FacingRot orienting local Z outward.
    ReedShapes::TexturedPart(Owner, Parent, TEXT("Cylinder"), LocalPos,
        FVector(D, D, 0.045f), FaceColor, EReedMaterialPreset::NorseTunic, 1.f, FacingRot, true);
    const FVector Out = FacingRot.RotateVector(FVector::UpVector);
    ReedShapes::TexturedPart(Owner, Parent, TEXT("Cylinder"), LocalPos + Out * 0.4f,
        FVector(D * 1.07f, D * 1.07f, 0.032f), FLinearColor(0.86f, 0.68f, 0.28f),
        EReedMaterialPreset::ArmorMetal, 1.f, FacingRot, false);
    ReedShapes::TexturedPart(Owner, Parent, TEXT("Sphere"), LocalPos + Out * 2.5f,
        FVector(D * 0.28f, D * 0.28f, D * 0.16f), FLinearColor(0.42f, 0.46f, 0.52f),
        EReedMaterialPreset::ArmorMetal, 1.f, FacingRot, false);
}

void AddWarmBrazier(AActor* Owner, USceneComponent* Parent, FVector LocalPos, float Intensity, float Radius)
{
    ReedShapes::TexturedPart(Owner, Parent, TEXT("Cylinder"), LocalPos + FVector(0, 0, 62),
        FVector(0.20, 0.20, 1.24), FLinearColor(0.34f, 0.38f, 0.44f), EReedMaterialPreset::ArmorMetal, 1.f);
    ReedShapes::TexturedPart(Owner, Parent, TEXT("Sphere"), LocalPos + FVector(0, 0, 126),
        FVector(0.46, 0.46, 0.22), FLinearColor(0.28f, 0.30f, 0.34f), EReedMaterialPreset::ArmorMetal, 1.f);
    ReedShapes::TexturedPart(Owner, Parent, TEXT("Sphere"), LocalPos + FVector(0, 0, 134),
        FVector(0.32, 0.32, 0.10), FLinearColor(0.96f, 0.38f, 0.06f), EReedMaterialPreset::CarvedRune, 1.f, FRotator::ZeroRotator, false);
    ReedShapes::TexturedPart(Owner, Parent, TEXT("Cone"), LocalPos + FVector(0, 0, 146),
        FVector(0.16, 0.16, 0.22), FLinearColor(1.0f, 0.72f, 0.22f), EReedMaterialPreset::CarvedRune, 1.f, FRotator::ZeroRotator, false);
    ReedShapes::TexturedPart(Owner, Parent, TEXT("Sphere"), LocalPos + FVector(0, 0, 142),
        FVector(0.26, 0.26, 0.28), FLinearColor(1.0f, 0.56f, 0.14f), EReedMaterialPreset::WindMist, 1.f, FRotator::ZeroRotator, false, -1.f, 0.30f);

    UPointLightComponent* Fire = NewObject<UPointLightComponent>(Owner);
    Fire->SetupAttachment(Parent);
    Fire->SetRelativeLocation(LocalPos + FVector(0, 0, 168));
    Fire->SetIntensity(Intensity);
    Fire->SetLightColor(FLinearColor(1.0f, 0.54f, 0.16f));
    Fire->SetAttenuationRadius(Radius);
    Fire->SetCastShadows(false);
    Fire->RegisterComponent();
}
}

void ReedShapes::RingRampartSegment(AActor* Owner, USceneComponent* Parent,
    FVector RelativeLocation, FRotator Rotation,
    float SegmentWidth, float Depth, float Height, int32 Seed)
{
    FRandomStream Rand(Seed);
    USceneComponent* Root = NewPivot(Owner, Parent, RelativeLocation, Rotation);
    const float HalfW = SegmentWidth * 0.5f;

    // Turf earthwork berm: local +X outward, -X inward toward clearing, Y tangent.
    const FVector2D Profile[4] = {
        FVector2D(-Depth * 0.24f, -20.f),
        FVector2D(-Depth * 0.20f, Height),
        FVector2D( Depth * 0.16f, Height * 1.03f),
        FVector2D( Depth * 0.62f, -25.f)
    };
    const FLinearColor ProfCol[4] = {
        FLinearColor(0.42f, 0.48f, 0.34f),
        FLinearColor(0.76f, 0.86f, 0.66f),
        FLinearColor(0.90f, 0.96f, 0.78f),
        FLinearColor(0.48f, 0.54f, 0.40f)
    };

    TArray<FVector> Verts, Normals;
    TArray<FVector2D> UVs;
    TArray<FLinearColor> Colors;
    TArray<FProcMeshTangent> Tangents;
    TArray<int32> Tris;
    for (int32 i = 0; i < 3; ++i)
    {
        const FVector A(Profile[i].X,     -HalfW, Profile[i].Y);
        const FVector B(Profile[i].X,      HalfW, Profile[i].Y);
        const FVector C(Profile[i + 1].X, -HalfW, Profile[i + 1].Y);
        const FVector D(Profile[i + 1].X,  HalfW, Profile[i + 1].Y);
        const float V0 = static_cast<float>(i) * 0.9f;
        const float V1 = static_cast<float>(i + 1) * 0.9f;
        // Outward normal: Cross(C-A, B-A) gives -X on inner wall, +Z on crown, (+X,+Z) on outer slope.
        AppendTri(Verts, Normals, UVs, Colors, Tangents, Tris, A, B, C,
            FVector2D(0.f, V0), FVector2D(2.6f, V0), FVector2D(0.f, V1),
            ProfCol[i], ProfCol[i], ProfCol[i + 1]);
        AppendTri(Verts, Normals, UVs, Colors, Tangents, Tris, B, D, C,
            FVector2D(2.6f, V0), FVector2D(2.6f, V1), FVector2D(0.f, V1),
            ProfCol[i], ProfCol[i + 1], ProfCol[i + 1]);
    }
    UProceduralMeshComponent* Berm = NewProcComp(Owner, Root, FVector::ZeroVector, FRotator::ZeroRotator, true);
    Berm->CreateMeshSection_LinearColor(0, Verts, Tris, Normals, UVs, Colors, Tangents, false);
    ApplyPresetMaterial(Berm, FLinearColor(0.86f, 0.94f, 0.78f), EReedMaterialPreset::MeadowGrass, 1.f);

    // Inner heavy timber palisade revetment planks & horizontal tie-beam.
    constexpr int32 PlankCount = 9;
    const float PlankSpacing = SegmentWidth / static_cast<float>(PlankCount);
    const FLinearColor OakLight(0.62f, 0.46f, 0.34f);
    const FLinearColor OakDark(0.46f, 0.34f, 0.25f);
    for (int32 p = 0; p < PlankCount; ++p)
    {
        const float Y = -HalfW + (p + 0.5f) * PlankSpacing;
        const float ExtraH = Rand.FRandRange(18.f, 44.f);
        const float TotalH = Height + ExtraH;
        TexturedPart(Owner, Root, TEXT("Cube"),
            FVector(-Depth * 0.24f, Y, TotalH * 0.5f - 10.f),
            FVector(0.18f, (PlankSpacing * 0.92f) / 100.f, TotalH / 100.f),
            (p % 2 == 0) ? OakLight : OakDark, EReedMaterialPreset::TreeBark, 1.6f);
    }
    // Horizontal cross-beam & inner angled timber braces.
    TexturedPart(Owner, Root, TEXT("Cube"),
        FVector(-Depth * 0.34f, 0.f, Height * 0.72f),
        FVector(0.14f, (SegmentWidth + 14.f) / 100.f, 0.16f),
        OakDark, EReedMaterialPreset::TreeBark, 2.4f);
    for (double SideY : { -HalfW * 0.55f, HalfW * 0.55f })
    {
        TexturedPart(Owner, Root, TEXT("Cylinder"),
            FVector(-Depth * 0.40f, SideY, Height * 0.34f),
            FVector(0.13f, 0.13f, (Height * 0.88f) / 100.f),
            OakDark, EReedMaterialPreset::TreeBark, 1.4f, FRotator(-22.f, 0.f, 0.f));
    }
    // Low wooden parapet breastwork along the crown.
    TexturedPart(Owner, Root, TEXT("Cube"),
        FVector(-Depth * 0.10f, 0.f, Height + 24.f),
        FVector(0.12f, (SegmentWidth + 8.f) / 100.f, 0.28f),
        OakLight, EReedMaterialPreset::TreeBark, 2.f);

    // Subtle stone footing boulders anchoring the berm inside the clearing.
    for (int32 b = 0; b < 2; ++b)
    {
        const float Y = Rand.FRandRange(-HalfW * 0.72f, HalfW * 0.72f);
        SculptedRock(Owner, Root, FVector(-Depth * 0.34f, Y, 4.f),
            FRotator(0.f, Rand.FRandRange(0.f, 180.f), 0.f),
            FVector(Rand.FRandRange(28.f, 44.f), Rand.FRandRange(38.f, 64.f), Rand.FRandRange(20.f, 34.f)),
            Seed + b * 17 + 3, FLinearColor(0.70f, 0.76f, 0.72f), EReedMaterialPreset::CliffStone, 1.8f);
    }
}

void ReedShapes::TrelleborgGate(AActor* Owner, USceneComponent* Parent,
    FVector RelativeLocation, FRotator Rotation,
    float ClearWidth, float Depth, float Height,
    bool bClosedDoors, bool bWithBraziers)
{
    USceneComponent* Root = NewPivot(Owner, Parent, RelativeLocation, Rotation);
    const float HalfW = ClearWidth * 0.5f;
    const float HalfD = Depth * 0.5f;
    const FLinearColor Timber(0.56f, 0.42f, 0.31f);
    const FLinearColor DarkOak(0.38f, 0.28f, 0.20f);
    const FLinearColor ShieldRed(0.78f, 0.22f, 0.16f);
    const FLinearColor ShieldTeal(0.18f, 0.46f, 0.48f);

    // Twin heavy tunnel side walls & corner posts.
    for (double Side : { -1.0, 1.0 })
    {
        const double WallY = Side * (HalfW + 46.0);
        TexturedPart(Owner, Root, TEXT("Cube"), FVector(0.0, WallY, Height * 0.5),
            FVector(Depth / 100.f, 0.92f, Height / 100.f), DarkOak, EReedMaterialPreset::TreeBark, 2.2f);
        for (double EndX : { -HalfD, HalfD })
        {
            TexturedPart(Owner, Root, TEXT("Cylinder"), FVector(EndX, Side * (HalfW + 8.0), Height * 0.54),
                FVector(0.32f, 0.32f, (Height + 45.f) / 100.f), Timber, EReedMaterialPreset::TreeBark, 2.f);
            CurvedHorn(Owner, Root, FVector(EndX, Side * (HalfW + 10.0), Height + 32.f),
                FRotator(16.f, Side < 0 ? 180.f : 0.f, 0.f),
                72.f, 9.5f, 38.f, 0.f, DarkOak, EReedMaterialPreset::TreeBark);
        }
    }

    // Overhead timber lintel deck, parapet crest & cross-beam.
    TexturedPart(Owner, Root, TEXT("Cube"), FVector(0.0, 0.0, Height + 16.0),
        FVector((Depth + 52.f) / 100.f, (ClearWidth + 190.f) / 100.f, 0.44f), Timber, EReedMaterialPreset::TreeBark, 3.2f);
    TexturedPart(Owner, Root, TEXT("Cube"), FVector(HalfD + 18.0, 0.0, Height + 56.0),
        FVector(0.18f, (ClearWidth + 170.f) / 100.f, 0.46f), DarkOak, EReedMaterialPreset::TreeBark, 3.f);
    TexturedPart(Owner, Root, TEXT("Cube"), FVector(-HalfD - 18.0, 0.0, Height + 56.0),
        FVector(0.18f, (ClearWidth + 170.f) / 100.f, 0.46f), DarkOak, EReedMaterialPreset::TreeBark, 3.f);

    // Painted round Trelleborg shields mounted on the inward (+X) lintel face.
    const FRotator ShieldRot(90.f, 0.f, 0.f);
    for (int32 s = -1; s <= 1; ++s)
    {
        if (ClearWidth < 400.f && s == 0) continue;
        AddRoundShield(Owner, Root, FVector(HalfD + 30.0, s * FMath::Min(HalfW * 0.62, 175.0), Height + 34.0),
            ShieldRot, 66.f, (s % 2 == 0) ? ShieldTeal : ShieldRed);
    }

    // Optional recessed barred oak double doors (used for closed South & West fortress gates).
    if (bClosedDoors)
    {
        TexturedPart(Owner, Root, TEXT("Cube"), FVector(0.0, 0.0, Height * 0.46),
            FVector(0.24f, (ClearWidth + 8.f) / 100.f, (Height * 0.92f) / 100.f), DarkOak, EReedMaterialPreset::TreeBark, 2.f);
        TexturedPart(Owner, Root, TEXT("Cube"), FVector(13.0, 0.0, Height * 0.46),
            FVector(0.05f, 0.08f, (Height * 0.90f) / 100.f), FLinearColor(0.22f, 0.16f, 0.12f), EReedMaterialPreset::ArmorMetal, 1.f);
        for (double HingeZ : { Height * 0.24, Height * 0.66 })
        {
            TexturedPart(Owner, Root, TEXT("Cube"), FVector(14.0, 0.0, HingeZ),
                FVector(0.05f, (ClearWidth * 0.92f) / 100.f, 0.10f), FLinearColor(0.32f, 0.36f, 0.42f), EReedMaterialPreset::ArmorMetal, 1.f);
        }
        // Timber crossbar
        TexturedPart(Owner, Root, TEXT("Cube"), FVector(18.0, 0.0, Height * 0.42),
            FVector(0.10f, (ClearWidth * 0.86f) / 100.f, 0.14f), Timber, EReedMaterialPreset::TreeBark, 1.8f);
    }

    if (bWithBraziers)
    {
        const double BrazierY = FMath::Max(110.0, HalfW - 35.0);
        for (double Side : { -1.0, 1.0 })
        {
            AddWarmBrazier(Owner, Root, FVector(HalfD + 72.0, Side * BrazierY, 0.0), 2800.f, 900.f);
        }
    }
}

void ReedShapes::VikingHouse(AActor* Owner, USceneComponent* Parent,
    FVector RelativeLocation, FRotator Rotation,
    float Length, float Width, float WallHeight,
    FLinearColor RoofTint, bool bHasPorchHearth)
{
    USceneComponent* Root = NewPivot(Owner, Parent, RelativeLocation, Rotation);
    const float HalfL = Length * 0.5f;
    const float HalfW = Width * 0.5f;
    const float RidgeH = Width * 0.72f;
    const float EaveDrop = 16.f;
    const float RoofOverhangY = 38.f;
    const float RoofOverhangX = 44.f;
    auto BowX = [&](float V) -> float
    {
        const float T = 2.f * V - 1.f;
        return HalfW + (1.f - T * T) * Width * 0.14f;
    };

    // 1. Grounded mossy stone foundation plinth.
    TexturedPart(Owner, Root, TEXT("Cube"), FVector(0.0, 0.0, 10.0),
        FVector((Width * 1.32f) / 100.f, (Length * 1.05f) / 100.f, 0.24f),
        FLinearColor(0.68f, 0.72f, 0.68f), EReedMaterialPreset::CliffStone, 2.4f);

    // 2. Convex bowed Trelleborg timber walls (physically thin double-sided grids).
    constexpr int32 Cols = 7;
    constexpr int32 Rows = 3;
    const FLinearColor WallBot(0.42f, 0.34f, 0.28f);
    const FLinearColor WallMid(0.76f, 0.64f, 0.52f);
    const FLinearColor WallTop(0.58f, 0.48f, 0.40f);
    TArray<FVector> Verts, Normals;
    TArray<FVector2D> UVs;
    TArray<FLinearColor> Colors;
    TArray<FProcMeshTangent> Tangents;
    TArray<int32> Tris;
    for (double Side : { -1.0, 1.0 })
    {
        TArray<FVector> Grid;
        TArray<FLinearColor> GridCols;
        Grid.Reserve(Rows * Cols);
        GridCols.Reserve(Rows * Cols);
        for (int32 r = 0; r < Rows; ++r)
        {
            const float U = static_cast<float>(r) / static_cast<float>(Rows - 1);
            const float Z = 16.f + U * (WallHeight - 16.f);
            const FLinearColor RowCol = (r == 0) ? WallBot : (r == 1 ? WallMid : WallTop);
            for (int32 c = 0; c < Cols; ++c)
            {
                const float V = static_cast<float>(c) / static_cast<float>(Cols - 1);
                const float Y = FMath::Lerp(-HalfL, HalfL, V);
                const float X = static_cast<float>(Side) * BowX(V);
                Grid.Add(FVector(X, Y, Z));
                GridCols.Add(RowCol);
            }
        }
        AddDoubleSidedQuadGrid(Verts, Normals, UVs, Colors, Tangents, Tris, Grid, GridCols, Rows, Cols, 4.5f);
    }
    // Gable end walls (+HalfL and -HalfL).
    for (double EndSign : { -1.0, 1.0 })
    {
        const float Y = static_cast<float>(EndSign) * HalfL;
        const FVector BL(-HalfW, Y, 16.f);
        const FVector BR( HalfW, Y, 16.f);
        const FVector TL(-HalfW, Y, WallHeight);
        const FVector TR( HalfW, Y, WallHeight);
        const FVector Peak(0.f, Y, WallHeight + RidgeH);
        if (EndSign > 0.0)
        {
            AppendTri(Verts, Normals, UVs, Colors, Tangents, Tris, BL, BR, TR, FVector2D(0,0), FVector2D(1,0), FVector2D(1,1), WallBot, WallBot, WallTop);
            AppendTri(Verts, Normals, UVs, Colors, Tangents, Tris, BL, TR, TL, FVector2D(0,0), FVector2D(1,1), FVector2D(0,1), WallBot, WallTop, WallTop);
            AppendTri(Verts, Normals, UVs, Colors, Tangents, Tris, TL, TR, Peak, FVector2D(0,0), FVector2D(1,0), FVector2D(0.5f,1), WallTop, WallTop, WallMid);
        }
        else
        {
            AppendTri(Verts, Normals, UVs, Colors, Tangents, Tris, BR, BL, TL, FVector2D(0,0), FVector2D(1,0), FVector2D(1,1), WallBot, WallBot, WallTop);
            AppendTri(Verts, Normals, UVs, Colors, Tangents, Tris, BR, TL, TR, FVector2D(0,0), FVector2D(1,1), FVector2D(0,1), WallBot, WallTop, WallTop);
            AppendTri(Verts, Normals, UVs, Colors, Tangents, Tris, TR, TL, Peak, FVector2D(0,0), FVector2D(1,0), FVector2D(0.5f,1), WallTop, WallTop, WallMid);
        }
    }
    UProceduralMeshComponent* Walls = NewProcComp(Owner, Root, FVector::ZeroVector, FRotator::ZeroRotator, true);
    Walls->CreateMeshSection_LinearColor(0, Verts, Tris, Normals, UVs, Colors, Tangents, false);
    ApplyPresetMaterial(Walls, FLinearColor(0.76f, 0.58f, 0.42f), EReedMaterialPreset::TreeBark, 2.2f);

    // 3. Five slanted exterior Trelleborg raking buttress posts along both bowed walls.
    for (double Side : { -1.0, 1.0 })
    {
        for (int32 p = 0; p < 5; ++p)
        {
            const float V = static_cast<float>(p) / 4.f;
            const float Y = FMath::Lerp(-HalfL * 0.86f, HalfL * 0.86f, V);
            const float BaseX = static_cast<float>(Side) * (BowX(V) + 22.f);
            TexturedPart(Owner, Root, TEXT("Cylinder"),
                FVector(BaseX, Y, WallHeight * 0.48f),
                FVector(0.14f, 0.14f, (WallHeight * 1.08f) / 100.f),
                FLinearColor(0.46f, 0.34f, 0.24f), EReedMaterialPreset::TreeBark, 1.6f,
                FRotator(static_cast<float>(Side * -12.f), 0.f, 0.f));
        }
    }

    // 4. Steep curved hogback gable roof overhanging the bowed walls.
    const bool bThatch = RoofTint.R > RoofTint.G;
    const EReedMaterialPreset RoofPreset = bThatch ? EReedMaterialPreset::WovenRush : EReedMaterialPreset::FoliageCanopy;
    const FLinearColor EaveCol(0.56f, 0.54f, 0.50f);
    const FLinearColor RidgeCol(1.0f, 0.98f, 0.92f);
    TArray<FVector> RVerts, RNormals;
    TArray<FVector2D> RUVs;
    TArray<FLinearColor> RColors;
    TArray<FProcMeshTangent> RTangents;
    TArray<int32> RTris;
    for (double Side : { -1.0, 1.0 })
    {
        TArray<FVector> RGrid;
        TArray<FLinearColor> RGridCols;
        RGrid.Reserve(3 * Cols);
        RGridCols.Reserve(3 * Cols);
        for (int32 r = 0; r < 3; ++r)
        {
            const float U = static_cast<float>(r) / 2.f; // 0 = eave, 1 = ridge
            const FLinearColor RowCol = FMath::Lerp(EaveCol, RidgeCol, U);
            for (int32 c = 0; c < Cols; ++c)
            {
                const float V = static_cast<float>(c) / static_cast<float>(Cols - 1);
                const float T = 2.f * V - 1.f;
                const float Hogback = (1.f - T * T) * RidgeH * 0.14f;
                const float Y = FMath::Lerp(-HalfL - RoofOverhangY, HalfL + RoofOverhangY, V);
                const float EaveX = static_cast<float>(Side) * (BowX(V) + RoofOverhangX);
                const float X = FMath::Lerp(EaveX, 0.f, U);
                const float Z = FMath::Lerp(WallHeight - EaveDrop, WallHeight + RidgeH + Hogback, U)
                    + ((r == 1) ? 14.f : 0.f); // slight convex gable curve
                RGrid.Add(FVector(X, Y, Z));
                RGridCols.Add(RowCol);
            }
        }
        AddDoubleSidedQuadGrid(RVerts, RNormals, RUVs, RColors, RTangents, RTris, RGrid, RGridCols, 3, Cols, 6.0f);
    }
    UProceduralMeshComponent* Roof = NewProcComp(Owner, Root, FVector::ZeroVector, FRotator::ZeroRotator, true);
    Roof->CreateMeshSection_LinearColor(0, RVerts, RTris, RNormals, RUVs, RColors, RTangents, false);
    ApplyPresetMaterial(Roof, RoofTint, RoofPreset, 2.4f);

    // Ridgepole timber beam, crossed dragon-prow finials & stone smoke chimney.
    const float PeakZ = WallHeight + RidgeH + RidgeH * 0.12f;
    TexturedPart(Owner, Root, TEXT("Cube"), FVector(0.0, 0.0, PeakZ + 4.0),
        FVector(0.20f, (Length + RoofOverhangY * 2.f + 16.f) / 100.f, 0.22f),
        FLinearColor(0.38f, 0.28f, 0.20f), EReedMaterialPreset::TreeBark, 2.f);
    for (double EndSign : { -1.0, 1.0 })
    {
        for (double CrossSide : { -1.0, 1.0 })
        {
            CurvedHorn(Owner, Root,
                FVector(0.0, EndSign * (HalfL + RoofOverhangY * 0.6f), PeakZ - 14.f),
                FRotator(0.f, static_cast<float>(EndSign > 0.0 ? -90.f : 90.f), static_cast<float>(CrossSide * 18.f)),
                56.f, 6.5f, 34.f, static_cast<float>(CrossSide * 14.f),
                FLinearColor(0.42f, 0.30f, 0.20f), EReedMaterialPreset::TreeBark);
        }
    }
    TexturedPart(Owner, Root, TEXT("Cube"), FVector(-HalfW * 0.18f, HalfL * 0.22f, PeakZ + 22.f),
        FVector(0.46f, 0.52f, 0.64f), FLinearColor(0.68f, 0.70f, 0.72f), EReedMaterialPreset::CliffStone, 1.6f);

    // 5. Front doorway (+X face), warm hearth-lit amber windows & painted round shield.
    const float FrontX = BowX(0.5f);
    const FLinearColor DoorDark(0.30f, 0.20f, 0.14f);
    const FLinearColor TimberFrame(0.48f, 0.34f, 0.22f);
    const FLinearColor WindowGlow(1.0f, 0.66f, 0.22f);
    // Studded oak door with timber frame & threshold step.
    TexturedPart(Owner, Root, TEXT("Cube"), FVector(FrontX + 2.f, 0.f, 70.f),
        FVector(0.14f, 0.92f, 1.32f), DoorDark, EReedMaterialPreset::TreeBark, 1.4f);
    TexturedPart(Owner, Root, TEXT("Cube"), FVector(FrontX + 4.f, -49.f, 72.f),
        FVector(0.14f, 0.12f, 1.40f), TimberFrame, EReedMaterialPreset::TreeBark, 1.f);
    TexturedPart(Owner, Root, TEXT("Cube"), FVector(FrontX + 4.f,  49.f, 72.f),
        FVector(0.14f, 0.12f, 1.40f), TimberFrame, EReedMaterialPreset::TreeBark, 1.f);
    TexturedPart(Owner, Root, TEXT("Cube"), FVector(FrontX + 4.f,   0.f, 138.f),
        FVector(0.16f, 1.14f, 0.14f), TimberFrame, EReedMaterialPreset::TreeBark, 1.f);
    TexturedPart(Owner, Root, TEXT("Cube"), FVector(FrontX + 18.f,  0.f, 8.f),
        FVector(0.38f, 1.18f, 0.16f), FLinearColor(0.68f, 0.70f, 0.68f), EReedMaterialPreset::CliffStone, 1.4f);
    AddRoundShield(Owner, Root, FVector(FrontX + 12.f, 0.f, WallHeight - 16.f),
        FRotator(90.f, 0.f, 0.f), 50.f,
        bThatch ? FLinearColor(0.76f, 0.24f, 0.16f) : FLinearColor(0.18f, 0.48f, 0.50f));

    // Warm honey-amber hearth-lit windows with mullions flanking the door.
    for (double WinSide : { -1.0, 1.0 })
    {
        const float Wy = static_cast<float>(WinSide) * Length * 0.28f;
        const float Wv = (Wy + HalfL) / Length;
        const float Wx = BowX(Wv) + 3.f;
        TexturedPart(Owner, Root, TEXT("Cube"), FVector(Wx, Wy, WallHeight * 0.58f),
            FVector(0.06f, 0.50f, 0.48f), WindowGlow, EReedMaterialPreset::CarvedRune, 1.f, FRotator::ZeroRotator, false);
        TexturedPart(Owner, Root, TEXT("Cube"), FVector(Wx + 2.f, Wy, WallHeight * 0.58f),
            FVector(0.05f, 0.05f, 0.52f), TimberFrame, EReedMaterialPreset::TreeBark, 1.f, FRotator::ZeroRotator, false);
        TexturedPart(Owner, Root, TEXT("Cube"), FVector(Wx + 2.f, Wy, WallHeight * 0.58f),
            FVector(0.05f, 0.54f, 0.05f), TimberFrame, EReedMaterialPreset::TreeBark, 1.f, FRotator::ZeroRotator, false);
    }

    // 6. Optional stone-ringed outdoor porch hearth fire pit & firewood stack.
    if (bHasPorchHearth)
    {
        const FVector HearthPos(FrontX + 135.f, -HalfL * 0.42f, 0.f);
        for (int32 st = 0; st < 7; ++st)
        {
            const float Ang = (st / 7.f) * 2.f * PI;
            TexturedPart(Owner, Root, TEXT("Sphere"),
                HearthPos + FVector(FMath::Cos(Ang) * 38.f, FMath::Sin(Ang) * 38.f, 10.f),
                FVector(0.24f, 0.22f, 0.16f), FLinearColor(0.62f, 0.64f, 0.66f), EReedMaterialPreset::CliffStone, 1.f);
        }
        TexturedPart(Owner, Root, TEXT("Sphere"), HearthPos + FVector(0, 0, 8),
            FVector(0.46f, 0.46f, 0.12f), FLinearColor(0.96f, 0.36f, 0.06f), EReedMaterialPreset::CarvedRune, 1.f, FRotator::ZeroRotator, false);
        TexturedPart(Owner, Root, TEXT("Cone"), HearthPos + FVector(0, 0, 22),
            FVector(0.20f, 0.20f, 0.28f), FLinearColor(1.0f, 0.72f, 0.22f), EReedMaterialPreset::CarvedRune, 1.f, FRotator::ZeroRotator, false);
        UPointLightComponent* HearthLight = NewObject<UPointLightComponent>(Owner);
        HearthLight->SetupAttachment(Root);
        HearthLight->SetRelativeLocation(HearthPos + FVector(0, 0, 56));
        HearthLight->SetIntensity(2200.f);
        HearthLight->SetLightColor(FLinearColor(1.0f, 0.56f, 0.18f));
        HearthLight->SetAttenuationRadius(750.f);
        HearthLight->SetCastShadows(false);
        HearthLight->RegisterComponent();

        // Small stacked firewood rack beside the cottage wall.
        const FVector WoodPos(FrontX + 42.f, HalfL * 0.58f, 0.f);
        for (int32 row = 0; row < 2; ++row)
        {
            for (int32 log = 0; log < 3 - row; ++log)
            {
                TexturedPart(Owner, Root, TEXT("Cylinder"),
                    WoodPos + FVector(row * 0.f, (log - (2 - row) * 0.5f) * 16.f, 10.f + row * 14.f),
                    FVector(0.14f, 0.14f, 0.68f), FLinearColor(0.56f, 0.40f, 0.26f),
                    EReedMaterialPreset::TreeBark, 1.f, FRotator(90.f, 0.f, 0.f));
            }
        }
    }
}

USceneComponent* ReedShapes::VikingBoat(AActor* Owner, USceneComponent* Parent,
    FVector RelativeLocation, FRotator Rotation,
    float Length, float Beam, float HullDepth,
    bool bWithMastAndSail, FLinearColor SailTint)
{
    USceneComponent* Root = NewPivot(Owner, Parent, RelativeLocation, Rotation);
    const float HalfL = Length * 0.5f;
    const float HalfB = Beam * 0.5f;

    // 1. Double-ended curved clinker hull strakes (port & starboard double-sided quad grids).
    constexpr int32 Cols = 9;
    constexpr int32 Rows = 4;
    const FLinearColor KeelCol(0.32f, 0.24f, 0.18f);
    const FLinearColor MidHull(0.70f, 0.56f, 0.42f);
    const FLinearColor GunwaleCol(0.94f, 0.84f, 0.68f);
    TArray<FVector> Verts, Normals;
    TArray<FVector2D> UVs;
    TArray<FLinearColor> Colors;
    TArray<FProcMeshTangent> Tangents;
    TArray<int32> Tris;
    for (double Side : { -1.0, 1.0 })
    {
        TArray<FVector> Grid;
        TArray<FLinearColor> GridCols;
        Grid.Reserve(Rows * Cols);
        GridCols.Reserve(Rows * Cols);
        for (int32 r = 0; r < Rows; ++r)
        {
            const float U = static_cast<float>(r) / static_cast<float>(Rows - 1); // 0 = keel, 1 = gunwale
            const FLinearColor RowCol = (r == 0) ? KeelCol : (r < Rows - 1 ? MidHull : GunwaleCol);
            for (int32 c = 0; c < Cols; ++c)
            {
                const float V = static_cast<float>(c) / static_cast<float>(Cols - 1); // 0 = stern, 1 = bow
                const float T = 2.f * V - 1.f; // -1..+1
                const float WidthProfile = FMath::Max(0.02f, FMath::Cos(T * PI * 0.485f));
                const float SheerLift = T * T * HullDepth * 0.65f;
                const float X = T * HalfL;
                const float Y = static_cast<float>(Side) * HalfB * WidthProfile * FMath::Pow(U, 0.62f);
                const float Z = U * HullDepth + SheerLift;
                Grid.Add(FVector(X, Y, Z));
                GridCols.Add(RowCol);
            }
        }
        AddDoubleSidedQuadGrid(Verts, Normals, UVs, Colors, Tangents, Tris, Grid, GridCols, Rows, Cols, 4.0f);
    }
    UProceduralMeshComponent* Hull = NewProcComp(Owner, Root, FVector::ZeroVector, FRotator::ZeroRotator, true);
    Hull->CreateMeshSection_LinearColor(0, Verts, Tris, Normals, UVs, Colors, Tangents, false);
    ApplyPresetMaterial(Hull, FLinearColor(0.72f, 0.50f, 0.34f), EReedMaterialPreset::TreeBark, 2.2f);

    // Inner deck planks & transverse bench thwarts.
    TexturedPart(Owner, Root, TEXT("Cube"), FVector(0.f, 0.f, HullDepth * 0.38f),
        FVector((Length * 0.68f) / 100.f, (Beam * 0.64f) / 100.f, 0.08f),
        FLinearColor(0.62f, 0.46f, 0.32f), EReedMaterialPreset::TreeBark, 2.f);
    const int32 ThwartCount = bWithMastAndSail ? 5 : 3;
    for (int32 t = 0; t < ThwartCount; ++t)
    {
        const float Frac = (ThwartCount == 1) ? 0.f : (static_cast<float>(t) / (ThwartCount - 1) - 0.5f) * 1.15f;
        const float WProfile = FMath::Max(0.3f, FMath::Cos(Frac * PI * 0.48f));
        TexturedPart(Owner, Root, TEXT("Cube"), FVector(Frac * HalfL * 0.85f, 0.f, HullDepth * 0.68f),
            FVector(0.24f, (Beam * 0.80f * WProfile) / 100.f, 0.08f),
            FLinearColor(0.78f, 0.60f, 0.40f), EReedMaterialPreset::TreeBark, 1.5f);
    }

    // Swept dragon-prow bow (+X) and curled sternpost (-X).
    CurvedHorn(Owner, Root, FVector(HalfL * 0.94f, 0.f, HullDepth * 1.15f),
        FRotator(0.f, 180.f, 0.f), HullDepth * 1.35f, HullDepth * 0.14f, HullDepth * 1.15f, 0.f,
        FLinearColor(0.48f, 0.34f, 0.22f), EReedMaterialPreset::TreeBark);
    CurvedHorn(Owner, Root, FVector(-HalfL * 0.94f, 0.f, HullDepth * 1.15f),
        FRotator(0.f, 0.f, 0.f), HullDepth * 1.15f, HullDepth * 0.12f, HullDepth * 0.92f, 0.f,
        FLinearColor(0.48f, 0.34f, 0.22f), EReedMaterialPreset::TreeBark);

    if (bWithMastAndSail)
    {
        const float MastH = Length * 0.62f;
        const float YardW = Beam * 1.95f;
        const float SailH = MastH * 0.62f;
        const float YardZ = HullDepth + MastH * 0.82f;
        TexturedPart(Owner, Root, TEXT("Cylinder"), FVector(0.f, 0.f, HullDepth * 0.4f + MastH * 0.5f),
            FVector(0.18f, 0.18f, MastH / 100.f), FLinearColor(0.56f, 0.40f, 0.26f), EReedMaterialPreset::TreeBark, 2.f);
        TexturedPart(Owner, Root, TEXT("Cylinder"), FVector(12.f, 0.f, YardZ),
            FVector(0.12f, 0.12f, YardW / 100.f), FLinearColor(0.52f, 0.38f, 0.24f),
            EReedMaterialPreset::TreeBark, 2.f, FRotator(0.f, 0.f, 90.f));

        // Billowing curved square Viking sail (physically thin double-sided mesh).
        constexpr int32 SRows = 5;
        constexpr int32 SCols = 5;
        TArray<FVector> SGrid;
        TArray<FLinearColor> SGridCols;
        SGrid.Reserve(SRows * SCols);
        SGridCols.Reserve(SRows * SCols);
        for (int32 r = 0; r < SRows; ++r)
        {
            const float U = static_cast<float>(r) / (SRows - 1); // 0 = top yard, 1 = bottom edge
            const float Billow = FMath::Sin(U * PI) * Beam * 0.34f;
            const float Z = YardZ - U * SailH;
            for (int32 c = 0; c < SCols; ++c)
            {
                const float V = static_cast<float>(c) / (SCols - 1);
                const float Y = FMath::Lerp(-YardW * 0.48f, YardW * 0.48f, V);
                const float X = 18.f + Billow * (0.72f + 0.28f * FMath::Sin(V * PI));
                SGrid.Add(FVector(X, Y, Z));
                // Striped sail vertex tint (warm cream & crimson/SailTint bands).
                SGridCols.Add((c % 2 == 0) ? FLinearColor::White : FLinearColor(0.95f, 0.88f, 0.80f));
            }
        }
        TArray<FVector> SV, SN;
        TArray<FVector2D> SUV;
        TArray<FLinearColor> SC;
        TArray<FProcMeshTangent> ST;
        TArray<int32> STr;
        AddDoubleSidedQuadGrid(SV, SN, SUV, SC, ST, STr, SGrid, SGridCols, SRows, SCols, 2.0f);
        UProceduralMeshComponent* Sail = NewProcComp(Owner, Root, FVector::ZeroVector, FRotator::ZeroRotator, true);
        Sail->CreateMeshSection_LinearColor(0, SV, STr, SN, SUV, SC, ST, false);
        ApplyPresetMaterial(Sail, SailTint, EReedMaterialPreset::NorseTunic, 1.5f);

        // 4 painted round shields lining each gunwale.
        for (double Side : { -1.0, 1.0 })
        {
            const FRotator ShieldRot(0.f, 0.f, static_cast<float>(Side * -90.f));
            for (int32 s = 0; s < 4; ++s)
            {
                const float Frac = (static_cast<float>(s) / 3.f - 0.5f) * 0.96f;
                const float WProfile = FMath::Cos(Frac * PI * 0.48f);
                const FVector Pos(Frac * HalfL, static_cast<float>(Side) * (HalfB * WProfile + 6.f), HullDepth * 0.98f);
                AddRoundShield(Owner, Root, Pos, ShieldRot, HullDepth * 0.58f,
                    (s % 2 == 0) ? SailTint : FLinearColor(0.90f, 0.78f, 0.44f));
            }
        }

        // Warm stern lantern glowing over the fjord harbor.
        TexturedPart(Owner, Root, TEXT("Cube"), FVector(-HalfL * 0.86f, 0.f, HullDepth * 1.48f),
            FVector(0.22f, 0.22f, 0.30f), FLinearColor(1.0f, 0.68f, 0.22f),
            EReedMaterialPreset::CarvedRune, 1.f, FRotator::ZeroRotator, false);
    }
    else
    {
        // Wooden oars resting across the thwarts & a rolled reed bundle inside the skiff.
        for (double Side : { -1.0, 1.0 })
        {
            TexturedPart(Owner, Root, TEXT("Cylinder"),
                FVector(-Length * 0.04f, Side * HalfB * 0.42f, HullDepth * 0.78f),
                FVector(0.055f, 0.055f, (Length * 0.62f) / 100.f),
                FLinearColor(0.76f, 0.58f, 0.36f), EReedMaterialPreset::TreeBark, 1.f,
                FRotator(90.f, static_cast<float>(Side * 8.f), 0.f));
        }
        TexturedPart(Owner, Root, TEXT("Cylinder"),
            FVector(Length * 0.14f, 0.f, HullDepth * 0.56f),
            FVector(0.32f, 0.32f, 0.85f),
            FLinearColor(0.92f, 0.78f, 0.46f), EReedMaterialPreset::WovenRush, 1.5f,
            FRotator(0.f, 18.f, 88.f));
    }
    return Root;
}

void ReedShapes::ApplyPreset(UMeshComponent* Comp, int32 MaterialIndex, FLinearColor Tint,
    EReedMaterialPreset Preset, float UVScale)
{
    ApplyPresetMaterialIndex(Comp, MaterialIndex, Tint, Preset, UVScale);
}

void ReedShapes::VrykulHead(AActor* Owner, USceneComponent* Parent,
    FVector RelativeLocation, FRotator Rotation, bool bWarriorMale)
{
    USceneComponent* Root = NewPivot(Owner, Parent, RelativeLocation, Rotation);
    const float RX = bWarriorMale ? 12.2f : 10.6f;
    const float RY = bWarriorMale ? 11.4f : 9.8f;
    const float RZ = bWarriorMale ? 13.4f : 12.2f;
    const FLinearColor SkinTint = bWarriorMale
        ? FLinearColor(0.88f, 0.72f, 0.59f)
        : FLinearColor(0.95f, 0.80f, 0.68f);

    // 1. Sculpted 24x18 organic anatomical head mesh with brow, sockets, cheekbones, jaw & nose.
    constexpr int32 LatSteps = 18;
    constexpr int32 LonSteps = 24;
    const int32 Stride = LonSteps + 1;
    TArray<FVector> Verts, Normals;
    TArray<FVector2D> UVs;
    TArray<FLinearColor> Colors;
    TArray<FProcMeshTangent> Tangents;
    TArray<int32> Tris;
    TArray<FVector> GridPts;
    TArray<FLinearColor> GridCols;
    GridPts.Reserve((LatSteps + 1) * Stride);
    GridCols.Reserve((LatSteps + 1) * Stride);

    auto Gauss = [](float X, float Mu, float Sigma) -> float
    {
        const float D = (X - Mu) / Sigma;
        return FMath::Exp(-0.5f * D * D);
    };

    for (int32 lat = 0; lat <= LatSteps; ++lat)
    {
        const float V = static_cast<float>(lat) / static_cast<float>(LatSteps);
        const float Phi = V * PI; // 0 = crown, PI = chin/base
        const float SP = FMath::Sin(Phi);
        const float CP = FMath::Cos(Phi);
        for (int32 lon = 0; lon <= LonSteps; ++lon)
        {
            const float U = static_cast<float>(lon) / static_cast<float>(LonSteps);
            const float Theta = (U - 0.5f) * 2.f * PI; // 0 = +X forward
            const float ST = FMath::Sin(Theta);
            const float CT = FMath::Cos(Theta);

            float DispX = 0.f;
            float DispY = 0.f;
            float DispZ = 0.f;
            float Shade = 0.94f + 0.08f * CP;

            // Strong overhanging Vrykul brow ridge
            const float Brow = Gauss(Phi, 1.15f, 0.14f) * Gauss(FMath::Abs(Theta), 0.f, 0.62f);
            DispX += Brow * (bWarriorMale ? 2.4f : 1.1f);
            Shade += Brow * 0.05f;

            // Recessed eye sockets
            const float EyeL = Gauss(Phi, 1.38f, 0.11f) * Gauss(Theta, -0.40f, 0.18f);
            const float EyeR = Gauss(Phi, 1.38f, 0.11f) * Gauss(Theta,  0.40f, 0.18f);
            const float Socket = EyeL + EyeR;
            DispX -= Socket * 1.6f;
            Shade -= Socket * 0.24f;

            // Sculpted cheekbones
            const float CheekL = Gauss(Phi, 1.66f, 0.18f) * Gauss(Theta, -0.68f, 0.28f);
            const float CheekR = Gauss(Phi, 1.66f, 0.18f) * Gauss(Theta,  0.68f, 0.28f);
            DispX += (CheekL + CheekR) * (bWarriorMale ? 1.5f : 1.2f);
            DispY += (CheekR - CheekL) * 1.2f;
            Shade += (CheekL + CheekR) * 0.06f;

            // Sculpted nose bridge & tip
            const float NoseBridge = Gauss(Phi, 1.56f, 0.22f) * Gauss(Theta, 0.f, 0.11f);
            const float NoseTip = Gauss(Phi, 1.72f, 0.10f) * Gauss(Theta, 0.f, 0.12f);
            DispX += NoseBridge * 2.2f + NoseTip * 1.6f;
            Shade += NoseTip * 0.06f;

            // Chiseled square Vrykul jaw & chin
            const float JawBand = Gauss(Phi, 2.24f, 0.30f);
            const float JawFront = FMath::Max(0.f, CT);
            if (bWarriorMale)
            {
                DispY += ST * JawBand * 2.1f * (0.4f + 0.6f * JawFront);
                DispX += JawBand * Gauss(Theta, 0.f, 0.45f) * 2.0f;
            }
            else
            {
                DispY -= ST * JawBand * 1.1f; // graceful tapered jawline
                DispX += JawBand * Gauss(Theta, 0.f, 0.28f) * 1.3f;
            }
            // Subtle mouth recess
            const float Mouth = Gauss(Phi, 2.08f, 0.08f) * Gauss(FMath::Abs(Theta), 0.f, 0.26f);
            DispX -= Mouth * 0.85f;
            Shade -= Mouth * 0.20f;
            // Underside chin AO
            if (Phi > 2.35f) Shade -= (Phi - 2.35f) * 0.32f;

            const FVector P(
                SP * CT * RX + DispX,
                SP * ST * RY + DispY,
                CP * RZ + DispZ);
            GridPts.Add(P);
            Shade = FMath::Clamp(Shade, 0.56f, 1.08f);
            GridCols.Add(FLinearColor(Shade, Shade * 0.96f, Shade * 0.92f));
        }
    }
    for (int32 lat = 0; lat < LatSteps; ++lat)
    {
        for (int32 lon = 0; lon < LonSteps; ++lon)
        {
            const int32 I00 = lat * Stride + lon;
            const int32 I01 = I00 + 1;
            const int32 I10 = (lat + 1) * Stride + lon;
            const int32 I11 = I10 + 1;
            const FVector2D UV00(static_cast<float>(lon) / LonSteps, static_cast<float>(lat) / LatSteps);
            const FVector2D UV01(static_cast<float>(lon + 1) / LonSteps, static_cast<float>(lat) / LatSteps);
            const FVector2D UV10(static_cast<float>(lon) / LonSteps, static_cast<float>(lat + 1) / LatSteps);
            const FVector2D UV11(static_cast<float>(lon + 1) / LonSteps, static_cast<float>(lat + 1) / LatSteps);
            if (lat > 0)
            {
                AppendTri(Verts, Normals, UVs, Colors, Tangents, Tris,
                    GridPts[I00], GridPts[I01], GridPts[I10], UV00, UV01, UV10,
                    GridCols[I00], GridCols[I01], GridCols[I10]);
            }
            if (lat < LatSteps - 1)
            {
                AppendTri(Verts, Normals, UVs, Colors, Tangents, Tris,
                    GridPts[I01], GridPts[I11], GridPts[I10], UV01, UV11, UV10,
                    GridCols[I01], GridCols[I11], GridCols[I10]);
            }
        }
    }
    UProceduralMeshComponent* HeadMesh = NewProcComp(Owner, Root, FVector::ZeroVector, FRotator::ZeroRotator, true);
    HeadMesh->CreateMeshSection_LinearColor(0, Verts, Tris, Normals, UVs, Colors, Tangents, false);
    ApplyPresetMaterial(HeadMesh, SkinTint, EReedMaterialPreset::SmoothSkin, 1.f);

    // 2. Detailed eyes (sclera + glowing icy-blue/emerald iris + dark pupil), sculpted brows & crimson Norse warpaint.
    const FLinearColor IrisColor = bWarriorMale
        ? FLinearColor(0.32f, 0.78f, 1.0f)
        : FLinearColor(0.45f, 0.92f, 0.56f);
    const FLinearColor BrowHair = bWarriorMale
        ? FLinearColor(0.56f, 0.52f, 0.44f)
        : FLinearColor(0.76f, 0.60f, 0.34f);
    const FLinearColor Warpaint(0.68f, 0.14f, 0.12f);

    for (double Side : { -1.0, 1.0 })
    {
        const double EyeY = Side * (bWarriorMale ? 4.5 : 3.9);
        const double EyeX = bWarriorMale ? 10.6 : 9.4;
        const double EyeZ = bWarriorMale ? 2.4 : 2.1;
        // Sclera, glowing iris & pupil
        TexturedPart(Owner, Root, TEXT("Sphere"), FVector(EyeX, EyeY, EyeZ),
            FVector(0.028, 0.032, 0.026), FLinearColor(0.95f, 0.94f, 0.92f), EReedMaterialPreset::SmoothSkin, 1.f, FRotator::ZeroRotator, false);
        TexturedPart(Owner, Root, TEXT("Sphere"), FVector(EyeX + 1.0, EyeY * 1.02, EyeZ),
            FVector(0.018, 0.018, 0.018), IrisColor, EReedMaterialPreset::CarvedRune, 1.f, FRotator::ZeroRotator, false);
        Part(Owner, Root, TEXT("Sphere"), FVector(EyeX + 1.6, EyeY * 1.02, EyeZ),
            FVector(0.010, 0.010, 0.011), FLinearColor(0.04f, 0.04f, 0.05f), FRotator::ZeroRotator, false);
        // Fierce angled eyebrow
        TexturedPart(Owner, Root, TEXT("Cube"), FVector(EyeX + 1.4, EyeY * 1.02, EyeZ + 2.4),
            FVector(0.024, 0.048, 0.014), BrowHair, EReedMaterialPreset::WolfFur, 1.f,
            FRotator(0.f, static_cast<float>(Side * -14.f), static_cast<float>(Side * 18.f)), false);
        // Sculpted ear
        TexturedPart(Owner, Root, TEXT("Sphere"), FVector(-0.6, Side * (RY + 0.4), 0.6),
            FVector(0.024, 0.018, 0.044), SkinTint, EReedMaterialPreset::SmoothSkin, 1.f,
            FRotator(0.f, static_cast<float>(Side * -10.f), 0.f));
        // Crimson Norse warpaint stripes across cheeks
        TexturedPart(Owner, Root, TEXT("Cube"), FVector(EyeX - 0.8, EyeY * 1.38, EyeZ - 3.2),
            FVector(0.018, 0.052, 0.012), Warpaint, EReedMaterialPreset::SmoothSkin, 1.f,
            FRotator(0.f, static_cast<float>(Side * 38.f), static_cast<float>(Side * -16.f)), false);
    }

    if (bWarriorMale)
    {
        // --- Slot 1: King Ymiron style horned Vrykul Warrior ---
        const FLinearColor BeardColor(0.56f, 0.50f, 0.42f);
        const FLinearColor Bronze(0.86f, 0.66f, 0.30f);
        const FLinearColor Steel(0.60f, 0.65f, 0.72f);
        const FLinearColor HornIvory(0.88f, 0.80f, 0.64f);

        // Handlebar mustache
        for (double Side : { -1.0, 1.0 })
        {
            TArray<FVector> MusC = { {11.8, 0.0, -4.0}, {11.2, Side * 4.2, -5.0}, {8.8, Side * 7.2, -8.2} };
            TArray<FVector2D> MusR = { {2.4, 1.8}, {2.0, 1.6}, {1.2, 1.0} };
            TaperedLoft(Owner, Root, FVector::ZeroVector, FRotator::ZeroRotator, MusC, MusR, BeardColor, EReedMaterialPreset::WolfFur, 1.4f, nullptr, 8);
        }
        // Heavy 3-strand braided Vrykul beard with antique bronze clasps
        TArray<FVector> MidBeardC = { {8.5,0,-6.5}, {10.5,0,-14.0}, {10.0,0,-22.0}, {8.5,0,-29.0} };
        TArray<FVector2D> MidBeardR = { {6.8,4.6}, {5.8,4.2}, {4.0,3.2}, {1.8,1.5} };
        TaperedLoft(Owner, Root, FVector::ZeroVector, FRotator::ZeroRotator, MidBeardC, MidBeardR, BeardColor, EReedMaterialPreset::WolfFur, 1.6f, nullptr, 10);
        TexturedPart(Owner, Root, TEXT("Cylinder"), FVector(10.0, 0.0, -19.5), FVector(0.095, 0.095, 0.032), Bronze, EReedMaterialPreset::VrykulBronze, 1.f);
        for (double Side : { -1.0, 1.0 })
        {
            TArray<FVector> SB = { {7.0,Side*5.8,-6.0}, {8.0,Side*6.4,-13.0}, {7.6,Side*5.2,-20.5} };
            TArray<FVector2D> SR = { {3.8,3.2}, {3.2,2.6}, {1.4,1.2} };
            TaperedLoft(Owner, Root, FVector::ZeroVector, FRotator::ZeroRotator, SB, SR, BeardColor, EReedMaterialPreset::WolfFur, 1.4f, nullptr, 8);
            TexturedPart(Owner, Root, TEXT("Cylinder"), FVector(7.8, Side * 5.8, -15.5), FVector(0.068, 0.068, 0.026), Bronze, EReedMaterialPreset::VrykulBronze, 1.f);
        }
        // Long ash-blonde hair falling down the nape
        TArray<FVector> BackHairC = { {-9.5,0,2.0}, {-11.8,0,-7.0}, {-13.0,0,-17.0} };
        TArray<FVector2D> BackHairR = { {10.5,4.2}, {11.0,4.0}, {8.5,2.8} };
        TaperedLoft(Owner, Root, FVector::ZeroVector, FRotator::ZeroRotator, BackHairC, BackHairR, BeardColor, EReedMaterialPreset::WolfFur, 1.6f, nullptr, 10);

        // Forged Vrykul Iron Nasal War-Helm (upper skull dome + bronze brow band + nasal guard + cheek plates)
        TexturedPart(Owner, Root, TEXT("Sphere"), FVector(-0.4, 0.0, 5.2),
            FVector(0.275, 0.258, 0.220), Steel, EReedMaterialPreset::VrykulSteel, 2.f);
        TexturedPart(Owner, Root, TEXT("Cylinder"), FVector(0.0, 0.0, 5.6),
            FVector(0.268, 0.252, 0.042), Bronze, EReedMaterialPreset::VrykulBronze, 1.8f);
        TexturedPart(Owner, Root, TEXT("Cube"), FVector(12.6, 0.0, 2.0),
            FVector(0.028, 0.026, 0.088), Bronze, EReedMaterialPreset::VrykulBronze, 1.f);
        for (double Side : { -1.0, 1.0 })
        {
            TexturedPart(Owner, Root, TEXT("Cube"), FVector(2.8, Side * 11.4, -1.6),
                FVector(0.082, 0.022, 0.092), Steel, EReedMaterialPreset::VrykulSteel, 1.2f,
                FRotator(0.f, static_cast<float>(Side * 18.f), static_cast<float>(Side * -10.f)));
            // Dramatic sweeping curved Vrykul war-horns with bronze base collars!
            TexturedPart(Owner, Root, TEXT("Cylinder"), FVector(-0.6, Side * 11.8, 7.6),
                FVector(0.095, 0.095, 0.048), Bronze, EReedMaterialPreset::VrykulBronze, 1.f,
                FRotator(0.f, 0.f, static_cast<float>(Side * 62.f)));
            CurvedHorn(Owner, Root, FVector(-0.6, Side * 12.2, 8.2),
                FRotator(18.f, static_cast<float>(Side * 86.f), static_cast<float>(Side * -14.f)),
                34.f, 4.4f, 22.f, static_cast<float>(Side * -10.f),
                HornIvory, EReedMaterialPreset::SmoothSkin);
        }
    }
    else
    {
        // --- Slot 2: Hooded & Braided Vrykul Shieldmaiden / Huntress ---
        const FLinearColor Blonde(0.92f, 0.78f, 0.46f);
        const FLinearColor HoodColor(0.24f, 0.30f, 0.44f);
        const FLinearColor Bronze(0.88f, 0.68f, 0.32f);

        // Long sculpted golden-blonde shoulder braid draping over right collarbone + framing locks
        TArray<FVector> BraidC = { {0,8.2,1.0}, {4.5,10.2,-6.5}, {7.8,9.8,-15.5}, {9.4,8.6,-25.0}, {9.8,7.4,-32.0} };
        TArray<FVector2D> BraidR = { {3.6,3.2}, {3.8,3.4}, {3.4,3.0}, {2.6,2.2}, {1.2,1.1} };
        TaperedLoft(Owner, Root, FVector::ZeroVector, FRotator::ZeroRotator, BraidC, BraidR, Blonde, EReedMaterialPreset::WolfFur, 1.5f, nullptr, 10);
        TexturedPart(Owner, Root, TEXT("Cylinder"), FVector(8.0, 9.6, -17.0), FVector(0.078, 0.078, 0.028), Bronze, EReedMaterialPreset::VrykulBronze, 1.f);
        TexturedPart(Owner, Root, TEXT("Cylinder"), FVector(9.6, 8.2, -26.5), FVector(0.056, 0.056, 0.024), Bronze, EReedMaterialPreset::VrykulBronze, 1.f);
        for (double Side : { -1.0, 1.0 })
        {
            TArray<FVector> LockC = { {3.2,Side*9.2,4.5}, {6.0,Side*9.6,-3.0}, {6.8,Side*8.4,-11.0} };
            TArray<FVector2D> LockR = { {2.4,1.8}, {2.1,1.6}, {1.0,0.9} };
            TaperedLoft(Owner, Root, FVector::ZeroVector, FRotator::ZeroRotator, LockC, LockR, Blonde, EReedMaterialPreset::WolfFur, 1.2f, nullptr, 8);
        }

        // Dramatic pointed Norse ranger hood framing face & brow (double-sided cloth grid, full rear coverage)
        constexpr int32 HRows = 6;
        constexpr int32 HCols = 11;
        TArray<FVector> HGrid;
        TArray<FLinearColor> HColsArr;
        HGrid.Reserve(HRows * HCols);
        HColsArr.Reserve(HRows * HCols);
        for (int32 r = 0; r < HRows; ++r)
        {
            const float U = static_cast<float>(r) / static_cast<float>(HRows - 1); // 0 = front rim, 1 = rear point
            const float BackX = FMath::Lerp(8.5f, -21.0f, U);
            const float ArchR = FMath::Lerp(14.2f, 5.2f, FMath::Pow(U, 1.35f));
            const float ZLift = FMath::Lerp(0.0f, 5.5f, FMath::Sin(U * PI * 0.72f));
            const FLinearColor RowCol = FMath::Lerp(FLinearColor(1.0f, 0.98f, 0.94f), FLinearColor(0.55f, 0.58f, 0.68f), U);
            for (int32 c = 0; c < HCols; ++c)
            {
                const float V = static_cast<float>(c) / static_cast<float>(HCols - 1);
                const float Ang = FMath::Lerp(-PI * 0.78f, PI * 0.78f, V);
                const float Peak = (1.f - FMath::Abs(V - 0.5f) * 2.f) * 4.2f * (1.f - U * 0.4f);
                HGrid.Add(FVector(
                    BackX + FMath::Cos(Ang) * (U < 0.25f ? 3.5f : 0.f),
                    FMath::Sin(Ang) * ArchR,
                    FMath::Cos(Ang) * ArchR + ZLift + Peak + 1.5f));
                HColsArr.Add(RowCol);
            }
        }
        TArray<FVector> HV, HN;
        TArray<FVector2D> HUV;
        TArray<FLinearColor> HC;
        TArray<FProcMeshTangent> HT;
        TArray<int32> HTr;
        AddDoubleSidedQuadGrid(HV, HN, HUV, HC, HT, HTr, HGrid, HColsArr, HRows, HCols, 0.9f);
        UProceduralMeshComponent* Hood = NewProcComp(Owner, Root, FVector::ZeroVector, FRotator::ZeroRotator, true);
        Hood->CreateMeshSection_LinearColor(0, HV, HTr, HN, HUV, HC, HT, false);
        ApplyPresetMaterial(Hood, HoodColor, EReedMaterialPreset::NorseTunic, 1.8f);

        // Embossed antique bronze brow clasp crowning the hood peak
        TexturedPart(Owner, Root, TEXT("Sphere"), FVector(10.6, 0.0, 14.2),
            FVector(0.032, 0.048, 0.042), Bronze, EReedMaterialPreset::VrykulBronze, 1.f);
    }
    // Add solid rear cowl sphere so the hood never shows a gap from behind.
    if (!bWarriorMale)
    {
        TexturedPart(Owner, Root, TEXT("Sphere"), FVector(-2.5, 0.0, 2.2),
            FVector(0.24, 0.22, 0.24), FLinearColor(0.24f, 0.30f, 0.44f), EReedMaterialPreset::NorseTunic, 1.8f);
    }
}

void ReedShapes::VrykulPauldron(AActor* Owner, USceneComponent* Parent,
    FVector RelativeLocation, FRotator Rotation, float SideSign, bool bWarriorMale)
{
    USceneComponent* Root = NewPivot(Owner, Parent, RelativeLocation, Rotation);
    const float Scale = bWarriorMale ? 1.18f : 0.92f;
    const FLinearColor Steel(0.58f, 0.62f, 0.70f);
    const FLinearColor Bronze(0.88f, 0.66f, 0.28f);

    // Curved convex hammered-steel dome shell + lower tiered flange
    constexpr int32 Rows = 5;
    constexpr int32 Cols = 7;
    TArray<FVector> Grid;
    TArray<FLinearColor> GridCols;
    Grid.Reserve(Rows * Cols);
    GridCols.Reserve(Rows * Cols);
    for (int32 r = 0; r < Rows; ++r)
    {
        const float U = static_cast<float>(r) / static_cast<float>(Rows - 1); // 0 = neck edge, 1 = outer drop
        const float Pitch = FMath::Lerp(0.18f, 1.18f, U);
        const float R = 16.5f * Scale * (1.f + 0.14f * U);
        const FLinearColor RowCol = FMath::Lerp(FLinearColor(1.0f, 0.98f, 0.96f), FLinearColor(0.58f, 0.60f, 0.66f), U);
        for (int32 c = 0; c < Cols; ++c)
        {
            const float V = static_cast<float>(c) / static_cast<float>(Cols - 1);
            const float Yaw = FMath::Lerp(-1.12f, 1.12f, V);
            const float X = FMath::Sin(Yaw) * FMath::Sin(Pitch) * R * 1.15f;
            const float Y = SideSign * FMath::Cos(Yaw) * FMath::Sin(Pitch) * R;
            const float Z = FMath::Cos(Pitch) * R * 0.85f;
            Grid.Add(FVector(X, Y, Z));
            GridCols.Add(RowCol);
        }
    }
    TArray<FVector> V, N;
    TArray<FVector2D> UV;
    TArray<FLinearColor> C;
    TArray<FProcMeshTangent> T;
    TArray<int32> Tr;
    AddDoubleSidedQuadGrid(V, N, UV, C, T, Tr, Grid, GridCols, Rows, Cols, 1.4f);
    UProceduralMeshComponent* Shell = NewProcComp(Owner, Root, FVector::ZeroVector, FRotator::ZeroRotator, true);
    Shell->CreateMeshSection_LinearColor(0, V, Tr, N, UV, C, T, false);
    ApplyPresetMaterial(Shell, Steel, EReedMaterialPreset::VrykulSteel, 1.8f);

    // Lower tiered flange skirt, bronze rim & circular Viking clasp
    TexturedPart(Owner, Root, TEXT("Cube"),
        FVector(0.f, SideSign * 14.5f * Scale, -2.5f * Scale),
        FVector(0.24f * Scale, 0.06f * Scale, 0.14f * Scale),
        Steel, EReedMaterialPreset::VrykulSteel, 1.2f,
        FRotator(0.f, 0.f, SideSign * -28.f));
    TexturedPart(Owner, Root, TEXT("Cube"),
        FVector(0.f, SideSign * 15.8f * Scale, 2.5f * Scale),
        FVector(0.28f * Scale, 0.045f * Scale, 0.042f * Scale),
        Bronze, EReedMaterialPreset::VrykulBronze, 1.2f,
        FRotator(0.f, 0.f, SideSign * -22.f));
    TexturedPart(Owner, Root, TEXT("Cube"),
        FVector(0.f, SideSign * 9.f * Scale, 12.f * Scale),
        FVector(0.28f * Scale, 0.045f * Scale, 0.038f * Scale),
        Bronze, EReedMaterialPreset::VrykulBronze, 1.f,
        FRotator(0.f, 0.f, SideSign * 30.f));
    TexturedPart(Owner, Root, TEXT("Cylinder"),
        FVector(11.f * Scale, SideSign * 8.f * Scale, 5.f * Scale),
        FVector(0.085f * Scale, 0.085f * Scale, 0.03f * Scale),
        Bronze, EReedMaterialPreset::VrykulBronze, 1.f,
        FRotator(72.f, SideSign * 35.f, 0.f));
}

void ReedShapes::VrykulBeltAndTassets(AActor* Owner, USceneComponent* Parent,
    FVector RelativeLocation, FRotator Rotation, bool bWarriorMale, FLinearColor ClanTint)
{
    USceneComponent* Root = NewPivot(Owner, Parent, RelativeLocation, Rotation);
    const float W = bWarriorMale ? 1.14f : 0.94f;
    const FLinearColor Bronze(0.88f, 0.66f, 0.28f);
    const FLinearColor Leather(0.46f, 0.30f, 0.20f);

    // Wide Vrykul leather war-belt around pelvis
    TexturedPart(Owner, Root, TEXT("Cylinder"), FVector(0.f, 0.f, 4.f),
        FVector(0.30f * W, 0.36f * W, 0.14f),
        Leather, EReedMaterialPreset::VrykulLeather, 2.2f);
    // Large circular antique-bronze medallion buckle
    const float FrontX = 16.5f * W;
    TexturedPart(Owner, Root, TEXT("Cylinder"), FVector(FrontX, 0.f, 4.f),
        FVector(0.18f * W, 0.18f * W, 0.038f), Bronze, EReedMaterialPreset::VrykulBronze, 1.f, FRotator(90.f, 0.f, 0.f));
    TexturedPart(Owner, Root, TEXT("Cylinder"), FVector(FrontX + 1.4f, 0.f, 4.f),
        FVector(0.13f * W, 0.13f * W, 0.032f), Leather, EReedMaterialPreset::VrykulLeather, 1.f, FRotator(90.f, 0.f, 0.f));
    TexturedPart(Owner, Root, TEXT("Sphere"), FVector(FrontX + 2.8f, 0.f, 4.f),
        FVector(0.05f * W, 0.068f * W, 0.068f * W), Bronze, EReedMaterialPreset::VrykulBronze, 1.f);

    // 4 flared hip/front/back layered tassets with dark hem AO
    const FLinearColor TassetTop(0.95f, 0.92f, 0.88f);
    const FLinearColor TassetBot(0.55f, 0.48f, 0.44f);
    // Front & back banners
    DrapedCloak(Owner, Root, FVector(13.5f * W, 0.f, -1.f), FRotator(6.f, 180.f, 0.f),
        18.f * W, 24.f * W, 30.f, -5.f, ClanTint, EReedMaterialPreset::NorseTunic, TassetTop, TassetBot);
    DrapedCloak(Owner, Root, FVector(-14.f * W, 0.f, -1.f), FRotator(-6.f, 0.f, 0.f),
        22.f * W, 28.f * W, 34.f, 6.f, Leather, EReedMaterialPreset::VrykulLeather, TassetTop, TassetBot);
    // Left & right armored hip tassets
    for (double Side : { -1.0, 1.0 })
    {
        DrapedCloak(Owner, Root, FVector(0.f, static_cast<float>(Side) * 18.f * W, 0.f),
            FRotator(0.f, static_cast<float>(Side * -90.f), 0.f),
            18.f * W, 24.f * W, 28.f, 6.f, Leather, EReedMaterialPreset::VrykulLeather, TassetTop, TassetBot);
        TexturedPart(Owner, Root, TEXT("Cylinder"),
            FVector(0.f, static_cast<float>(Side) * 20.f * W, 4.f),
            FVector(0.068f * W, 0.068f * W, 0.03f), Bronze, EReedMaterialPreset::VrykulBronze, 1.f,
            FRotator(0.f, 0.f, 90.f));
    }
}
