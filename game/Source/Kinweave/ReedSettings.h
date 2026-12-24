#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameUserSettings.h"
#include "ReedSettings.generated.h"

enum class EReedSound : uint8
{
    Music,
    Ambience,
    Instruments,
    Effects
};

// Graphics and sound choices for this machine, saved in GameUserSettings.ini.
UCLASS(config = GameUserSettings, configdonotcheckdefaults)
class KINWEAVE_API UReedSettings : public UGameUserSettings
{
    GENERATED_BODY()

public:
    static constexpr int32 CustomPreset = -1;

    static UReedSettings* Get();
    // Category level on its own. The master level is applied to the audio device.
    static float Volume(EReedSound Sound);

    UPROPERTY(config)
    bool bSoundEnabled = true;

    UPROPERTY(config)
    bool bSoundInBackground = false;

    UPROPERTY(config)
    float MasterVolume = 1.f;

    UPROPERTY(config)
    float MusicVolume = 1.f;

    UPROPERTY(config)
    float AmbienceVolume = 1.f;

    UPROPERTY(config)
    float InstrumentVolume = 1.f;

    UPROPERTY(config)
    float EffectsVolume = 1.f;

    // Exposure offset in stops.
    UPROPERTY(config)
    float Brightness = 0.f;

    // 0 off, 1 low, 2 high. The project config pins fog above the quality presets, so it needs its own setting.
    UPROPERTY(config)
    int32 FogQuality = 2;

    // 0 low to 3 epic, or CustomPreset when the individual settings differ.
    int32 GetPreset() const;
    void SetPreset(int32 Level);
    // Percent, or 0 to let the engine choose for the display.
    int32 GetRenderScale() const { return FMath::RoundToInt32(ScalabilityQuality.ResolutionQuality); }
    void SetRenderScale(int32 Percent) { ScalabilityQuality.ResolutionQuality = static_cast<float>(Percent); }

    void ResetGraphics();
    void ResetSound();
    void ApplySound() const;

    virtual void LoadSettings(bool bForceReload = false) override;
    virtual void ApplyNonResolutionSettings() override;
};
