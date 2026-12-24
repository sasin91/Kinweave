#include "ReedSettings.h"

#include "AudioDevice.h"
#include "Engine/Engine.h"
#include "HAL/IConsoleManager.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
    constexpr int32 EpicLevel = 3;

    int32 FogForPreset(int32 Level)
    {
        return FMath::Clamp(Level, 0, 2);
    }

    void Pin(const TCHAR* Name, int32 Value)
    {
        if (IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Name))
        {
            if (Variable->GetInt() != Value) Variable->Set(Value, ECVF_SetByCode);
        }
    }
}

UReedSettings* UReedSettings::Get()
{
    return GEngine ? Cast<UReedSettings>(GEngine->GetGameUserSettings()) : nullptr;
}

float UReedSettings::Volume(EReedSound Sound)
{
    const UReedSettings* Settings = Get();
    if (!Settings) return 1.f;
    float Level = 1.f;
    switch (Sound)
    {
    case EReedSound::Music: Level = Settings->MusicVolume; break;
    case EReedSound::Ambience: Level = Settings->AmbienceVolume; break;
    case EReedSound::Instruments: Level = Settings->InstrumentVolume; break;
    case EReedSound::Effects: Level = Settings->EffectsVolume; break;
    }
    return FMath::Clamp(Level, 0.f, 1.f);
}

int32 UReedSettings::GetPreset() const
{
    const Scalability::FQualityLevels& Q = ScalabilityQuality;
    const int32 Level = Q.ShadowQuality;
    const bool bUniform = Q.GlobalIlluminationQuality == Level && Q.ReflectionQuality == Level &&
        Q.TextureQuality == Level && Q.EffectsQuality == Level && Q.PostProcessQuality == Level &&
        Q.AntiAliasingQuality == Level && FogQuality == FogForPreset(Level);
    return bUniform && Level >= 0 && Level <= EpicLevel ? Level : CustomPreset;
}

void UReedSettings::SetPreset(int32 Level)
{
    // Render scale stays a separate choice.
    const float RenderScale = ScalabilityQuality.ResolutionQuality;
    ScalabilityQuality.SetFromSingleQualityLevel(FMath::Clamp(Level, 0, EpicLevel));
    ScalabilityQuality.ResolutionQuality = RenderScale;
    FogQuality = FogForPreset(Level);
}

void UReedSettings::ResetGraphics()
{
    SetPreset(EpicLevel);
    SetRenderScale(FMath::RoundToInt32(GetDefaultResolutionScale()));
    SetVSyncEnabled(false);
    SetFrameRateLimit(0.f);
    Brightness = 0.f;
}

void UReedSettings::ResetSound()
{
    bSoundEnabled = true;
    bSoundInBackground = false;
    MasterVolume = MusicVolume = AmbienceVolume = InstrumentVolume = EffectsVolume = 1.f;
}

void UReedSettings::ApplySound() const
{
    if (!GEngine) return;
    if (FAudioDeviceHandle Device = GEngine->GetMainAudioDevice())
    {
        Device->SetTransientPrimaryVolume(bSoundEnabled ? FMath::Clamp(MasterVolume, 0.f, 1.f) : 0.f);
    }
    FApp::SetUnfocusedVolumeMultiplier(bSoundInBackground ? 1.f : 0.f);
}

void UReedSettings::LoadSettings(bool bForceReload)
{
    Super::LoadSettings(bForceReload);
#if WITH_EDITOR
    // Render and audio checks should not depend on what the owner last chose.
    const TCHAR* Command = FCommandLine::Get();
    FString Test;
    if (!FParse::Value(Command, TEXT("ReedMenu="), Test) &&
        (FParse::Param(Command, TEXT("ReedCheckViews")) || FParse::Value(Command, TEXT("ReedTest="), Test)))
    {
        ResetSound();
        Brightness = 0.f;
        FogQuality = 2;
    }
#endif
}

void UReedSettings::ApplyNonResolutionSettings()
{
    Super::ApplyNonResolutionSettings();
    if (IsRunningDedicatedServer()) return;
    Pin(TEXT("r.VolumetricFog"), FogQuality > 0 ? 1 : 0);
    Pin(TEXT("r.VolumetricFog.GridPixelSize"), FogQuality > 1 ? 8 : 16);
    Pin(TEXT("r.VolumetricFog.GridSizeZ"), FogQuality > 1 ? 128 : 64);
    ApplySound();
}
