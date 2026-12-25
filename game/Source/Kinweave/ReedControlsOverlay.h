#pragma once

#include "CoreMinimal.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Styling/SlateTypes.h"
#include "Widgets/SCompoundWidget.h"

class SBorder;
class SBox;
class STextBlock;
class SWidget;
class SWidgetSwitcher;

struct FReedMenuOptions
{
    float MouseSensitivity = 1.0f;
    bool bInvertLookY = false;
    bool bShowHudChrome = true;
};

struct FReedMenuCallbacks
{
    TFunction<void()> OnResume;
    TFunction<void()> OnOpenCharacterPane;
    TFunction<void()> OnToggleHudChrome;
    TFunction<void(float)> OnMouseSensitivityChanged;
    TFunction<void(bool)> OnInvertLookYChanged;
    TFunction<void()> OnReturnToClearing;
    TFunction<void()> OnExitGame;
};

enum class EReedSaveStatus : uint8
{
    Connecting, Saving, Offline, Ready
};

enum class EReedHudInstrument : uint8
{
    None,
    Drum,
    Flute
};

struct FReedHudState
{
    int32 PlayerSlot = 1;
    bool bUseSplitScreenKeys = false;

    EReedHudInstrument Instrument = EReedHudInstrument::None;
    bool bMounted = false;
    float FlightSpeed = 0.f;
    float Vigor = 3.f;
    bool bTailwind = false;
    bool bDashQuirkActive = false;

    bool bHasWyrmInfo = false;
    FString WyrmName;
    FString TraitName;
    FString TraitDesc;
    FString QuirkName;
    FString QuirkDesc;
    int32 SpeedStat = 8;
    int32 LiftStat = 8;
    int32 AgilityStat = 8;
    int32 VigorStat = 8;

    int32 BasketSteps = 0;
    EReedSaveStatus SaveStatus = EReedSaveStatus::Connecting;
    bool bCompanionPlayed = false;
    bool bPlacedMatOnClay = false;
    bool bSensedCurrent = false;
    bool bCaughtTailwind = false;
    bool bRodeThermal = false;
};

class KINWEAVE_API SReedControlsOverlay : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SReedControlsOverlay)
        : _PlayerSlot(1)
        , _bUseSplitScreenKeys(false)
    {}
        SLATE_ARGUMENT(int32, PlayerSlot)
        SLATE_ARGUMENT(bool, bUseSplitScreenKeys)
    SLATE_END_ARGS()

    SReedControlsOverlay();

    void Construct(const FArguments& InArgs);
    void SetPlayerSlot(int32 InPlayerSlot, bool bUseSplitScreenKeys = false);
    void UpdateHud(const FReedHudState& State);
    void SetChromeVisible(bool bVisible);
    void SetCharacterPaneVisible(bool bVisible);
    void SetFlightStatus(bool bMounted, float Vigor, bool bTailwind, bool bUseSplitScreenKeys = false);
    void SetMenuCallbacks(const FReedMenuCallbacks& InCallbacks);
    void SetMenuOptions(const FReedMenuOptions& InOptions);
    void SetGameMenuVisible(bool bVisible);
    bool IsGameMenuVisible() const { return bGameMenuVisible; }
    // 0 graphics, 1 sound, 2 gameplay.
    void ShowOptions(int32 Tab);

private:
    enum class EMenuPage : uint8
    {
        Main = 0,
        Options = 1,
        Controls = 2
    };

    static constexpr int32 NumControlLines = 3;
    static constexpr int32 NumTrackerItems = 5;
    static constexpr int32 NumBasketSteps = 3;
    static constexpr int32 NumStatBars = 4;
    static constexpr int32 NumVigorOrbs = 3;
    static constexpr int32 NumMenuControlsRows = 10;
    static constexpr float StatBarTrackWidth = 188.f;
    static constexpr float SpeedGaugeTrackWidth = 158.f;

    TSharedRef<SWidget> BuildControlsChrome();
    TSharedRef<SWidget> BuildTrackerChrome();
    TSharedRef<SWidget> BuildBasketTimeline();
    TSharedRef<SWidget> BuildCharacterPane();
    TSharedRef<SWidget> BuildFlightBar();
    TSharedRef<SWidget> BuildGameMenu();
    TSharedRef<SWidget> BuildGameMenuMainPage();
    TSharedRef<SWidget> BuildGameMenuOptionsPage();
    TSharedRef<SWidget> BuildGraphicsOptions();
    TSharedRef<SWidget> BuildSoundOptions();
    TSharedRef<SWidget> BuildGameplayOptions();
    TSharedRef<SWidget> MakeCycler(TFunction<FString()> Text, TFunction<void(int32)> OnStep);
    TSharedRef<SWidget> MakeSlider(float Min, float Max, TFunction<float()> Get, TFunction<void(float)> Set,
        TFunction<FString(float)> Format, TFunction<void()> OnDone);
    TSharedRef<SWidget> BuildGameMenuControlsPage();
    TSharedRef<SWidget> MakeGlassCard(
        const TSharedRef<SWidget>& Content,
        const FSlateBrush* OuterBrush,
        const FSlateBrush* FallbackBrush,
        const FVector4& CornerRadius,
        float BlurStrength,
        const FMargin& InnerPadding,
        bool bInteractive = false) const;
    TSharedRef<SWidget> MakeKeycapPill(const FString& Label, TSharedPtr<STextBlock>* OutText = nullptr) const;
    TSharedRef<SWidget> MakeStatRow(const FString& Label, int32 Index, const FLinearColor& FillColor);
    TSharedRef<SWidget> MakeMenuButton(
        const FString& Label,
        const FButtonStyle* Style,
        TFunction<void()> OnClicked,
        TSharedPtr<STextBlock>* OutLabel = nullptr);

    void UpdateControlsChrome();
    void UpdateTrackerChrome();
    void UpdateCharacterPane();
    void UpdateFlightBar();
    void UpdateGameMenu();
    void SetMenuPage(EMenuPage Page);

    FReedHudState CachedState;
    FReedMenuOptions CachedMenuOptions;
    FReedMenuCallbacks MenuCallbacks;
    bool bChromeVisible = true;
    bool bCharacterPaneVisible = false;
    bool bGameMenuVisible = false;
    EMenuPage MenuPage = EMenuPage::Main;

    // Member brushes kept alive for the lifetime of the widget.
    FSlateRoundedBoxBrush GlassCardBrush;
    FSlateRoundedBoxBrush GlassCardFallbackBrush;
    FSlateRoundedBoxBrush GlassPillBrush;
    FSlateRoundedBoxBrush GlassPillFallbackBrush;
    FSlateRoundedBoxBrush FlightBarBrush;
    FSlateRoundedBoxBrush FlightBarFallbackBrush;
    FSlateRoundedBoxBrush MenuCardBrush;
    FSlateRoundedBoxBrush MenuCardFallbackBrush;
    FSlateRoundedBoxBrush MenuScrimBrush;
    FSlateRoundedBoxBrush MenuButtonNormalBrush;
    FSlateRoundedBoxBrush MenuButtonHoveredBrush;
    FSlateRoundedBoxBrush MenuButtonPressedBrush;
    FSlateRoundedBoxBrush MenuAccentNormalBrush;
    FSlateRoundedBoxBrush MenuAccentHoveredBrush;
    FSlateRoundedBoxBrush MenuAccentPressedBrush;
    FButtonStyle MenuButtonStyle;
    FButtonStyle MenuButtonAccentStyle;
    FButtonStyle MenuSmallButtonStyle;
    FSlateRoundedBoxBrush SheenBrush;
    FSlateRoundedBoxBrush DividerBrush;
    FSlateRoundedBoxBrush BasketEmptyBrush;
    FSlateRoundedBoxBrush BasketCurrentBrush;
    FSlateRoundedBoxBrush BasketDoneBrush;
    FSlateRoundedBoxBrush KeycapBrush;
    FSlateRoundedBoxBrush TraitPillBrush;
    FSlateRoundedBoxBrush CurrentSensePillBrush;
    FSlateRoundedBoxBrush QuirkPillBrush;
    FSlateRoundedBoxBrush QuirkPillActiveBrush;
    FSlateRoundedBoxBrush StatTrackBrush;
    FSlateRoundedBoxBrush StatFillBrush;
    FSlateRoundedBoxBrush VigorOrbBezelBrush;
    FSlateRoundedBoxBrush VigorOrbBezelFullBrush;
    FSlateRoundedBoxBrush VigorOrbFillBrush;
    FSlateRoundedBoxBrush VigorOrbGlintBrush;
    FSlateRoundedBoxBrush SpeedTrackBrush;
    FSlateRoundedBoxBrush SpeedFillBrush;

    // Region roots.
    TSharedPtr<SWidget> ControlsChromeWidget;
    TSharedPtr<SWidget> TrackerChromeWidget;
    TSharedPtr<SWidget> CharacterPaneWidget;
    TSharedPtr<SWidget> FlightBarWidget;
    TSharedPtr<SWidget> GameMenuScrimWidget;
    TSharedPtr<SWidgetSwitcher> GameMenuSwitcher;
    TSharedPtr<SWidgetSwitcher> OptionsSwitcher;
    int32 OptionsTab = 0;

    // Top-left controls chrome.
    TSharedPtr<STextBlock> TitleText;
    TSharedPtr<STextBlock> ControlsHintText;
    TSharedPtr<STextBlock> ControlLineTexts[NumControlLines];

    // Top-right activity tracker.
    TSharedPtr<STextBlock> BasketCountText;
    TSharedPtr<SBorder> SaveBadge;
    TSharedPtr<STextBlock> SaveBadgeText;
    TSharedPtr<SBorder> BasketBoxes[NumBasketSteps];
    TSharedPtr<STextBlock> BasketChecks[NumBasketSteps];
    TSharedPtr<STextBlock> BasketLabels[NumBasketSteps];
    TSharedPtr<STextBlock> BasketKeys[NumBasketSteps];
    TSharedPtr<STextBlock> TrackerCountText;
    TSharedPtr<STextBlock> TrackerGlyphTexts[NumTrackerItems];
    TSharedPtr<STextBlock> TrackerLabelTexts[NumTrackerItems];

    // Character & Wyrm pane.
    TSharedPtr<STextBlock> PaneRiderText;
    TSharedPtr<SWidget> CurrentSenseBadge;
    TSharedPtr<STextBlock> WyrmNameText;
    TSharedPtr<SWidget> TraitPillWidget;
    TSharedPtr<STextBlock> TraitNameText;
    TSharedPtr<STextBlock> TraitDescText;
    TSharedPtr<SBox> StatFillBoxes[NumStatBars];
    TSharedPtr<SBorder> StatFillBorders[NumStatBars];
    TSharedPtr<STextBlock> StatValueTexts[NumStatBars];
    TSharedPtr<STextBlock> AbilityKeyWingbeatText;
    TSharedPtr<STextBlock> AbilityKeySurgeText;
    TSharedPtr<STextBlock> AbilityKeyMountText;
    TSharedPtr<STextBlock> AbilityKeyHornText;
    TSharedPtr<SBorder> QuirkPillBorder;
    TSharedPtr<STextBlock> QuirkHeaderText;
    TSharedPtr<STextBlock> QuirkActiveBadge;
    TSharedPtr<STextBlock> QuirkNameText;
    TSharedPtr<STextBlock> QuirkDescText;
    TSharedPtr<STextBlock> PaneFooterHintText;

    // Bottom-center flight bar.
    TSharedPtr<SBorder> VigorOrbBezels[NumVigorOrbs];
    TSharedPtr<SBorder> VigorOrbFills[NumVigorOrbs];
    TSharedPtr<SBox> VigorOrbFillBoxes[NumVigorOrbs];
    TSharedPtr<SBorder> VigorOrbGlints[NumVigorOrbs];
    TSharedPtr<STextBlock> SpeedValueText;
    TSharedPtr<SWidget> TailwindBadge;
    TSharedPtr<SBox> SpeedFillBox;
    TSharedPtr<SBorder> SpeedFillBorder;
    TSharedPtr<STextBlock> FlightKeycapsText;

    // Centered Esc game menu.
    TSharedPtr<STextBlock> MenuCharPaneLabel;
    TSharedPtr<STextBlock> MenuControlsKeys[NumMenuControlsRows];
    TSharedPtr<STextBlock> MenuControlsActions[NumMenuControlsRows];
};
