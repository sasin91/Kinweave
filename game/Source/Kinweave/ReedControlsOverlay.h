#pragma once

#include "CoreMinimal.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Widgets/SCompoundWidget.h"

class SBorder;
class SBox;
class STextBlock;
class SWidget;

struct FReedHudState
{
    int32 PlayerSlot = 1;
    bool bUseSplitScreenKeys = false;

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

private:
    static constexpr int32 NumControlLines = 3;
    static constexpr int32 NumTrackerItems = 5;
    static constexpr int32 NumStatBars = 4;
    static constexpr int32 NumVigorOrbs = 3;
    static constexpr float StatBarTrackWidth = 188.f;
    static constexpr float SpeedGaugeTrackWidth = 158.f;

    TSharedRef<SWidget> BuildControlsChrome();
    TSharedRef<SWidget> BuildTrackerChrome();
    TSharedRef<SWidget> BuildCharacterPane();
    TSharedRef<SWidget> BuildFlightBar();
    TSharedRef<SWidget> MakeGlassCard(
        const TSharedRef<SWidget>& Content,
        const FSlateBrush* OuterBrush,
        const FSlateBrush* FallbackBrush,
        const FVector4& CornerRadius,
        float BlurStrength,
        const FMargin& InnerPadding) const;
    TSharedRef<SWidget> MakeKeycapPill(const FString& Label, TSharedPtr<STextBlock>* OutText = nullptr) const;
    TSharedRef<SWidget> MakeStatRow(const FString& Label, int32 Index, const FLinearColor& FillColor);

    void UpdateControlsChrome();
    void UpdateTrackerChrome();
    void UpdateCharacterPane();
    void UpdateFlightBar();

    FReedHudState CachedState;
    bool bChromeVisible = true;
    bool bCharacterPaneVisible = false;

    // Member brushes kept alive for the lifetime of the widget.
    FSlateRoundedBoxBrush GlassCardBrush;
    FSlateRoundedBoxBrush GlassCardFallbackBrush;
    FSlateRoundedBoxBrush GlassPillBrush;
    FSlateRoundedBoxBrush GlassPillFallbackBrush;
    FSlateRoundedBoxBrush FlightBarBrush;
    FSlateRoundedBoxBrush FlightBarFallbackBrush;
    FSlateRoundedBoxBrush SheenBrush;
    FSlateRoundedBoxBrush DividerBrush;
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

    // Top-left controls chrome.
    TSharedPtr<STextBlock> TitleText;
    TSharedPtr<STextBlock> ControlsHintText;
    TSharedPtr<STextBlock> ControlLineTexts[NumControlLines];

    // Top-right activity tracker.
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
};
