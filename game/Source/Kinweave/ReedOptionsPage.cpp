#include "ReedControlsOverlay.h"

#include "Engine/Engine.h"
#include "Kismet/KismetSystemLibrary.h"
#include "ReedSettings.h"
#include "Styling/CoreStyle.h"
#include "UnrealEngine.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace ReedOptions
{
    const FLinearColor Gold(0.96f, 0.78f, 0.42f, 1.0f);
    const FLinearColor Cream(0.95f, 0.94f, 0.90f, 1.0f);
    const FLinearColor Muted(0.68f, 0.74f, 0.80f, 1.0f);
    const TCHAR* const TabNames[] = { TEXT("Graphics"), TEXT("Sound"), TEXT("Gameplay") };
    const TCHAR* const Levels[] = { TEXT("Low"), TEXT("Medium"), TEXT("High"), TEXT("Epic") };
    const TCHAR* const FogLevels[] = { TEXT("Off"), TEXT("Low"), TEXT("High") };
    const int32 RenderScales[] = { 0, 50, 67, 75, 85, 100 };
    const int32 FrameLimits[] = { 0, 30, 60, 90, 120, 144, 165, 240 };

    UReedSettings* Settings() { return UReedSettings::Get(); }

    void ApplyAndSave()
    {
        if (UReedSettings* S = Settings())
        {
            S->ApplyNonResolutionSettings();
            S->SaveSettings();
        }
    }

    template <int32 Count>
    int32 Step(const int32 (&Choices)[Count], int32 Current, int32 Direction)
    {
        // Start from the nearest listed choice when the saved value is not one of them.
        int32 Nearest = 0;
        for (int32 Index = 1; Index < Count; ++Index)
        {
            if (FMath::Abs(Choices[Index] - Current) < FMath::Abs(Choices[Nearest] - Current)) Nearest = Index;
        }
        return Choices[(Nearest + Direction + Count) % Count];
    }

    bool IsWindowed()
    {
        // The real window, since command-line flags can override the saved mode.
        return GSystemResolution.WindowMode == EWindowMode::Windowed;
    }

    void StepResolution(int32 Direction)
    {
        UReedSettings* S = Settings();
        TArray<FIntPoint> Sizes;
        if (!S || !IsWindowed() || !UKismetSystemLibrary::GetConvenientWindowedResolutions(Sizes) || Sizes.IsEmpty()) return;
        const FIntPoint Current(GSystemResolution.ResX, GSystemResolution.ResY);
        int32 Nearest = 0;
        for (int32 Index = 1; Index < Sizes.Num(); ++Index)
        {
            if (FMath::Abs(Sizes[Index].X - Current.X) < FMath::Abs(Sizes[Nearest].X - Current.X)) Nearest = Index;
        }
        S->SetFullscreenMode(EWindowMode::Windowed);
        S->SetScreenResolution(Sizes[(Nearest + Direction + Sizes.Num()) % Sizes.Num()]);
        S->ApplyResolutionSettings(false);
        S->SaveSettings();
    }

    void ToggleWindowMode()
    {
        UReedSettings* S = Settings();
        if (!S) return;
        S->SetFullscreenMode(IsWindowed() ? EWindowMode::WindowedFullscreen : EWindowMode::Windowed);
        S->ApplyResolutionSettings(false);
        S->SaveSettings();
    }

    TSharedRef<SWidget> Row(const TCHAR* Label, const TSharedRef<SWidget>& Control)
    {
        return SNew(SBox).HeightOverride(27.f)
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
                [
                    SNew(STextBlock).Text(FText::FromString(Label)).ColorAndOpacity(Cream)
                    .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 9))
                ]
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ Control ]
            ];
    }
}

TSharedRef<SWidget> SReedControlsOverlay::MakeCycler(TFunction<FString()> Text, TFunction<void(int32)> OnStep)
{
    auto Arrow = [&](const TCHAR* Glyph, int32 Direction)
    {
        return SNew(SBox).WidthOverride(26.f)
            [ MakeMenuButton(Glyph, &MenuSmallButtonStyle, [OnStep, Direction]() { OnStep(Direction); }) ];
    };
    return SNew(SHorizontalBox)
        + SHorizontalBox::Slot().AutoWidth()[ Arrow(TEXT("<"), -1) ]
        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
        [
            SNew(SBox).WidthOverride(116.f)
            [
                SNew(STextBlock).Justification(ETextJustify::Center).ColorAndOpacity(ReedOptions::Gold)
                .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 9))
                .Text_Lambda([Text]() { return FText::FromString(Text()); })
            ]
        ]
        + SHorizontalBox::Slot().AutoWidth()[ Arrow(TEXT(">"), 1) ];
}

TSharedRef<SWidget> SReedControlsOverlay::MakeSlider(
    float Min, float Max, TFunction<float()> Get, TFunction<void(float)> Set, TFunction<FString(float)> Format, TFunction<void()> OnDone)
{
    return SNew(SHorizontalBox)
        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
        [
            SNew(SBox).WidthOverride(122.f)
            [
                SNew(SSlider).MinValue(Min).MaxValue(Max).IsFocusable(false)
                .SliderBarColor(FLinearColor(1.f, 1.f, 1.f, 0.30f)).SliderHandleColor(ReedOptions::Gold)
                .Value_Lambda([Get]() { return Get(); })
                .OnValueChanged_Lambda([Set](float Value) { Set(Value); })
                .OnMouseCaptureEnd_Lambda([OnDone]() { if (OnDone) OnDone(); })
            ]
        ]
        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
        [
            SNew(SBox).WidthOverride(46.f)
            [
                SNew(STextBlock).Justification(ETextJustify::Right).ColorAndOpacity(ReedOptions::Gold)
                .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 9))
                .Text_Lambda([Get, Format]() { return FText::FromString(Format(Get())); })
            ]
        ];
}

TSharedRef<SWidget> SReedControlsOverlay::BuildGraphicsOptions()
{
    using namespace ReedOptions;
    TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
    auto Add = [&](const TCHAR* Label, const TSharedRef<SWidget>& Control) { Box->AddSlot().AutoHeight()[ Row(Label, Control) ]; };

    Add(TEXT("Quality Preset"), MakeCycler([]()
    {
        const int32 Preset = Settings() ? Settings()->GetPreset() : UReedSettings::CustomPreset;
        return FString(Preset == UReedSettings::CustomPreset ? TEXT("Custom") : Levels[Preset]);
    }, [](int32 Direction)
    {
        UReedSettings* S = Settings();
        if (!S) return;
        const int32 Preset = S->GetPreset();
        S->SetPreset(Preset == UReedSettings::CustomPreset ? 3 : (Preset + Direction + 4) % 4);
        ApplyAndSave();
    }));
    Add(TEXT("Window Mode"), MakeCycler(
        []() { return FString(IsWindowed() ? TEXT("Windowed") : TEXT("Fullscreen")); }, [](int32) { ToggleWindowMode(); }));
    Add(TEXT("Window Size"), MakeCycler([]()
    {
        return IsWindowed() ? FString::Printf(TEXT("%d x %d"), GSystemResolution.ResX, GSystemResolution.ResY) : FString(TEXT("Desktop"));
    }, [](int32 Direction) { StepResolution(Direction); }));
    Add(TEXT("Render Scale"), MakeCycler([]()
    {
        const int32 Percent = Settings() ? Settings()->GetRenderScale() : 0;
        return Percent > 0 ? FString::Printf(TEXT("%d%%"), Percent) : FString(TEXT("Auto"));
    }, [](int32 Direction)
    {
        if (UReedSettings* S = Settings()) S->SetRenderScale(Step(RenderScales, S->GetRenderScale(), Direction));
        ApplyAndSave();
    }));
    Add(TEXT("Frame Rate Limit"), MakeCycler([]()
    {
        const int32 Limit = Settings() ? FMath::RoundToInt32(Settings()->GetFrameRateLimit()) : 0;
        return Limit > 0 ? FString::Printf(TEXT("%d fps"), Limit) : FString(TEXT("Unlimited"));
    }, [](int32 Direction)
    {
        if (UReedSettings* S = Settings())
            S->SetFrameRateLimit(static_cast<float>(Step(FrameLimits, FMath::RoundToInt32(S->GetFrameRateLimit()), Direction)));
        ApplyAndSave();
    }));
    Add(TEXT("Vertical Sync"), MakeCycler(
        []() { return FString(Settings() && Settings()->IsVSyncEnabled() ? TEXT("On") : TEXT("Off")); }, [](int32)
    {
        if (UReedSettings* S = Settings()) S->SetVSyncEnabled(!S->IsVSyncEnabled());
        ApplyAndSave();
    }));
    Add(TEXT("Brightness"), MakeSlider(-1.f, 1.f, []() { return Settings() ? Settings()->Brightness : 0.f; },
        [](float Value) { if (UReedSettings* S = Settings()) S->Brightness = Value; },
        [](float Value) { return FString::Printf(TEXT("%+.1f"), Value); }, ApplyAndSave));

    using FGet = int32 (UGameUserSettings::*)() const;
    using FSet = void (UGameUserSettings::*)(int32);
    auto Quality = [&](const TCHAR* Label, FGet Get, FSet Set)
    {
        Add(Label, MakeCycler([Get]()
        {
            const UReedSettings* S = Settings();
            return FString(S ? Levels[FMath::Clamp((S->*Get)(), 0, 3)] : TEXT(""));
        }, [Get, Set](int32 Direction)
        {
            if (UReedSettings* S = Settings()) (S->*Set)((FMath::Clamp((S->*Get)(), 0, 3) + Direction + 4) % 4);
            ApplyAndSave();
        }));
    };
    Quality(TEXT("Shadows"), &UGameUserSettings::GetShadowQuality, &UGameUserSettings::SetShadowQuality);
    Quality(TEXT("Lighting"), &UGameUserSettings::GetGlobalIlluminationQuality, &UGameUserSettings::SetGlobalIlluminationQuality);
    Quality(TEXT("Reflections"), &UGameUserSettings::GetReflectionQuality, &UGameUserSettings::SetReflectionQuality);
    Add(TEXT("Fog and Light Shafts"), MakeCycler(
        []() { return FString(Settings() ? FogLevels[FMath::Clamp(Settings()->FogQuality, 0, 2)] : TEXT("")); }, [](int32 Direction)
    {
        if (UReedSettings* S = Settings()) S->FogQuality = (FMath::Clamp(S->FogQuality, 0, 2) + Direction + 3) % 3;
        ApplyAndSave();
    }));
    Quality(TEXT("Textures"), &UGameUserSettings::GetTextureQuality, &UGameUserSettings::SetTextureQuality);
    Quality(TEXT("Effects"), &UGameUserSettings::GetVisualEffectQuality, &UGameUserSettings::SetVisualEffectQuality);
    Quality(TEXT("Post Processing"), &UGameUserSettings::GetPostProcessingQuality, &UGameUserSettings::SetPostProcessingQuality);
    Quality(TEXT("Anti-Aliasing"), &UGameUserSettings::GetAntiAliasingQuality, &UGameUserSettings::SetAntiAliasingQuality);
    return Box;
}

TSharedRef<SWidget> SReedControlsOverlay::BuildSoundOptions()
{
    using namespace ReedOptions;
    TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
    auto Toggle = [&](const TCHAR* Label, bool UReedSettings::* Field)
    {
        Box->AddSlot().AutoHeight()[ Row(Label, MakeCycler(
            [Field]() { return FString(Settings() && Settings()->*Field ? TEXT("On") : TEXT("Off")); }, [Field](int32)
        {
            if (UReedSettings* S = Settings()) S->*Field = !(S->*Field);
            ApplyAndSave();
        })) ];
    };
    auto Level = [&](const TCHAR* Label, float UReedSettings::* Field)
    {
        Box->AddSlot().AutoHeight()[ Row(Label, MakeSlider(0.f, 1.f,
            [Field]() { return Settings() ? Settings()->*Field : 1.f; }, [Field](float Value)
        {
            if (UReedSettings* S = Settings())
            {
                S->*Field = Value;
                S->ApplySound();
            }
        }, [](float Value) { return FString::Printf(TEXT("%d%%"), FMath::RoundToInt32(Value * 100.f)); }, ApplyAndSave)) ];
    };
    Toggle(TEXT("Enable Sound"), &UReedSettings::bSoundEnabled);
    Level(TEXT("Master Volume"), &UReedSettings::MasterVolume);
    Level(TEXT("Music"), &UReedSettings::MusicVolume);
    Level(TEXT("Wind and Ambience"), &UReedSettings::AmbienceVolume);
    Level(TEXT("Instruments"), &UReedSettings::InstrumentVolume);
    Level(TEXT("Effects and Horn"), &UReedSettings::EffectsVolume);
    Toggle(TEXT("Sound in Background"), &UReedSettings::bSoundInBackground);
    return Box;
}

TSharedRef<SWidget> SReedControlsOverlay::BuildGameplayOptions()
{
    using namespace ReedOptions;
    return SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight()
        [
            Row(TEXT("Mouse Sensitivity"), MakeSlider(0.5f, 2.f, [this]() { return CachedMenuOptions.MouseSensitivity; }, [this](float Value)
            {
                CachedMenuOptions.MouseSensitivity = Value;
                if (MenuCallbacks.OnMouseSensitivityChanged) MenuCallbacks.OnMouseSensitivityChanged(Value);
            }, [](float Value) { return FString::Printf(TEXT("%.2fx"), Value); }, nullptr))
        ]
        + SVerticalBox::Slot().AutoHeight()
        [
            Row(TEXT("Invert Look Y"), MakeCycler(
                [this]() { return FString(CachedMenuOptions.bInvertLookY ? TEXT("On") : TEXT("Off")); }, [this](int32)
            {
                CachedMenuOptions.bInvertLookY = !CachedMenuOptions.bInvertLookY;
                if (MenuCallbacks.OnInvertLookYChanged) MenuCallbacks.OnInvertLookYChanged(CachedMenuOptions.bInvertLookY);
            }))
        ]
        + SVerticalBox::Slot().AutoHeight()
        [
            Row(TEXT("HUD Overlay"), MakeCycler(
                [this]() { return FString(CachedMenuOptions.bShowHudChrome ? TEXT("Shown") : TEXT("Hidden")); }, [this](int32)
            {
                CachedMenuOptions.bShowHudChrome = !CachedMenuOptions.bShowHudChrome;
                if (MenuCallbacks.OnToggleHudChrome) MenuCallbacks.OnToggleHudChrome();
            }))
        ];
}

void SReedControlsOverlay::ShowOptions(int32 Tab)
{
    OptionsTab = FMath::Clamp(Tab, 0, 2);
    if (OptionsSwitcher.IsValid()) OptionsSwitcher->SetActiveWidgetIndex(OptionsTab);
    SetMenuPage(EMenuPage::Options);
}

TSharedRef<SWidget> SReedControlsOverlay::BuildGameMenuOptionsPage()
{
    using namespace ReedOptions;
    TSharedRef<SVerticalBox> Tabs = SNew(SVerticalBox);
    for (int32 Tab = 0; Tab < UE_ARRAY_COUNT(TabNames); ++Tab)
    {
        // Two stacked buttons, so the open category keeps the gold style.
        Tabs->AddSlot().AutoHeight().Padding(FMargin(0.f, 0.f, 0.f, 6.f))
        [
            SNew(SWidgetSwitcher).WidgetIndex_Lambda([this, Tab]() { return OptionsTab == Tab ? 1 : 0; })
            + SWidgetSwitcher::Slot()[ MakeMenuButton(TabNames[Tab], &MenuButtonStyle, [this, Tab]() { ShowOptions(Tab); }) ]
            + SWidgetSwitcher::Slot()[ MakeMenuButton(TabNames[Tab], &MenuButtonAccentStyle, nullptr) ]
        ];
    }

    return SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(FMargin(0.f, 0.f, 0.f, 6.f))
        [
            SNew(STextBlock).Text(FText::FromString(TEXT("OPTIONS"))).ColorAndOpacity(Gold)
            .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 11))
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 0.f, 0.f, 12.f))
        [
            SNew(SBox).HeightOverride(1.f)[ SNew(SBorder).BorderImage(&DividerBrush).Padding(0.f) ]
        ]
        + SVerticalBox::Slot().AutoHeight()
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().AutoWidth().Padding(FMargin(0.f, 0.f, 18.f, 0.f))[ SNew(SBox).WidthOverride(104.f)[ Tabs ] ]
            + SHorizontalBox::Slot().FillWidth(1.f)
            [
                SAssignNew(OptionsSwitcher, SWidgetSwitcher).WidgetIndex(0)
                + SWidgetSwitcher::Slot()[ BuildGraphicsOptions() ]
                + SWidgetSwitcher::Slot()[ BuildSoundOptions() ]
                + SWidgetSwitcher::Slot()[ BuildGameplayOptions() ]
            ]
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 14.f, 0.f, 0.f))
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1.f).Padding(FMargin(0.f, 0.f, 8.f, 0.f))
            [
                SNew(SBox).Visibility_Lambda([this]() { return OptionsTab < 2 ? EVisibility::Visible : EVisibility::Hidden; })
                [
                    MakeMenuButton(TEXT("Defaults"), &MenuButtonStyle, [this]()
                    {
                        UReedSettings* S = Settings();
                        if (!S) return;
                        if (OptionsTab == 0) S->ResetGraphics();
                        else S->ResetSound();
                        ApplyAndSave();
                    })
                ]
            ]
            + SHorizontalBox::Slot().FillWidth(1.f)
            [
                MakeMenuButton(TEXT("Back"), &MenuButtonAccentStyle, [this]() { SetMenuPage(EMenuPage::Main); })
            ]
        ];
}
