#include "ReedArtBakeCommandlet.h"

#if WITH_EDITOR
#include "Engine/Texture2D.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionAdd.h"
#include "Materials/MaterialExpressionComponentMask.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionFresnel.h"
#include "Materials/MaterialExpressionLinearInterpolate.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionNormalize.h"
#include "Materials/MaterialExpressionPanner.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionTextureSampleParameter2D.h"
#include "Materials/MaterialExpressionTime.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialExpressionVertexColor.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#endif

UReedArtBakeCommandlet::UReedArtBakeCommandlet()
{
    IsClient = false;
    IsEditor = true;
    IsServer = false;
    LogToConsole = true;
}

#if WITH_EDITOR
namespace
{
bool SaveAssetPackage(UPackage* Package, UObject* Asset, const FString& LongPackageName)
{
    Package->MarkPackageDirty();
    const FString Filename = FPackageName::LongPackageNameToFilename(
        LongPackageName, FPackageName::GetAssetPackageExtension());
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Filename), true);

    FSavePackageArgs SaveArgs;
    SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
    SaveArgs.SaveFlags = SAVE_None;
    SaveArgs.bWarnOfLongFilename = false;
    SaveArgs.bSlowTask = false;
    SaveArgs.Error = GWarn;
    return UPackage::SavePackage(Package, Asset, *Filename, SaveArgs);
}

template <typename T>
T* AddExpr(UMaterial* Material)
{
    T* Expr = NewObject<T>(Material);
    Material->GetExpressionCollection().AddExpression(Expr);
    return Expr;
}

UTexture2D* BakeTextureAndNormal(const FString& Name, float NormalStrength, UTexture2D** OutNormal)
{
    const FString SourcePath = FPaths::ProjectDir() / TEXT("ArtSource/Textures") / (Name + TEXT(".png"));
    FImage Loaded;
    if (!FImageUtils::LoadImage(*SourcePath, Loaded))
    {
        UE_LOG(LogTemp, Error, TEXT("ReedArtBake: failed to load %s"), *SourcePath);
        return nullptr;
    }

    if (Loaded.Format != ERawImageFormat::BGRA8)
    {
        Loaded.ChangeFormat(ERawImageFormat::BGRA8, EGammaSpace::sRGB);
    }

    const int32 W = Loaded.SizeX;
    const int32 H = Loaded.SizeY;
    const uint8* SrcBytes = Loaded.RawData.GetData();

    // 1. Albedo .uasset
    const FString AlbedoPkgName = FString::Printf(TEXT("/Game/Textures/%s"), *Name);
    UPackage* AlbedoPkg = CreatePackage(*AlbedoPkgName);
    AlbedoPkg->FullyLoad();
    UTexture2D* AlbedoTex = NewObject<UTexture2D>(AlbedoPkg, *Name, RF_Public | RF_Standalone);
    AlbedoTex->SRGB = true;
    AlbedoTex->CompressionSettings = TC_Default;
    AlbedoTex->AddressX = TA_Wrap;
    AlbedoTex->AddressY = TA_Wrap;
    AlbedoTex->MipGenSettings = TMGS_FromTextureGroup;
    AlbedoTex->Source.Init(W, H, 1, 1, TSF_BGRA8, SrcBytes);
    AlbedoTex->UpdateResource();
    AlbedoTex->PostEditChange();
    if (!SaveAssetPackage(AlbedoPkg, AlbedoTex, AlbedoPkgName))
    {
        UE_LOG(LogTemp, Error, TEXT("ReedArtBake: failed to save %s"), *AlbedoPkgName);
        return nullptr;
    }

    // 2. Seamless wrap-around Sobel tangent-space normal map .uasset
    TArray<float> Luma;
    Luma.SetNumUninitialized(W * H);
    for (int32 i = 0; i < W * H; ++i)
    {
        const float B = SrcBytes[i * 4 + 0] / 255.f;
        const float G = SrcBytes[i * 4 + 1] / 255.f;
        const float R = SrcBytes[i * 4 + 2] / 255.f;
        Luma[i] = 0.299f * R + 0.587f * G + 0.114f * B;
    }

    auto SampleL = [&](int32 X, int32 Y) -> float
    {
        const int32 WX = (X % W + W) % W;
        const int32 WY = (Y % H + H) % H;
        return Luma[WY * W + WX];
    };

    TArray<uint8> NormalBytes;
    NormalBytes.SetNumUninitialized(W * H * 4);
    for (int32 Y = 0; Y < H; ++Y)
    {
        for (int32 X = 0; X < W; ++X)
        {
            const float TL = SampleL(X - 1, Y - 1);
            const float T  = SampleL(X,     Y - 1);
            const float TR = SampleL(X + 1, Y - 1);
            const float L  = SampleL(X - 1, Y);
            const float R  = SampleL(X + 1, Y);
            const float BL = SampleL(X - 1, Y + 1);
            const float B  = SampleL(X,     Y + 1);
            const float BR = SampleL(X + 1, Y + 1);

            const float dX = (TR + 2.f * R + BR) - (TL + 2.f * L + BL);
            const float dY = (BL + 2.f * B + BR) - (TL + 2.f * T + TR);
            const FVector N = FVector(-dX * NormalStrength, -dY * NormalStrength, 1.f).GetSafeNormal();

            const int32 Idx = (Y * W + X) * 4;
            NormalBytes[Idx + 0] = static_cast<uint8>(FMath::Clamp(FMath::RoundToInt((N.Z * 0.5f + 0.5f) * 255.f), 0, 255));
            NormalBytes[Idx + 1] = static_cast<uint8>(FMath::Clamp(FMath::RoundToInt((N.Y * 0.5f + 0.5f) * 255.f), 0, 255));
            NormalBytes[Idx + 2] = static_cast<uint8>(FMath::Clamp(FMath::RoundToInt((N.X * 0.5f + 0.5f) * 255.f), 0, 255));
            NormalBytes[Idx + 3] = 255;
        }
    }

    const FString NormalName = Name + TEXT("_N");
    const FString NormalPkgName = FString::Printf(TEXT("/Game/Textures/%s"), *NormalName);
    UPackage* NormalPkg = CreatePackage(*NormalPkgName);
    NormalPkg->FullyLoad();
    UTexture2D* NormalTex = NewObject<UTexture2D>(NormalPkg, *NormalName, RF_Public | RF_Standalone);
    NormalTex->SRGB = false;
    NormalTex->CompressionSettings = TC_Normalmap;
    NormalTex->AddressX = TA_Wrap;
    NormalTex->AddressY = TA_Wrap;
    NormalTex->MipGenSettings = TMGS_FromTextureGroup;
    NormalTex->Source.Init(W, H, 1, 1, TSF_BGRA8, NormalBytes.GetData());
    NormalTex->UpdateResource();
    NormalTex->PostEditChange();
    if (!SaveAssetPackage(NormalPkg, NormalTex, NormalPkgName))
    {
        UE_LOG(LogTemp, Error, TEXT("ReedArtBake: failed to save %s"), *NormalPkgName);
        return nullptr;
    }

    if (OutNormal) *OutNormal = NormalTex;
    UE_LOG(LogTemp, Display, TEXT("ReedArtBake: baked %s (%dx%d) and %s"), *AlbedoPkgName, W, H, *NormalPkgName);
    return AlbedoTex;
}

bool BakeSurfaceMaterial(UTexture2D* DefaultColorTex, UTexture2D* DefaultNormalTex)
{
    const FString PkgName = TEXT("/Game/Materials/M_ReedSurface");
    UPackage* Pkg = CreatePackage(*PkgName);
    Pkg->FullyLoad();
    UMaterial* Mat = NewObject<UMaterial>(Pkg, TEXT("M_ReedSurface"), RF_Public | RF_Standalone);
    Mat->MaterialDomain = MD_Surface;
    Mat->BlendMode = BLEND_Opaque;
    Mat->TwoSided = false;
    Mat->bUsedWithSkeletalMesh = true;
    Mat->SetShadingModel(MSM_DefaultLit);

    auto* EdData = Mat->GetEditorOnlyData();

    auto* TexCoord = AddExpr<UMaterialExpressionTextureCoordinate>(Mat);
    auto* UVScale = AddExpr<UMaterialExpressionScalarParameter>(Mat);
    UVScale->ParameterName = TEXT("UVScale");
    UVScale->DefaultValue = 1.f;
    auto* ScaledUV = AddExpr<UMaterialExpressionMultiply>(Mat);
    ScaledUV->A.Connect(0, TexCoord);
    ScaledUV->B.Connect(0, UVScale);

    auto* BaseTex = AddExpr<UMaterialExpressionTextureSampleParameter2D>(Mat);
    BaseTex->ParameterName = TEXT("BaseColorTex");
    BaseTex->Texture = DefaultColorTex;
    BaseTex->SamplerType = SAMPLERTYPE_Color;
    BaseTex->Coordinates.Connect(0, ScaledUV);

    // Named "Color" so existing SetColorParameterValueOnMaterials(TEXT("Color"), ...) calls work unchanged.
    auto* TintColor = AddExpr<UMaterialExpressionVectorParameter>(Mat);
    TintColor->ParameterName = TEXT("Color");
    TintColor->DefaultValue = FLinearColor::White;

    auto* ColorMul = AddExpr<UMaterialExpressionMultiply>(Mat);
    ColorMul->A.Connect(0, BaseTex);
    ColorMul->B.Connect(0, TintColor);

    // Multiply by vertex color for WoW-style baked top-down gradient & ambient occlusion shading.
    auto* VertColor = AddExpr<UMaterialExpressionVertexColor>(Mat);
    auto* FinalColor = AddExpr<UMaterialExpressionMultiply>(Mat);
    FinalColor->A.Connect(0, ColorMul);
    FinalColor->B.Connect(0, VertColor);
    EdData->BaseColor.Connect(0, FinalColor);

    auto* NormalTex = AddExpr<UMaterialExpressionTextureSampleParameter2D>(Mat);
    NormalTex->ParameterName = TEXT("NormalTex");
    NormalTex->Texture = DefaultNormalTex;
    NormalTex->SamplerType = SAMPLERTYPE_Normal;
    NormalTex->Coordinates.Connect(0, ScaledUV);

    auto* FlatNormal = AddExpr<UMaterialExpressionConstant3Vector>(Mat);
    FlatNormal->Constant = FLinearColor(0.f, 0.f, 1.f);

    auto* NormalStrength = AddExpr<UMaterialExpressionScalarParameter>(Mat);
    NormalStrength->ParameterName = TEXT("NormalStrength");
    NormalStrength->DefaultValue = 0.75f;

    auto* NormalLerp = AddExpr<UMaterialExpressionLinearInterpolate>(Mat);
    NormalLerp->A.Connect(0, FlatNormal);
    NormalLerp->B.Connect(0, NormalTex);
    NormalLerp->Alpha.Connect(0, NormalStrength);
    EdData->Normal.Connect(0, NormalLerp);

    auto* Roughness = AddExpr<UMaterialExpressionScalarParameter>(Mat);
    Roughness->ParameterName = TEXT("Roughness");
    Roughness->DefaultValue = 0.75f;
    EdData->Roughness.Connect(0, Roughness);

    auto* Metallic = AddExpr<UMaterialExpressionScalarParameter>(Mat);
    Metallic->ParameterName = TEXT("Metallic");
    Metallic->DefaultValue = 0.f;
    EdData->Metallic.Connect(0, Metallic);

    auto* Specular = AddExpr<UMaterialExpressionScalarParameter>(Mat);
    Specular->ParameterName = TEXT("Specular");
    Specular->DefaultValue = 0.5f;
    EdData->Specular.Connect(0, Specular);

    auto* Emissive = AddExpr<UMaterialExpressionScalarParameter>(Mat);
    Emissive->ParameterName = TEXT("Emissive");
    Emissive->DefaultValue = 0.f;
    auto* EmissiveMul = AddExpr<UMaterialExpressionMultiply>(Mat);
    EmissiveMul->A.Connect(0, FinalColor);
    EmissiveMul->B.Connect(0, Emissive);
    EdData->EmissiveColor.Connect(0, EmissiveMul);

    Mat->PreEditChange(nullptr);
    Mat->PostEditChange();
    const bool bOk = SaveAssetPackage(Pkg, Mat, PkgName);
    UE_LOG(LogTemp, Display, TEXT("ReedArtBake: baked %s (%s)"), *PkgName, bOk ? TEXT("ok") : TEXT("FAIL"));
    return bOk;
}

bool BakeWaterMaterial(UTexture2D* DefaultWaterTex, UTexture2D* DefaultWaterNormal)
{
    const FString PkgName = TEXT("/Game/Materials/M_ReedWater");
    UPackage* Pkg = CreatePackage(*PkgName);
    Pkg->FullyLoad();
    UMaterial* Mat = NewObject<UMaterial>(Pkg, TEXT("M_ReedWater"), RF_Public | RF_Standalone);
    Mat->MaterialDomain = MD_Surface;
    Mat->BlendMode = BLEND_Opaque;
    Mat->SetShadingModel(MSM_DefaultLit);

    auto* EdData = Mat->GetEditorOnlyData();

    auto* TexCoord = AddExpr<UMaterialExpressionTextureCoordinate>(Mat);
    auto* UVScale = AddExpr<UMaterialExpressionScalarParameter>(Mat);
    UVScale->ParameterName = TEXT("UVScale");
    UVScale->DefaultValue = 8.f;
    auto* BaseUV = AddExpr<UMaterialExpressionMultiply>(Mat);
    BaseUV->A.Connect(0, TexCoord);
    BaseUV->B.Connect(0, UVScale);

    auto* TimeNode = AddExpr<UMaterialExpressionTime>(Mat);
    auto* FlowSpeed = AddExpr<UMaterialExpressionScalarParameter>(Mat);
    FlowSpeed->ParameterName = TEXT("FlowSpeed");
    FlowSpeed->DefaultValue = 0.12f;
    auto* FlowTime = AddExpr<UMaterialExpressionMultiply>(Mat);
    FlowTime->A.Connect(0, TimeNode);
    FlowTime->B.Connect(0, FlowSpeed);

    // Layer 1 scrolling ripples & caustics
    auto* Pan1 = AddExpr<UMaterialExpressionPanner>(Mat);
    Pan1->Coordinate.Connect(0, BaseUV);
    Pan1->Time.Connect(0, FlowTime);
    Pan1->SpeedX = 0.f;
    Pan1->SpeedY = 1.f;

    auto* Tex1 = AddExpr<UMaterialExpressionTextureSampleParameter2D>(Mat);
    Tex1->ParameterName = TEXT("WaterTex");
    Tex1->Texture = DefaultWaterTex;
    Tex1->SamplerType = SAMPLERTYPE_Color;
    Tex1->Coordinates.Connect(0, Pan1);

    auto* Norm1 = AddExpr<UMaterialExpressionTextureSampleParameter2D>(Mat);
    Norm1->ParameterName = TEXT("WaterNormal");
    Norm1->Texture = DefaultWaterNormal;
    Norm1->SamplerType = SAMPLERTYPE_Normal;
    Norm1->Coordinates.Connect(0, Pan1);

    // Layer 2 counter-scrolling scaled ripples & caustics
    auto* Scale2Const = AddExpr<UMaterialExpressionConstant>(Mat);
    Scale2Const->R = 1.65f;
    auto* UV2 = AddExpr<UMaterialExpressionMultiply>(Mat);
    UV2->A.Connect(0, BaseUV);
    UV2->B.Connect(0, Scale2Const);

    auto* Pan2 = AddExpr<UMaterialExpressionPanner>(Mat);
    Pan2->Coordinate.Connect(0, UV2);
    Pan2->Time.Connect(0, FlowTime);
    Pan2->SpeedX = 0.35f;
    Pan2->SpeedY = 0.65f;

    auto* Tex2 = AddExpr<UMaterialExpressionTextureSampleParameter2D>(Mat);
    Tex2->ParameterName = TEXT("WaterTex");
    Tex2->Texture = DefaultWaterTex;
    Tex2->SamplerType = SAMPLERTYPE_Color;
    Tex2->Coordinates.Connect(0, Pan2);

    auto* Norm2 = AddExpr<UMaterialExpressionTextureSampleParameter2D>(Mat);
    Norm2->ParameterName = TEXT("WaterNormal");
    Norm2->Texture = DefaultWaterNormal;
    Norm2->SamplerType = SAMPLERTYPE_Normal;
    Norm2->Coordinates.Connect(0, Pan2);

    // Combined tangent-space normal
    auto* NormAdd = AddExpr<UMaterialExpressionAdd>(Mat);
    NormAdd->A.Connect(0, Norm1);
    NormAdd->B.Connect(0, Norm2);
    auto* NormNorm = AddExpr<UMaterialExpressionNormalize>(Mat);
    NormNorm->VectorInput.Connect(0, NormAdd);

    auto* FlatNormal = AddExpr<UMaterialExpressionConstant3Vector>(Mat);
    FlatNormal->Constant = FLinearColor(0.f, 0.f, 1.f);
    auto* NormalStrength = AddExpr<UMaterialExpressionScalarParameter>(Mat);
    NormalStrength->ParameterName = TEXT("NormalStrength");
    NormalStrength->DefaultValue = 0.85f;
    auto* NormalLerp = AddExpr<UMaterialExpressionLinearInterpolate>(Mat);
    NormalLerp->A.Connect(0, FlatNormal);
    NormalLerp->B.Connect(0, NormNorm);
    NormalLerp->Alpha.Connect(0, NormalStrength);
    EdData->Normal.Connect(0, NormalLerp);

    // Average caustic water brightness
    auto* TexAdd = AddExpr<UMaterialExpressionAdd>(Mat);
    TexAdd->A.Connect(0, Tex1);
    TexAdd->B.Connect(0, Tex2);
    auto* HalfConst = AddExpr<UMaterialExpressionConstant>(Mat);
    HalfConst->R = 0.5f;
    auto* AvgWater = AddExpr<UMaterialExpressionMultiply>(Mat);
    AvgWater->A.Connect(0, TexAdd);
    AvgWater->B.Connect(0, HalfConst);

    auto* AvgMask = AddExpr<UMaterialExpressionComponentMask>(Mat);
    AvgMask->R = 1;
    AvgMask->G = 0;
    AvgMask->B = 0;
    AvgMask->A = 0;
    AvgMask->Input.Connect(0, AvgWater);

    auto* DeepColor = AddExpr<UMaterialExpressionVectorParameter>(Mat);
    DeepColor->ParameterName = TEXT("DeepColor");
    DeepColor->DefaultValue = FLinearColor(0.04f, 0.22f, 0.28f);

    auto* ShallowColor = AddExpr<UMaterialExpressionVectorParameter>(Mat);
    ShallowColor->ParameterName = TEXT("ShallowColor");
    ShallowColor->DefaultValue = FLinearColor(0.22f, 0.58f, 0.66f);

    auto* Fresnel = AddExpr<UMaterialExpressionFresnel>(Mat);
    Fresnel->Exponent = 3.5f;
    Fresnel->BaseReflectFraction = 0.04f;
    auto* DepthLerp = AddExpr<UMaterialExpressionLinearInterpolate>(Mat);
    DepthLerp->A.Connect(0, DeepColor);
    DepthLerp->B.Connect(0, ShallowColor);
    DepthLerp->Alpha.Connect(0, Fresnel);

    auto* CausticGain = AddExpr<UMaterialExpressionLinearInterpolate>(Mat);
    CausticGain->ConstA = 0.72f;
    CausticGain->ConstB = 1.35f;
    CausticGain->Alpha.Connect(0, AvgMask);

    auto* BaseColorMul = AddExpr<UMaterialExpressionMultiply>(Mat);
    BaseColorMul->A.Connect(0, DepthLerp);
    BaseColorMul->B.Connect(0, CausticGain);
    EdData->BaseColor.Connect(0, BaseColorMul);

    auto* EmissiveMul1 = AddExpr<UMaterialExpressionMultiply>(Mat);
    EmissiveMul1->A.Connect(0, AvgWater);
    EmissiveMul1->B.Connect(0, ShallowColor);
    auto* EmissiveStrength = AddExpr<UMaterialExpressionScalarParameter>(Mat);
    EmissiveStrength->ParameterName = TEXT("EmissiveStrength");
    EmissiveStrength->DefaultValue = 0.14f;
    auto* EmissiveMul2 = AddExpr<UMaterialExpressionMultiply>(Mat);
    EmissiveMul2->A.Connect(0, EmissiveMul1);
    EmissiveMul2->B.Connect(0, EmissiveStrength);
    EdData->EmissiveColor.Connect(0, EmissiveMul2);

    auto* Roughness = AddExpr<UMaterialExpressionScalarParameter>(Mat);
    Roughness->ParameterName = TEXT("Roughness");
    Roughness->DefaultValue = 0.06f;
    EdData->Roughness.Connect(0, Roughness);

    auto* Specular = AddExpr<UMaterialExpressionScalarParameter>(Mat);
    Specular->ParameterName = TEXT("Specular");
    Specular->DefaultValue = 0.90f;
    EdData->Specular.Connect(0, Specular);

    auto* Metallic = AddExpr<UMaterialExpressionScalarParameter>(Mat);
    Metallic->ParameterName = TEXT("Metallic");
    Metallic->DefaultValue = 0.06f;
    EdData->Metallic.Connect(0, Metallic);

    Mat->PreEditChange(nullptr);
    Mat->PostEditChange();
    const bool bOk = SaveAssetPackage(Pkg, Mat, PkgName);
    UE_LOG(LogTemp, Display, TEXT("ReedArtBake: baked %s (%s)"), *PkgName, bOk ? TEXT("ok") : TEXT("FAIL"));
    return bOk;
}

bool BakeMistMaterial(UTexture2D* DefaultMistTex)
{
    const FString PkgName = TEXT("/Game/Materials/M_ReedMist");
    UPackage* Pkg = CreatePackage(*PkgName);
    Pkg->FullyLoad();
    UMaterial* Mat = NewObject<UMaterial>(Pkg, TEXT("M_ReedMist"), RF_Public | RF_Standalone);
    Mat->MaterialDomain = MD_Surface;
    Mat->BlendMode = BLEND_Translucent;
    Mat->SetShadingModel(MSM_Unlit);
    Mat->TwoSided = true;

    auto* EdData = Mat->GetEditorOnlyData();

    auto* TexCoord = AddExpr<UMaterialExpressionTextureCoordinate>(Mat);
    auto* UVScale = AddExpr<UMaterialExpressionScalarParameter>(Mat);
    UVScale->ParameterName = TEXT("UVScale");
    UVScale->DefaultValue = 1.f;
    auto* ScaledUV = AddExpr<UMaterialExpressionMultiply>(Mat);
    ScaledUV->A.Connect(0, TexCoord);
    ScaledUV->B.Connect(0, UVScale);

    auto* Pan = AddExpr<UMaterialExpressionPanner>(Mat);
    Pan->Coordinate.Connect(0, ScaledUV);
    Pan->SpeedX = 0.08f;
    Pan->SpeedY = 0.22f;

    auto* MistTex = AddExpr<UMaterialExpressionTextureSampleParameter2D>(Mat);
    MistTex->ParameterName = TEXT("MistTex");
    MistTex->Texture = DefaultMistTex;
    MistTex->SamplerType = SAMPLERTYPE_Color;
    MistTex->Coordinates.Connect(0, Pan);

    auto* MistMask = AddExpr<UMaterialExpressionComponentMask>(Mat);
    MistMask->R = 1;
    MistMask->G = 0;
    MistMask->B = 0;
    MistMask->A = 0;
    MistMask->Input.Connect(0, MistTex);

    auto* ColorParam = AddExpr<UMaterialExpressionVectorParameter>(Mat);
    ColorParam->ParameterName = TEXT("Color");
    ColorParam->DefaultValue = FLinearColor(0.84f, 0.94f, 0.99f);

    auto* EmissiveStrength = AddExpr<UMaterialExpressionScalarParameter>(Mat);
    EmissiveStrength->ParameterName = TEXT("EmissiveStrength");
    EmissiveStrength->DefaultValue = 0.75f;

    auto* Emissive1 = AddExpr<UMaterialExpressionMultiply>(Mat);
    Emissive1->A.Connect(0, ColorParam);
    Emissive1->B.Connect(0, EmissiveStrength);
    auto* Emissive2 = AddExpr<UMaterialExpressionMultiply>(Mat);
    Emissive2->A.Connect(0, Emissive1);
    Emissive2->B.Connect(0, MistTex);
    EdData->EmissiveColor.Connect(0, Emissive2);

    auto* OpacityParam = AddExpr<UMaterialExpressionScalarParameter>(Mat);
    OpacityParam->ParameterName = TEXT("Opacity");
    OpacityParam->DefaultValue = 0.28f;
    auto* OpacityMod = AddExpr<UMaterialExpressionLinearInterpolate>(Mat);
    OpacityMod->ConstA = 0.45f;
    OpacityMod->ConstB = 1.0f;
    OpacityMod->Alpha.Connect(0, MistMask);
    auto* FinalOpacity = AddExpr<UMaterialExpressionMultiply>(Mat);
    FinalOpacity->A.Connect(0, OpacityParam);
    FinalOpacity->B.Connect(0, OpacityMod);
    EdData->Opacity.Connect(0, FinalOpacity);

    Mat->PreEditChange(nullptr);
    Mat->PostEditChange();
    const bool bOk = SaveAssetPackage(Pkg, Mat, PkgName);
    UE_LOG(LogTemp, Display, TEXT("ReedArtBake: baked %s (%s)"), *PkgName, bOk ? TEXT("ok") : TEXT("FAIL"));
    return bOk;
}
}
#endif

int32 UReedArtBakeCommandlet::Main(const FString& Params)
{
#if WITH_EDITOR
    const TCHAR* TextureNames[] = {
        TEXT("T_MeadowGrass"),
        TEXT("T_WetClay"),
        TEXT("T_WaterRipples"),
        TEXT("T_CliffStone"),
        TEXT("T_TreeBark"),
        TEXT("T_FoliageCanopy"),
        TEXT("T_WovenRush"),
        TEXT("T_WyrmScales"),
        TEXT("T_WovenCloth"),
        TEXT("T_NorseTunic"),
        TEXT("T_PipFoxFur"),
        TEXT("T_MossOtterFur"),
        TEXT("T_WyrmWing"),
        TEXT("T_SmoothSkin"),
        TEXT("T_VrykulSteel"),
        TEXT("T_VrykulBronze"),
        TEXT("T_VrykulLeather"),
        TEXT("T_WolfFur"),
    };

    UTexture2D* GrassTex = nullptr;
    UTexture2D* GrassNorm = nullptr;
    UTexture2D* WaterTex = nullptr;
    UTexture2D* WaterNorm = nullptr;

    for (const TCHAR* Name : TextureNames)
    {
        const FString StrName(Name);
        const float Strength = (StrName == TEXT("T_WaterRipples")) ? 2.6f
            : (StrName == TEXT("T_SmoothSkin")) ? 0.35f
            : (StrName == TEXT("T_VrykulSteel")) ? 1.4f
            : (StrName == TEXT("T_VrykulBronze")) ? 1.5f
            : (StrName == TEXT("T_VrykulLeather")) ? 1.6f
            : (StrName == TEXT("T_WolfFur")) ? 1.8f
            : 2.0f;
        UTexture2D* NormTex = nullptr;
        UTexture2D* ColorTex = BakeTextureAndNormal(StrName, Strength, &NormTex);
        if (!ColorTex || !NormTex)
        {
            return 1;
        }
        if (StrName == TEXT("T_MeadowGrass")) { GrassTex = ColorTex; GrassNorm = NormTex; }
        if (StrName == TEXT("T_WaterRipples")) { WaterTex = ColorTex; WaterNorm = NormTex; }
    }

    if (!BakeSurfaceMaterial(GrassTex, GrassNorm)) return 2;
    if (!BakeWaterMaterial(WaterTex, WaterNorm)) return 3;
    if (!BakeMistMaterial(WaterTex)) return 4;

    UE_LOG(LogTemp, Display, TEXT("ReedArtBake: complete"));
    return 0;
#else
    return 0;
#endif
}
