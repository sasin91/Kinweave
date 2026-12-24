#include "ReedControlsOverlay.h"

#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBackgroundBlur.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace ReedHudPalette
{
    const FLinearColor GlassFill(0.06f, 0.08f, 0.11f, 0.56f);
    const FLinearColor GlassFallbackFill(0.06f, 0.08f, 0.11f, 0.80f);
    const FLinearColor RimHairline(1.0f, 1.0f, 1.0f, 0.20f);
    const FLinearColor TopSheen(1.0f, 1.0f, 1.0f, 0.14f);
    const FLinearColor Divider(1.0f, 1.0f, 1.0f, 0.12f);

    const FLinearColor AccentGold(0.96f, 0.78f, 0.42f, 1.0f);
    const FLinearColor TailwindGlow(0.56f, 0.86f, 1.0f, 1.0f);
    const FLinearColor CreamText(0.95f, 0.94f, 0.90f, 1.0f);
    const FLinearColor MutedSlate(0.68f, 0.74f, 0.80f, 1.0f);

    const FLinearColor KeycapFill(1.0f, 1.0f, 1.0f, 0.08f);
    const FLinearColor KeycapRim(1.0f, 1.0f, 1.0f, 0.18f);

    const FLinearColor TraitPillFill(0.96f, 0.78f, 0.42f, 0.14f);
    const FLinearColor TraitPillRim(0.96f, 0.78f, 0.42f, 0.36f);

    const FLinearColor CurrentSenseFill(0.56f, 0.86f, 1.0f, 0.16f);
    const FLinearColor CurrentSenseRim(0.56f, 0.86f, 1.0f, 0.44f);

    const FLinearColor QuirkNormalFill(0.96f, 0.78f, 0.42f, 0.11f);
    const FLinearColor QuirkNormalRim(0.96f, 0.78f, 0.42f, 0.30f);
    const FLinearColor QuirkActiveFill(0.56f, 0.86f, 1.0f, 0.28f);
    const FLinearColor QuirkActiveRim(0.56f, 0.86f, 1.0f, 0.78f);

    const FLinearColor TrackFill(0.03f, 0.04f, 0.06f, 0.62f);
    const FLinearColor TrackRim(1.0f, 1.0f, 1.0f, 0.16f);

    const FLinearColor StatSpeed(0.56f, 0.86f, 1.0f, 0.92f);
    const FLinearColor StatLift(0.60f, 0.90f, 0.80f, 0.92f);
    const FLinearColor StatAgility(0.96f, 0.78f, 0.42f, 0.92f);
    const FLinearColor StatVigor(0.72f, 0.82f, 1.0f, 0.92f);

    const FLinearColor OrbEmptyFill(0.08f, 0.11f, 0.16f, 0.46f);
    const FLinearColor OrbRechargeFill(0.45f, 0.64f, 0.82f, 0.56f);
    const FLinearColor OrbFullFill(0.56f, 0.86f, 1.0f, 0.92f);
    const FLinearColor OrbBezelDim(1.0f, 1.0f, 1.0f, 0.22f);
    const FLinearColor OrbBezelFull(0.76f, 0.93f, 1.0f, 0.80f);

    const FLinearColor SpeedNormalFill(0.72f, 0.84f, 0.95f, 0.84f);
    const FLinearColor SpeedTailwindFill(0.56f, 0.86f, 1.0f, 1.0f);

    const FLinearColor MenuScrimFill(0.02f, 0.03f, 0.05f, 0.44f);
    const FLinearColor MenuCardFill(0.06f, 0.08f, 0.12f, 0.68f);
    const FLinearColor MenuCardFallbackFill(0.06f, 0.08f, 0.12f, 0.90f);
    const FLinearColor MenuBtnNormalFill(1.0f, 1.0f, 1.0f, 0.06f);
    const FLinearColor MenuBtnHoveredFill(1.0f, 1.0f, 1.0f, 0.14f);
    const FLinearColor MenuBtnPressedFill(1.0f, 1.0f, 1.0f, 0.20f);
    const FLinearColor MenuBtnRim(1.0f, 1.0f, 1.0f, 0.18f);
    const FLinearColor MenuAccentNormalFill(0.96f, 0.78f, 0.42f, 0.18f);
    const FLinearColor MenuAccentHoveredFill(0.96f, 0.78f, 0.42f, 0.28f);
    const FLinearColor MenuAccentPressedFill(0.96f, 0.78f, 0.42f, 0.36f);
    const FLinearColor MenuAccentRim(0.96f, 0.78f, 0.42f, 0.62f);

    const TCHAR* TrackerLabels[5] = {
        TEXT("Play with companion"),
        TEXT("Lay a rush mat on wet clay"),
        TEXT("Read the river current"),
        TEXT("Catch Tailwind on a wyrm"),
        TEXT("Ride a valley thermal")
    };
}

SReedControlsOverlay::SReedControlsOverlay()
    : GlassCardBrush(ReedHudPalette::GlassFill, 10.f, ReedHudPalette::RimHairline, 1.f)
    , GlassCardFallbackBrush(ReedHudPalette::GlassFallbackFill, 10.f, ReedHudPalette::RimHairline, 1.f)
    , GlassPillBrush(ReedHudPalette::GlassFill, 8.f, ReedHudPalette::RimHairline, 1.f)
    , GlassPillFallbackBrush(ReedHudPalette::GlassFallbackFill, 8.f, ReedHudPalette::RimHairline, 1.f)
    , FlightBarBrush(ReedHudPalette::GlassFill, 12.f, ReedHudPalette::RimHairline, 1.f)
    , FlightBarFallbackBrush(ReedHudPalette::GlassFallbackFill, 12.f, ReedHudPalette::RimHairline, 1.f)
    , MenuCardBrush(ReedHudPalette::MenuCardFill, 12.f, ReedHudPalette::RimHairline, 1.f)
    , MenuCardFallbackBrush(ReedHudPalette::MenuCardFallbackFill, 12.f, ReedHudPalette::RimHairline, 1.f)
    , MenuScrimBrush(ReedHudPalette::MenuScrimFill, 0.f)
    , MenuButtonNormalBrush(ReedHudPalette::MenuBtnNormalFill, 7.f, ReedHudPalette::MenuBtnRim, 1.f)
    , MenuButtonHoveredBrush(ReedHudPalette::MenuBtnHoveredFill, 7.f, ReedHudPalette::RimHairline, 1.f)
    , MenuButtonPressedBrush(ReedHudPalette::MenuBtnPressedFill, 7.f, ReedHudPalette::AccentGold, 1.f)
    , MenuAccentNormalBrush(ReedHudPalette::MenuAccentNormalFill, 7.f, ReedHudPalette::MenuAccentRim, 1.f)
    , MenuAccentHoveredBrush(ReedHudPalette::MenuAccentHoveredFill, 7.f, ReedHudPalette::AccentGold, 1.2f)
    , MenuAccentPressedBrush(ReedHudPalette::MenuAccentPressedFill, 7.f, ReedHudPalette::AccentGold, 1.2f)
    , SheenBrush(ReedHudPalette::TopSheen, 1.f)
    , DividerBrush(ReedHudPalette::Divider, 0.5f)
    , BasketEmptyBrush(ReedHudPalette::TrackFill, 2.f, ReedHudPalette::MutedSlate, 1.f)
    , BasketCurrentBrush(ReedHudPalette::TraitPillFill, 2.f, ReedHudPalette::AccentGold, 1.5f)
    , BasketDoneBrush(ReedHudPalette::StatLift, 2.f)
    , KeycapBrush(ReedHudPalette::KeycapFill, 4.f, ReedHudPalette::KeycapRim, 1.f)
    , TraitPillBrush(ReedHudPalette::TraitPillFill, 6.f, ReedHudPalette::TraitPillRim, 1.f)
    , CurrentSensePillBrush(ReedHudPalette::CurrentSenseFill, 6.f, ReedHudPalette::CurrentSenseRim, 1.f)
    , QuirkPillBrush(ReedHudPalette::QuirkNormalFill, 8.f, ReedHudPalette::QuirkNormalRim, 1.f)
    , QuirkPillActiveBrush(ReedHudPalette::QuirkActiveFill, 8.f, ReedHudPalette::QuirkActiveRim, 1.f)
    , StatTrackBrush(ReedHudPalette::TrackFill, 4.f, ReedHudPalette::TrackRim, 1.f)
    , StatFillBrush(FLinearColor::White, 3.f)
    , VigorOrbBezelBrush(ReedHudPalette::OrbEmptyFill, 9.f, ReedHudPalette::OrbBezelDim, 1.f)
    , VigorOrbBezelFullBrush(FLinearColor(0.14f, 0.24f, 0.34f, 0.65f), 9.f, ReedHudPalette::OrbBezelFull, 1.2f)
    , VigorOrbFillBrush(FLinearColor::White, 7.f)
    , VigorOrbGlintBrush(FLinearColor(1.0f, 1.0f, 1.0f, 0.72f), 2.f)
    , SpeedTrackBrush(ReedHudPalette::TrackFill, 3.f, ReedHudPalette::TrackRim, 1.f)
    , SpeedFillBrush(FLinearColor::White, 2.f)
{
    MenuButtonStyle
        .SetNormal(MenuButtonNormalBrush)
        .SetHovered(MenuButtonHoveredBrush)
        .SetPressed(MenuButtonPressedBrush)
        .SetNormalPadding(FMargin(12.f, 7.f))
        .SetPressedPadding(FMargin(12.f, 8.f, 12.f, 6.f));

    MenuButtonAccentStyle
        .SetNormal(MenuAccentNormalBrush)
        .SetHovered(MenuAccentHoveredBrush)
        .SetPressed(MenuAccentPressedBrush)
        .SetNormalPadding(FMargin(12.f, 7.f))
        .SetPressedPadding(FMargin(12.f, 8.f, 12.f, 6.f));

    MenuSmallButtonStyle
        .SetNormal(MenuButtonNormalBrush)
        .SetHovered(MenuButtonHoveredBrush)
        .SetPressed(MenuButtonPressedBrush)
        .SetNormalPadding(FMargin(8.f, 4.f))
        .SetPressedPadding(FMargin(8.f, 5.f, 8.f, 3.f));
}

void SReedControlsOverlay::Construct(const FArguments& InArgs)
{
    CachedState.PlayerSlot = InArgs._PlayerSlot;
    CachedState.bUseSplitScreenKeys = InArgs._bUseSplitScreenKeys;

    ChildSlot
    [
        SNew(SOverlay)
        .Visibility(EVisibility::SelfHitTestInvisible)

        // 1. Top-Left: compact controls chrome
        + SOverlay::Slot()
        .HAlign(HAlign_Left)
        .VAlign(VAlign_Top)
        .Padding(14.f)
        [
            SAssignNew(ControlsChromeWidget, SBox)
            .Visibility(EVisibility::HitTestInvisible)
            [
                BuildControlsChrome()
            ]
        ]

        // 2. Top-Right: WoW-style activity tracker
        + SOverlay::Slot()
        .HAlign(HAlign_Right)
        .VAlign(VAlign_Top)
        .Padding(14.f)
        [
            SAssignNew(TrackerChromeWidget, SBox)
            .Visibility(EVisibility::HitTestInvisible)
            [
                BuildTrackerChrome()
            ]
        ]

        // 3. Left / Center-Left: Tab-toggled Character & Wyrm Pane
        + SOverlay::Slot()
        .HAlign(HAlign_Left)
        .VAlign(VAlign_Center)
        .Padding(FMargin(14.f, 24.f, 0.f, 0.f))
        [
            SAssignNew(CharacterPaneWidget, SBox)
            .Visibility(EVisibility::Collapsed)
            [
                BuildCharacterPane()
            ]
        ]

        // 4. Bottom-Center: Mounted flight bar
        + SOverlay::Slot()
        .HAlign(HAlign_Center)
        .VAlign(VAlign_Bottom)
        .Padding(FMargin(0.f, 0.f, 0.f, 22.f))
        [
            SAssignNew(FlightBarWidget, SBox)
            .Visibility(EVisibility::Collapsed)
            [
                BuildFlightBar()
            ]
        ]

        // 5. Centered WoW-style Esc Game Menu with frosted glass & scrim
        + SOverlay::Slot()
        .HAlign(HAlign_Fill)
        .VAlign(VAlign_Fill)
        [
            SAssignNew(GameMenuScrimWidget, SBorder)
            .BorderImage(&MenuScrimBrush)
            .Padding(0.f)
            .HAlign(HAlign_Center)
            .VAlign(VAlign_Center)
            .Visibility(EVisibility::Collapsed)
            [
                BuildGameMenu()
            ]
        ]
    ];

    SetVisibility(EVisibility::SelfHitTestInvisible);
    UpdateHud(CachedState);
    UpdateGameMenu();
}

TSharedRef<SWidget> SReedControlsOverlay::MakeGlassCard(
    const TSharedRef<SWidget>& Content,
    const FSlateBrush* OuterBrush,
    const FSlateBrush* FallbackBrush,
    const FVector4& CornerRadius,
    float BlurStrength,
    const FMargin& InnerPadding,
    bool bInteractive) const
{
    const EVisibility ContainerVis = bInteractive ? EVisibility::SelfHitTestInvisible : EVisibility::HitTestInvisible;
    return SNew(SBackgroundBlur)
        .BlurStrength(BlurStrength)
        .bApplyAlphaToBlur(true)
        .CornerRadius(CornerRadius)
        .LowQualityFallbackBrush(FallbackBrush)
        .Padding(0.f)
        .Visibility(ContainerVis)
        [
            SNew(SBorder)
            .BorderImage(OuterBrush)
            .Padding(0.f)
            .Visibility(ContainerVis)
            [
                SNew(SOverlay)
                .Visibility(ContainerVis)
                + SOverlay::Slot()
                .Padding(InnerPadding)
                [
                    Content
                ]
                + SOverlay::Slot()
                .HAlign(HAlign_Fill)
                .VAlign(VAlign_Top)
                .Padding(FMargin(12.f, 1.f, 12.f, 0.f))
                [
                    SNew(SBox)
                    .HeightOverride(2.f)
                    .Visibility(EVisibility::HitTestInvisible)
                    [
                        SNew(SBorder)
                        .BorderImage(&SheenBrush)
                        .Padding(0.f)
                        .Visibility(EVisibility::HitTestInvisible)
                    ]
                ]
            ]
        ];
}

TSharedRef<SWidget> SReedControlsOverlay::MakeKeycapPill(
    const FString& Label,
    TSharedPtr<STextBlock>* OutText) const
{
    TSharedPtr<STextBlock> LabelBlock;
    TSharedRef<SWidget> Pill = SNew(SBorder)
        .BorderImage(&KeycapBrush)
        .Padding(FMargin(5.f, 1.5f))
        .Visibility(EVisibility::HitTestInvisible)
        [
            SAssignNew(LabelBlock, STextBlock)
            .Text(FText::FromString(Label))
            .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 8))
            .ColorAndOpacity(ReedHudPalette::CreamText)
        ];

    if (OutText)
    {
        *OutText = LabelBlock;
    }
    return Pill;
}

TSharedRef<SWidget> SReedControlsOverlay::MakeStatRow(
    const FString& Label,
    int32 Index,
    const FLinearColor& FillColor)
{
    return SNew(SHorizontalBox)
        + SHorizontalBox::Slot()
        .AutoWidth()
        .VAlign(VAlign_Center)
        [
            SNew(SBox)
            .WidthOverride(56.f)
            [
                SNew(STextBlock)
                .Text(FText::FromString(Label))
                .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 9))
                .ColorAndOpacity(ReedHudPalette::MutedSlate)
            ]
        ]
        + SHorizontalBox::Slot()
        .FillWidth(1.f)
        .VAlign(VAlign_Center)
        .Padding(FMargin(6.f, 0.f, 8.f, 0.f))
        [
            SNew(SBox)
            .WidthOverride(StatBarTrackWidth)
            .HeightOverride(8.f)
            [
                SNew(SBorder)
                .BorderImage(&StatTrackBrush)
                .Padding(1.f)
                .HAlign(HAlign_Left)
                .VAlign(VAlign_Center)
                [
                    SAssignNew(StatFillBoxes[Index], SBox)
                    .WidthOverride(StatBarTrackWidth * 0.8f)
                    .HeightOverride(6.f)
                    [
                        SAssignNew(StatFillBorders[Index], SBorder)
                        .BorderImage(&StatFillBrush)
                        .BorderBackgroundColor(FillColor)
                        .Padding(0.f)
                    ]
                ]
            ]
        ]
        + SHorizontalBox::Slot()
        .AutoWidth()
        .VAlign(VAlign_Center)
        [
            SNew(SBox)
            .WidthOverride(22.f)
            [
                SAssignNew(StatValueTexts[Index], STextBlock)
                .Justification(ETextJustify::Right)
                .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 9))
                .ColorAndOpacity(ReedHudPalette::CreamText)
            ]
        ];
}

TSharedRef<SWidget> SReedControlsOverlay::BuildControlsChrome()
{
    TSharedRef<SWidget> Content = SNew(SVerticalBox)
        + SVerticalBox::Slot()
        .AutoHeight()
        .Padding(FMargin(0.f, 0.f, 0.f, 4.f))
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot()
            .AutoWidth()
            .VAlign(VAlign_Center)
            [
                SAssignNew(TitleText, STextBlock)
                .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 10))
                .ColorAndOpacity(ReedHudPalette::AccentGold)
            ]
            + SHorizontalBox::Slot()
            .AutoWidth()
            .VAlign(VAlign_Center)
            .Padding(FMargin(10.f, 0.f, 0.f, 0.f))
            [
                SAssignNew(ControlsHintText, STextBlock)
                .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 8))
                .ColorAndOpacity(ReedHudPalette::MutedSlate)
            ]
        ]
        + SVerticalBox::Slot()
        .AutoHeight()
        [
            SAssignNew(ControlLineTexts[0], STextBlock)
            .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 9))
            .ColorAndOpacity(ReedHudPalette::CreamText)
        ]
        + SVerticalBox::Slot()
        .AutoHeight()
        .Padding(FMargin(0.f, 1.f, 0.f, 0.f))
        [
            SAssignNew(ControlLineTexts[1], STextBlock)
            .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 9))
            .ColorAndOpacity(ReedHudPalette::CreamText)
        ]
        + SVerticalBox::Slot()
        .AutoHeight()
        .Padding(FMargin(0.f, 1.f, 0.f, 0.f))
        [
            SAssignNew(ControlLineTexts[2], STextBlock)
            .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 9))
            .ColorAndOpacity(ReedHudPalette::MutedSlate)
        ];

    return MakeGlassCard(
        Content,
        &GlassCardBrush,
        &GlassCardFallbackBrush,
        FVector4(10.f, 10.f, 10.f, 10.f),
        6.f,
        FMargin(12.f, 9.f));
}

TSharedRef<SWidget> SReedControlsOverlay::BuildTrackerChrome()
{
    TSharedRef<SVerticalBox> ListBox = SNew(SVerticalBox)
        + SVerticalBox::Slot()
        .AutoHeight()
        .Padding(FMargin(0.f, 0.f, 0.f, 4.f))
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot()
            .FillWidth(1.f)
            .VAlign(VAlign_Center)
            [
                SNew(STextBlock)
                .Text(FText::FromString(TEXT("REEDWAKE")))
                .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 10))
                .ColorAndOpacity(ReedHudPalette::AccentGold)
            ]
            + SHorizontalBox::Slot()
            .AutoWidth()
            .VAlign(VAlign_Center)
            [
                SAssignNew(TrackerCountText, STextBlock)
                .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 9))
                .ColorAndOpacity(ReedHudPalette::MutedSlate)
            ]
        ]
        + SVerticalBox::Slot()
        .AutoHeight()
        .Padding(FMargin(0.f, 0.f, 0.f, 5.f))
        [
            SNew(SBox)
            .HeightOverride(1.f)
            [
                SNew(SBorder)
                .BorderImage(&DividerBrush)
                .Padding(0.f)
            ]
        ];

    for (int32 i = 0; i < NumTrackerItems; ++i)
    {
        ListBox->AddSlot()
        .AutoHeight()
        .Padding(FMargin(0.f, i == 0 ? 0.f : 2.f, 0.f, 0.f))
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot()
            .AutoWidth()
            .VAlign(VAlign_Center)
            .Padding(FMargin(0.f, 0.f, 6.f, 0.f))
            [
                SAssignNew(TrackerGlyphTexts[i], STextBlock)
                .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 9))
                .ColorAndOpacity(ReedHudPalette::MutedSlate)
            ]
            + SHorizontalBox::Slot()
            .FillWidth(1.f)
            .VAlign(VAlign_Center)
            [
                SAssignNew(TrackerLabelTexts[i], STextBlock)
                .Text(FText::FromString(ReedHudPalette::TrackerLabels[i]))
                .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 9))
                .ColorAndOpacity(ReedHudPalette::MutedSlate)
            ]
        ];
    }

    ListBox->AddSlot()
    .AutoHeight()
    .Padding(0.f, 9.f, 0.f, 0.f)
    [
        BuildBasketTimeline()
    ];

    TSharedRef<SWidget> Content = SNew(SBox)
        .MinDesiredWidth(232.f)
        [
            ListBox
        ];

    return MakeGlassCard(
        Content,
        &GlassCardBrush,
        &GlassCardFallbackBrush,
        FVector4(10.f, 10.f, 10.f, 10.f),
        6.f,
        FMargin(12.f, 9.f));
}

TSharedRef<SWidget> SReedControlsOverlay::BuildBasketTimeline()
{
    static const TCHAR* Steps[NumBasketSteps] = {
        TEXT("Gather a floating river reed"),
        TEXT("Weave at the blue pennant"),
        TEXT("Toss the ball into the basket")
    };
    TSharedRef<SVerticalBox> Timeline = SNew(SVerticalBox)
        + SVerticalBox::Slot()
        .AutoHeight()
        .Padding(0.f, 0.f, 0.f, 4.f)
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot()
            .FillWidth(1.f)
            .HAlign(HAlign_Left)
            .VAlign(VAlign_Center)
            [
                SNew(STextBlock)
                .Text(FText::FromString(TEXT("THE FIRST BASKET")))
                .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 10))
                .ColorAndOpacity(ReedHudPalette::AccentGold)
            ]
            + SHorizontalBox::Slot()
            .AutoWidth()
            .VAlign(VAlign_Center)
            .Padding(6.f, 0.f)
            [
                SAssignNew(SaveBadge, SBorder)
                .BorderImage(&KeycapBrush)
                .Padding(5.f, 1.f)
                [
                    SAssignNew(SaveBadgeText, STextBlock)
                    .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 8))
                    .ColorAndOpacity(ReedHudPalette::CreamText)
                ]
            ]
            + SHorizontalBox::Slot()
            .AutoWidth()
            .VAlign(VAlign_Center)
            [
                SAssignNew(BasketCountText, STextBlock)
                .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 9))
            ]
        ];

    for (int32 i = 0; i < NumBasketSteps; ++i)
    {
        if (i > 0)
        {
            Timeline->AddSlot()
            .AutoHeight()
            .HAlign(HAlign_Left)
            .Padding(6.5f, 0.f, 0.f, 0.f)
            [
                SNew(SBox).WidthOverride(1.f).HeightOverride(6.f)
                [
                    SNew(SBorder).BorderImage(&SheenBrush).Padding(0.f)
                ]
            ];
        }
        Timeline->AddSlot()
        .AutoHeight()
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot()
            .AutoWidth()
            .VAlign(VAlign_Center)
            [
                SNew(SBox).WidthOverride(14.f).HeightOverride(14.f)
                [
                    SAssignNew(BasketBoxes[i], SBorder)
                    .Padding(0.f)
                    .HAlign(HAlign_Center)
                    .VAlign(VAlign_Center)
                    [
                        SAssignNew(BasketChecks[i], STextBlock)
                        .Text(FText::FromString(TEXT("\u2713")))
                        .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 9))
                        .ColorAndOpacity(FLinearColor(0.02f, 0.06f, 0.06f))
                    ]
                ]
            ]
            + SHorizontalBox::Slot()
            .FillWidth(1.f)
            .VAlign(VAlign_Center)
            .Padding(7.f, 0.f)
            [
                SAssignNew(BasketLabels[i], STextBlock)
                .Text(FText::FromString(Steps[i]))
                .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 9))
            ]
            + SHorizontalBox::Slot()
            .AutoWidth()
            .VAlign(VAlign_Center)
            [
                MakeKeycapPill(TEXT(""), &BasketKeys[i])
            ]
        ];
    }
    return Timeline;
}

TSharedRef<SWidget> SReedControlsOverlay::BuildCharacterPane()
{
    TSharedRef<SWidget> Content = SNew(SBox)
        .WidthOverride(302.f)
        [
            SNew(SVerticalBox)

            // Header: rider + companion + Current Sense badge
            + SVerticalBox::Slot()
            .AutoHeight()
            .Padding(FMargin(0.f, 0.f, 0.f, 6.f))
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot()
                .FillWidth(1.f)
                .VAlign(VAlign_Center)
                [
                    SAssignNew(PaneRiderText, STextBlock)
                    .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 11))
                    .ColorAndOpacity(ReedHudPalette::CreamText)
                ]
                + SHorizontalBox::Slot()
                .AutoWidth()
                .VAlign(VAlign_Center)
                [
                    SAssignNew(CurrentSenseBadge, SBorder)
                    .BorderImage(&CurrentSensePillBrush)
                    .Padding(FMargin(6.f, 2.f))
                    .Visibility(EVisibility::Collapsed)
                    [
                        SNew(STextBlock)
                        .Text(FText::FromString(TEXT("Current Sense")))
                        .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 8))
                        .ColorAndOpacity(ReedHudPalette::TailwindGlow)
                    ]
                ]
            ]

            // Hairline divider
            + SVerticalBox::Slot()
            .AutoHeight()
            .Padding(FMargin(0.f, 0.f, 0.f, 8.f))
            [
                SNew(SBox)
                .HeightOverride(1.f)
                [
                    SNew(SBorder)
                    .BorderImage(&DividerBrush)
                    .Padding(0.f)
                ]
            ]

            // Wyrm name + Trait pill
            + SVerticalBox::Slot()
            .AutoHeight()
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot()
                .FillWidth(1.f)
                .VAlign(VAlign_Center)
                [
                    SAssignNew(WyrmNameText, STextBlock)
                    .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 13))
                    .ColorAndOpacity(ReedHudPalette::CreamText)
                ]
                + SHorizontalBox::Slot()
                .AutoWidth()
                .VAlign(VAlign_Center)
                [
                    SAssignNew(TraitPillWidget, SBorder)
                    .BorderImage(&TraitPillBrush)
                    .Padding(FMargin(7.f, 2.f))
                    [
                        SAssignNew(TraitNameText, STextBlock)
                        .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 8))
                        .ColorAndOpacity(ReedHudPalette::AccentGold)
                    ]
                ]
            ]

            // 1-line trait description
            + SVerticalBox::Slot()
            .AutoHeight()
            .Padding(FMargin(0.f, 3.f, 0.f, 10.f))
            [
                SAssignNew(TraitDescText, STextBlock)
                .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 9))
                .ColorAndOpacity(ReedHudPalette::MutedSlate)
                .AutoWrapText(true)
            ]

            // 4 glass stat meters
            + SVerticalBox::Slot()
            .AutoHeight()
            .Padding(FMargin(0.f, 0.f, 0.f, 4.f))
            [
                MakeStatRow(TEXT("Speed"), 0, ReedHudPalette::StatSpeed)
            ]
            + SVerticalBox::Slot()
            .AutoHeight()
            .Padding(FMargin(0.f, 0.f, 0.f, 4.f))
            [
                MakeStatRow(TEXT("Lift"), 1, ReedHudPalette::StatLift)
            ]
            + SVerticalBox::Slot()
            .AutoHeight()
            .Padding(FMargin(0.f, 0.f, 0.f, 4.f))
            [
                MakeStatRow(TEXT("Agility"), 2, ReedHudPalette::StatAgility)
            ]
            + SVerticalBox::Slot()
            .AutoHeight()
            .Padding(FMargin(0.f, 0.f, 0.f, 10.f))
            [
                MakeStatRow(TEXT("Vigor"), 3, ReedHudPalette::StatVigor)
            ]

            // Hairline divider
            + SVerticalBox::Slot()
            .AutoHeight()
            .Padding(FMargin(0.f, 0.f, 0.f, 8.f))
            [
                SNew(SBox)
                .HeightOverride(1.f)
                [
                    SNew(SBorder)
                    .BorderImage(&DividerBrush)
                    .Padding(0.f)
                ]
            ]

            // Abilities
            + SVerticalBox::Slot()
            .AutoHeight()
            .Padding(FMargin(0.f, 0.f, 0.f, 5.f))
            [
                SNew(STextBlock)
                .Text(FText::FromString(TEXT("FLIGHT ABILITIES")))
                .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 8))
                .ColorAndOpacity(ReedHudPalette::MutedSlate)
            ]
            + SVerticalBox::Slot()
            .AutoHeight()
            .Padding(FMargin(0.f, 0.f, 0.f, 4.f))
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FMargin(0.f, 0.f, 6.f, 0.f))
                [
                    MakeKeycapPill(TEXT("Space"), &AbilityKeyWingbeatText)
                ]
                + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
                [
                    SNew(STextBlock)
                    .Text(FText::FromString(TEXT("Wingbeat")))
                    .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 9))
                    .ColorAndOpacity(ReedHudPalette::CreamText)
                ]
            ]
            + SVerticalBox::Slot()
            .AutoHeight()
            .Padding(FMargin(0.f, 0.f, 0.f, 4.f))
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FMargin(0.f, 0.f, 6.f, 0.f))
                [
                    MakeKeycapPill(TEXT("Shift / RMB"), &AbilityKeySurgeText)
                ]
                + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
                [
                    SNew(STextBlock)
                    .Text(FText::FromString(TEXT("Gust Surge")))
                    .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 9))
                    .ColorAndOpacity(ReedHudPalette::CreamText)
                ]
            ]
            + SVerticalBox::Slot()
            .AutoHeight()
            .Padding(FMargin(0.f, 0.f, 0.f, 10.f))
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FMargin(0.f, 0.f, 6.f, 0.f))
                [
                    MakeKeycapPill(TEXT("E / X"), &AbilityKeyMountText)
                ]
                + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
                [
                    SNew(STextBlock)
                    .Text(FText::FromString(TEXT("Mount / Dismount")))
                    .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 9))
                    .ColorAndOpacity(ReedHudPalette::CreamText)
                ]
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FMargin(8.f, 0.f, 6.f, 0.f))
                [
                    MakeKeycapPill(TEXT("H"), &AbilityKeyHornText)
                ]
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                [
                    SNew(STextBlock)
                    .Text(FText::FromString(TEXT("Call wyrm")))
                    .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 9))
                    .ColorAndOpacity(ReedHudPalette::CreamText)
                ]
            ]

            // Quirk pill
            + SVerticalBox::Slot()
            .AutoHeight()
            .Padding(FMargin(0.f, 0.f, 0.f, 8.f))
            [
                SAssignNew(QuirkPillBorder, SBorder)
                .BorderImage(&QuirkPillBrush)
                .Padding(FMargin(10.f, 7.f))
                [
                    SNew(SVerticalBox)
                    + SVerticalBox::Slot()
                    .AutoHeight()
                    [
                        SNew(SHorizontalBox)
                        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FMargin(0.f, 0.f, 6.f, 0.f))
                        [
                            SAssignNew(QuirkHeaderText, STextBlock)
                            .Text(FText::FromString(TEXT("QUIRK")))
                            .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 8))
                            .ColorAndOpacity(ReedHudPalette::AccentGold)
                        ]
                        + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
                        [
                            SAssignNew(QuirkNameText, STextBlock)
                            .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 10))
                            .ColorAndOpacity(ReedHudPalette::CreamText)
                        ]
                        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                        [
                            SAssignNew(QuirkActiveBadge, STextBlock)
                            .Text(FText::FromString(TEXT("ACTIVE")))
                            .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 8))
                            .ColorAndOpacity(ReedHudPalette::TailwindGlow)
                            .Visibility(EVisibility::Collapsed)
                        ]
                    ]
                    + SVerticalBox::Slot()
                    .AutoHeight()
                    .Padding(FMargin(0.f, 2.f, 0.f, 0.f))
                    [
                        SAssignNew(QuirkDescText, STextBlock)
                        .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 9))
                        .ColorAndOpacity(ReedHudPalette::MutedSlate)
                        .AutoWrapText(true)
                    ]
                ]
            ]

            // Footer hint
            + SVerticalBox::Slot()
            .AutoHeight()
            .HAlign(HAlign_Right)
            [
                SAssignNew(PaneFooterHintText, STextBlock)
                .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 8))
                .ColorAndOpacity(ReedHudPalette::MutedSlate)
            ]
        ];

    return MakeGlassCard(
        Content,
        &GlassCardBrush,
        &GlassCardFallbackBrush,
        FVector4(10.f, 10.f, 10.f, 10.f),
        6.f,
        FMargin(14.f, 12.f));
}

TSharedRef<SWidget> SReedControlsOverlay::BuildFlightBar()
{
    TSharedRef<SHorizontalBox> OrbsBox = SNew(SHorizontalBox);
    for (int32 i = 0; i < NumVigorOrbs; ++i)
    {
        OrbsBox->AddSlot()
        .AutoWidth()
        .VAlign(VAlign_Center)
        .Padding(FMargin(i == 0 ? 0.f : 5.f, 0.f, 0.f, 0.f))
        [
            SNew(SBox)
            .WidthOverride(18.f)
            .HeightOverride(18.f)
            [
                SAssignNew(VigorOrbBezels[i], SBorder)
                .BorderImage(&VigorOrbBezelBrush)
                .Padding(2.f)
                [
                    SNew(SOverlay)
                    + SOverlay::Slot()
                    .HAlign(HAlign_Center)
                    .VAlign(VAlign_Center)
                    [
                        SAssignNew(VigorOrbFillBoxes[i], SBox)
                        .WidthOverride(14.f)
                        .HeightOverride(14.f)
                        [
                            SAssignNew(VigorOrbFills[i], SBorder)
                            .BorderImage(&VigorOrbFillBrush)
                            .BorderBackgroundColor(ReedHudPalette::OrbEmptyFill)
                            .Padding(0.f)
                        ]
                    ]
                    + SOverlay::Slot()
                    .HAlign(HAlign_Left)
                    .VAlign(VAlign_Top)
                    .Padding(FMargin(2.5f, 2.f, 0.f, 0.f))
                    [
                        SNew(SBox)
                        .WidthOverride(4.f)
                        .HeightOverride(4.f)
                        [
                            SAssignNew(VigorOrbGlints[i], SBorder)
                            .BorderImage(&VigorOrbGlintBrush)
                            .Padding(0.f)
                        ]
                    ]
                ]
            ]
        ];
    }

    TSharedRef<SWidget> Content = SNew(SHorizontalBox)
        // 3 Luminous Glass Vigor Orbs
        + SHorizontalBox::Slot()
        .AutoWidth()
        .VAlign(VAlign_Center)
        [
            OrbsBox
        ]

        // Vertical hairline divider
        + SHorizontalBox::Slot()
        .AutoWidth()
        .VAlign(VAlign_Center)
        .Padding(FMargin(12.f, 0.f))
        [
            SNew(SBox)
            .WidthOverride(1.f)
            .HeightOverride(22.f)
            [
                SNew(SBorder)
                .BorderImage(&DividerBrush)
                .Padding(0.f)
            ]
        ]

        // Slim Airspeed / Tailwind gauge
        + SHorizontalBox::Slot()
        .AutoWidth()
        .VAlign(VAlign_Center)
        [
            SNew(SVerticalBox)
            + SVerticalBox::Slot()
            .AutoHeight()
            .Padding(FMargin(0.f, 0.f, 0.f, 3.f))
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot()
                .AutoWidth()
                .VAlign(VAlign_Center)
                [
                    SNew(STextBlock)
                    .Text(FText::FromString(TEXT("AIRSPEED")))
                    .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 8))
                    .ColorAndOpacity(ReedHudPalette::MutedSlate)
                ]
                + SHorizontalBox::Slot()
                .AutoWidth()
                .VAlign(VAlign_Center)
                .Padding(FMargin(6.f, 0.f, 0.f, 0.f))
                [
                    SAssignNew(SpeedValueText, STextBlock)
                    .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 8))
                    .ColorAndOpacity(ReedHudPalette::CreamText)
                ]
                + SHorizontalBox::Slot()
                .FillWidth(1.f)
                [
                    SNew(SBox)
                ]
                + SHorizontalBox::Slot()
                .AutoWidth()
                .VAlign(VAlign_Center)
                [
                    SAssignNew(TailwindBadge, STextBlock)
                    .Text(FText::FromString(TEXT("TAILWIND")))
                    .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 8))
                    .ColorAndOpacity(ReedHudPalette::TailwindGlow)
                    .Visibility(EVisibility::Collapsed)
                ]
            ]
            + SVerticalBox::Slot()
            .AutoHeight()
            [
                SNew(SBox)
                .WidthOverride(160.f)
                .HeightOverride(6.f)
                [
                    SNew(SBorder)
                    .BorderImage(&SpeedTrackBrush)
                    .Padding(1.f)
                    .HAlign(HAlign_Left)
                    .VAlign(VAlign_Center)
                    [
                        SAssignNew(SpeedFillBox, SBox)
                        .WidthOverride(40.f)
                        .HeightOverride(4.f)
                        [
                            SAssignNew(SpeedFillBorder, SBorder)
                            .BorderImage(&SpeedFillBrush)
                            .BorderBackgroundColor(ReedHudPalette::SpeedNormalFill)
                            .Padding(0.f)
                        ]
                    ]
                ]
            ]
        ]

        // Vertical hairline divider
        + SHorizontalBox::Slot()
        .AutoWidth()
        .VAlign(VAlign_Center)
        .Padding(FMargin(12.f, 0.f))
        [
            SNew(SBox)
            .WidthOverride(1.f)
            .HeightOverride(22.f)
            [
                SNew(SBorder)
                .BorderImage(&DividerBrush)
                .Padding(0.f)
            ]
        ]

        // Compact ability keycaps line
        + SHorizontalBox::Slot()
        .AutoWidth()
        .VAlign(VAlign_Center)
        [
            SAssignNew(FlightKeycapsText, STextBlock)
            .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 9))
            .ColorAndOpacity(ReedHudPalette::CreamText)
        ];

    return MakeGlassCard(
        Content,
        &FlightBarBrush,
        &FlightBarFallbackBrush,
        FVector4(12.f, 12.f, 12.f, 12.f),
        6.f,
        FMargin(14.f, 9.f));
}

void SReedControlsOverlay::SetPlayerSlot(int32 InPlayerSlot, bool bUseSplitScreenKeys)
{
    CachedState.PlayerSlot = InPlayerSlot;
    CachedState.bUseSplitScreenKeys = bUseSplitScreenKeys;
    UpdateControlsChrome();
    UpdateCharacterPane();
    UpdateFlightBar();
    UpdateGameMenu();
}

void SReedControlsOverlay::UpdateHud(const FReedHudState& State)
{
    CachedState = State;
    UpdateControlsChrome();
    UpdateTrackerChrome();
    UpdateCharacterPane();
    UpdateFlightBar();
}

void SReedControlsOverlay::SetMenuCallbacks(const FReedMenuCallbacks& InCallbacks)
{
    MenuCallbacks = InCallbacks;
}

void SReedControlsOverlay::SetMenuOptions(const FReedMenuOptions& InOptions)
{
    CachedMenuOptions = InOptions;
    UpdateGameMenu();
}

void SReedControlsOverlay::SetGameMenuVisible(bool bVisible)
{
    bGameMenuVisible = bVisible;
    if (bGameMenuVisible)
    {
        SetMenuPage(EMenuPage::Main);
        UpdateGameMenu();
    }
    if (GameMenuScrimWidget.IsValid())
    {
        GameMenuScrimWidget->SetVisibility(bGameMenuVisible ? EVisibility::Visible : EVisibility::Collapsed);
    }
}

void SReedControlsOverlay::SetMenuPage(EMenuPage Page)
{
    MenuPage = Page;
    if (GameMenuSwitcher.IsValid())
    {
        GameMenuSwitcher->SetActiveWidgetIndex(static_cast<int32>(Page));
    }
}

TSharedRef<SWidget> SReedControlsOverlay::MakeMenuButton(
    const FString& Label,
    const FButtonStyle* Style,
    TFunction<void()> OnClicked,
    TSharedPtr<STextBlock>* OutLabel)
{
    TSharedPtr<STextBlock> LabelWidget;
    TSharedRef<SWidget> Button = SNew(SButton)
        .ButtonStyle(Style)
        .IsFocusable(false)
        .HAlign(HAlign_Center)
        .VAlign(VAlign_Center)
        .OnClicked_Lambda([OnClicked]()
        {
            if (OnClicked) OnClicked();
            return FReply::Handled();
        })
        [
            SAssignNew(LabelWidget, STextBlock)
            .Text(FText::FromString(Label))
            .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 10))
            .ColorAndOpacity(ReedHudPalette::CreamText)
        ];
    if (OutLabel)
    {
        *OutLabel = LabelWidget;
    }
    return Button;
}

TSharedRef<SWidget> SReedControlsOverlay::BuildGameMenu()
{
    TSharedRef<SWidget> Content = SNew(SBox)
        .WidthOverride(320.f)
        [
            SAssignNew(GameMenuSwitcher, SWidgetSwitcher)
            .WidgetIndex(0)
            + SWidgetSwitcher::Slot()
            [
                BuildGameMenuMainPage()
            ]
            + SWidgetSwitcher::Slot()
            [
                BuildGameMenuOptionsPage()
            ]
            + SWidgetSwitcher::Slot()
            [
                BuildGameMenuControlsPage()
            ]
        ];

    return MakeGlassCard(
        Content,
        &MenuCardBrush,
        &MenuCardFallbackBrush,
        FVector4(12.f, 12.f, 12.f, 12.f),
        8.f,
        FMargin(18.f, 16.f),
        true);
}

TSharedRef<SWidget> SReedControlsOverlay::BuildGameMenuMainPage()
{
    return SNew(SVerticalBox)
        + SVerticalBox::Slot()
        .AutoHeight()
        .HAlign(HAlign_Center)
        .Padding(FMargin(0.f, 0.f, 0.f, 6.f))
        [
            SNew(STextBlock)
            .Text(FText::FromString(TEXT("GAME MENU")))
            .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 11))
            .ColorAndOpacity(ReedHudPalette::AccentGold)
        ]
        + SVerticalBox::Slot()
        .AutoHeight()
        .Padding(FMargin(0.f, 0.f, 0.f, 12.f))
        [
            SNew(SBox).HeightOverride(1.f)
            [
                SNew(SBorder).BorderImage(&DividerBrush).Padding(0.f)
            ]
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 0.f, 0.f, 6.f))
        [
            MakeMenuButton(TEXT("Resume"), &MenuButtonAccentStyle, [this]()
            {
                if (MenuCallbacks.OnResume) MenuCallbacks.OnResume();
            })
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 0.f, 0.f, 6.f))
        [
            MakeMenuButton(TEXT("Character & Wyrm (Tab)"), &MenuButtonStyle, [this]()
            {
                if (MenuCallbacks.OnOpenCharacterPane) MenuCallbacks.OnOpenCharacterPane();
            }, &MenuCharPaneLabel)
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 0.f, 0.f, 6.f))
        [
            MakeMenuButton(TEXT("Options"), &MenuButtonStyle, [this]()
            {
                SetMenuPage(EMenuPage::Options);
            })
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 0.f, 0.f, 6.f))
        [
            MakeMenuButton(TEXT("Controls"), &MenuButtonStyle, [this]()
            {
                SetMenuPage(EMenuPage::Controls);
            })
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 0.f, 0.f, 6.f))
        [
            MakeMenuButton(TEXT("Return to Clearing"), &MenuButtonStyle, [this]()
            {
                if (MenuCallbacks.OnReturnToClearing) MenuCallbacks.OnReturnToClearing();
            })
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 6.f, 0.f, 6.f))
        [
            SNew(SBox).HeightOverride(1.f)
            [
                SNew(SBorder).BorderImage(&DividerBrush).Padding(0.f)
            ]
        ]
        + SVerticalBox::Slot().AutoHeight()
        [
            MakeMenuButton(TEXT("Exit Game"), &MenuButtonStyle, [this]()
            {
                if (MenuCallbacks.OnExitGame) MenuCallbacks.OnExitGame();
            })
        ];
}

TSharedRef<SWidget> SReedControlsOverlay::BuildGameMenuOptionsPage()
{
    auto MakeOptionRow = [&](const FString& Label, const TSharedRef<SWidget>& Control) -> TSharedRef<SWidget>
    {
        return SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
            [
                SNew(STextBlock)
                .Text(FText::FromString(Label))
                .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 9))
                .ColorAndOpacity(ReedHudPalette::CreamText)
            ]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
            [
                Control
            ];
    };

    TSharedRef<SWidget> SensControl = SNew(SHorizontalBox)
        + SHorizontalBox::Slot().AutoWidth().Padding(FMargin(0.f, 0.f, 6.f, 0.f))
        [
            MakeMenuButton(TEXT("-"), &MenuSmallButtonStyle, [this]()
            {
                const float Next = FMath::Clamp(CachedMenuOptions.MouseSensitivity - 0.25f, 0.50f, 2.00f);
                CachedMenuOptions.MouseSensitivity = Next;
                UpdateGameMenu();
                if (MenuCallbacks.OnMouseSensitivityChanged) MenuCallbacks.OnMouseSensitivityChanged(Next);
            })
        ]
        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FMargin(4.f, 0.f))
        [
            SNew(SBox).WidthOverride(42.f)
            [
                SAssignNew(MenuSensitivityValueText, STextBlock)
                .Justification(ETextJustify::Center)
                .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 9))
                .ColorAndOpacity(ReedHudPalette::AccentGold)
            ]
        ]
        + SHorizontalBox::Slot().AutoWidth().Padding(FMargin(6.f, 0.f, 0.f, 0.f))
        [
            MakeMenuButton(TEXT("+"), &MenuSmallButtonStyle, [this]()
            {
                const float Next = FMath::Clamp(CachedMenuOptions.MouseSensitivity + 0.25f, 0.50f, 2.00f);
                CachedMenuOptions.MouseSensitivity = Next;
                UpdateGameMenu();
                if (MenuCallbacks.OnMouseSensitivityChanged) MenuCallbacks.OnMouseSensitivityChanged(Next);
            })
        ];

    return SNew(SVerticalBox)
        + SVerticalBox::Slot()
        .AutoHeight()
        .HAlign(HAlign_Center)
        .Padding(FMargin(0.f, 0.f, 0.f, 6.f))
        [
            SNew(STextBlock)
            .Text(FText::FromString(TEXT("OPTIONS")))
            .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 11))
            .ColorAndOpacity(ReedHudPalette::AccentGold)
        ]
        + SVerticalBox::Slot()
        .AutoHeight()
        .Padding(FMargin(0.f, 0.f, 0.f, 12.f))
        [
            SNew(SBox).HeightOverride(1.f)
            [
                SNew(SBorder).BorderImage(&DividerBrush).Padding(0.f)
            ]
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 0.f, 0.f, 8.f))
        [
            MakeOptionRow(TEXT("Mouse Sensitivity"), SensControl)
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 0.f, 0.f, 8.f))
        [
            MakeOptionRow(TEXT("Invert Look Y"),
                MakeMenuButton(TEXT("Off"), &MenuSmallButtonStyle, [this]()
                {
                    CachedMenuOptions.bInvertLookY = !CachedMenuOptions.bInvertLookY;
                    UpdateGameMenu();
                    if (MenuCallbacks.OnInvertLookYChanged) MenuCallbacks.OnInvertLookYChanged(CachedMenuOptions.bInvertLookY);
                }, &MenuInvertYValueText))
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 0.f, 0.f, 8.f))
        [
            MakeOptionRow(TEXT("HUD Overlay"),
                MakeMenuButton(TEXT("Shown"), &MenuSmallButtonStyle, [this]()
                {
                    CachedMenuOptions.bShowHudChrome = !CachedMenuOptions.bShowHudChrome;
                    UpdateGameMenu();
                    if (MenuCallbacks.OnToggleHudChrome) MenuCallbacks.OnToggleHudChrome();
                }, &MenuHudChromeValueText))
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 0.f, 0.f, 12.f))
        [
            MakeOptionRow(TEXT("Window Mode"),
                MakeMenuButton(TEXT("Windowed"), &MenuSmallButtonStyle, [this]()
                {
                    if (MenuCallbacks.OnToggleWindowMode) MenuCallbacks.OnToggleWindowMode();
                }, &MenuWindowModeValueText))
        ]
        + SVerticalBox::Slot().AutoHeight()
        [
            MakeMenuButton(TEXT("Back"), &MenuButtonAccentStyle, [this]()
            {
                SetMenuPage(EMenuPage::Main);
            })
        ];
}

TSharedRef<SWidget> SReedControlsOverlay::BuildGameMenuControlsPage()
{
    TSharedRef<SVerticalBox> Box = SNew(SVerticalBox)
        + SVerticalBox::Slot()
        .AutoHeight()
        .HAlign(HAlign_Center)
        .Padding(FMargin(0.f, 0.f, 0.f, 6.f))
        [
            SNew(STextBlock)
            .Text(FText::FromString(TEXT("CONTROLS")))
            .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 11))
            .ColorAndOpacity(ReedHudPalette::AccentGold)
        ]
        + SVerticalBox::Slot()
        .AutoHeight()
        .Padding(FMargin(0.f, 0.f, 0.f, 10.f))
        [
            SNew(SBox).HeightOverride(1.f)
            [
                SNew(SBorder).BorderImage(&DividerBrush).Padding(0.f)
            ]
        ];

    for (int32 i = 0; i < NumMenuControlsRows; ++i)
    {
        Box->AddSlot()
        .AutoHeight()
        .Padding(FMargin(0.f, 0.f, 0.f, 4.f))
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FMargin(0.f, 0.f, 8.f, 0.f))
            [
                SNew(SBox).WidthOverride(92.f)
                [
                    MakeKeycapPill(TEXT(""), &MenuControlsKeys[i])
                ]
            ]
            + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
            [
                SAssignNew(MenuControlsActions[i], STextBlock)
                .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 9))
                .ColorAndOpacity(ReedHudPalette::CreamText)
            ]
        ];
    }

    Box->AddSlot()
    .AutoHeight()
    .Padding(FMargin(0.f, 10.f, 0.f, 0.f))
    [
        MakeMenuButton(TEXT("Back"), &MenuButtonAccentStyle, [this]()
        {
            SetMenuPage(EMenuPage::Main);
        })
    ];
    return Box;
}

void SReedControlsOverlay::UpdateGameMenu()
{
    const bool bAltKeys = (CachedState.PlayerSlot == 2) && CachedState.bUseSplitScreenKeys;

    if (MenuCharPaneLabel.IsValid())
    {
        MenuCharPaneLabel->SetText(FText::FromString(
            bAltKeys ? TEXT("Character & Wyrm (Bksp)") : TEXT("Character & Wyrm (Tab)")));
    }
    if (MenuSensitivityValueText.IsValid())
    {
        MenuSensitivityValueText->SetText(FText::FromString(
            FString::Printf(TEXT("%.2fx"), CachedMenuOptions.MouseSensitivity)));
    }
    if (MenuInvertYValueText.IsValid())
    {
        MenuInvertYValueText->SetText(FText::FromString(CachedMenuOptions.bInvertLookY ? TEXT("On") : TEXT("Off")));
    }
    if (MenuHudChromeValueText.IsValid())
    {
        MenuHudChromeValueText->SetText(FText::FromString(CachedMenuOptions.bShowHudChrome ? TEXT("Shown") : TEXT("Hidden")));
    }
    if (MenuWindowModeValueText.IsValid())
    {
        MenuWindowModeValueText->SetText(FText::FromString(CachedMenuOptions.bFullscreen ? TEXT("Fullscreen") : TEXT("Windowed")));
    }

    const TCHAR* KeysStandard[NumMenuControlsRows] = {
        TEXT("WASD / Mouse / Wheel"),
        TEXT("Space"),
        TEXT("E"),
        TEXT("H / D-pad Up"),
        TEXT("X"),
        TEXT("LMB / RMB"),
        TEXT("LeftShift"),
        TEXT("Tab"),
        TEXT("F1"),
        TEXT("Esc")
    };
    const TCHAR* KeysSplitP2[NumMenuControlsRows] = {
        TEXT("IJKL / Arrows"),
        TEXT("RightShift"),
        TEXT("U"),
        TEXT("N / D-pad Up"),
        TEXT("M"),
        TEXT("O / P"),
        TEXT("RightCtrl"),
        TEXT("Backspace"),
        TEXT("F1"),
        TEXT("Esc")
    };
    const TCHAR* Actions[NumMenuControlsRows] = {
        bAltKeys ? TEXT("Move / Look") : TEXT("Move / Look / Zoom"),
        TEXT("Jump / Wingbeat"),
        TEXT("Interact (ball, mat, instrument, mount)"),
        TEXT("Call wyrm with horn (on foot)"),
        TEXT("Dismount wyrm"),
        TEXT("Throw / Kick / Play (Surge in flight)"),
        TEXT("Sprint (on foot) / Gust Surge"),
        TEXT("Character & Wyrm Pane"),
        TEXT("Toggle HUD cards"),
        TEXT("Close pane / Game Menu")
    };
    const TCHAR** Keys = bAltKeys ? KeysSplitP2 : KeysStandard;
    for (int32 i = 0; i < NumMenuControlsRows; ++i)
    {
        if (MenuControlsKeys[i].IsValid())
        {
            MenuControlsKeys[i]->SetText(FText::FromString(Keys[i]));
        }
        if (MenuControlsActions[i].IsValid())
        {
            MenuControlsActions[i]->SetText(FText::FromString(Actions[i]));
        }
    }
}

void SReedControlsOverlay::SetChromeVisible(bool bVisible)
{
    bChromeVisible = bVisible;
    const EVisibility Vis = bChromeVisible ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
    if (ControlsChromeWidget.IsValid())
    {
        ControlsChromeWidget->SetVisibility(Vis);
    }
    if (TrackerChromeWidget.IsValid())
    {
        TrackerChromeWidget->SetVisibility(Vis);
    }
}

void SReedControlsOverlay::SetCharacterPaneVisible(bool bVisible)
{
    bCharacterPaneVisible = bVisible;
    if (CharacterPaneWidget.IsValid())
    {
        CharacterPaneWidget->SetVisibility(
            bCharacterPaneVisible ? EVisibility::HitTestInvisible : EVisibility::Collapsed);
    }
}

void SReedControlsOverlay::SetFlightStatus(bool bMounted, float Vigor, bool bTailwind, bool bUseSplitScreenKeys)
{
    const bool bMountChanged = CachedState.bMounted != bMounted;
    CachedState.bMounted = bMounted;
    CachedState.Vigor = Vigor;
    CachedState.bTailwind = bTailwind;
    if (bMountChanged || CachedState.bUseSplitScreenKeys != bUseSplitScreenKeys)
    {
        CachedState.bUseSplitScreenKeys = bUseSplitScreenKeys;
        UpdateControlsChrome();
        UpdateCharacterPane();
    }
    UpdateFlightBar();
}

void SReedControlsOverlay::UpdateControlsChrome()
{
    const bool bPlayerTwo = CachedState.PlayerSlot == 2;
    const bool bAltKeys = bPlayerTwo && CachedState.bUseSplitScreenKeys;

    const FText InteractKey = FText::FromString(bAltKeys ? TEXT("U") : TEXT("E"));
    BasketKeys[0]->SetText(InteractKey);
    BasketKeys[1]->SetText(InteractKey);
    BasketKeys[2]->SetText(FText::FromString(bAltKeys ? TEXT("O") : TEXT("LMB")));

    if (TitleText.IsValid())
    {
        TitleText->SetText(FText::FromString(
            bPlayerTwo ? TEXT("Moss \u00b7 Player 2") : TEXT("Pip \u00b7 Player 1")));
    }
    if (ControlsHintText.IsValid())
    {
        ControlsHintText->SetText(FText::FromString(
            bAltKeys ? TEXT("Bksp Card \u00b7 Esc Menu \u00b7 F1 Hide") : TEXT("Tab Card \u00b7 Esc Menu \u00b7 F1 Hide")));
    }
    if (ControlLineTexts[0].IsValid())
    {
        ControlLineTexts[0]->SetText(FText::FromString(
            bAltKeys
                ? TEXT("IJKL Move \u00b7 Arrows Look \u00b7 RShift Jump")
                : TEXT("WASD Move \u00b7 Mouse Look \u00b7 Space Jump")));
    }
    if (ControlLineTexts[1].IsValid())
    {
        const TCHAR* Hands = bAltKeys
            ? TEXT("U Interact \u00b7 O Throw \u00b7 P Kick")
            : TEXT("E Interact \u00b7 LMB Throw \u00b7 RMB Kick");
        if (CachedState.Instrument == EReedHudInstrument::Drum)
        {
            Hands = bAltKeys
                ? TEXT("O Drum \u00b7 P Rim \u00b7 U Put down")
                : TEXT("LMB Drum \u00b7 RMB Rim \u00b7 E Put down");
        }
        else if (CachedState.Instrument == EReedHudInstrument::Flute)
        {
            Hands = bAltKeys
                ? TEXT("Hold O / P Flute \u00b7 Look up for higher")
                : TEXT("Hold LMB / RMB Flute \u00b7 Look up for higher");
        }
        ControlLineTexts[1]->SetText(FText::FromString(Hands));
    }
    if (ControlLineTexts[2].IsValid())
    {
        const TCHAR* OnFoot = bAltKeys
            ? TEXT("RCtrl Sprint \u00b7 N Call wyrm")
            : TEXT("Shift Sprint \u00b7 H Call wyrm \u00b7 Wheel Zoom");
        const TCHAR* Riding = bAltKeys
            ? TEXT("RCtrl Surge \u00b7 M Dismount")
            : TEXT("Shift Surge \u00b7 X Dismount \u00b7 Wheel Zoom");
        ControlLineTexts[2]->SetText(FText::FromString(CachedState.bMounted ? Riding : OnFoot));
    }
}

void SReedControlsOverlay::UpdateTrackerChrome()
{
    const TCHAR* Badge = TEXT("");
    switch (CachedState.SaveStatus)
    {
    case EReedSaveStatus::Connecting: Badge = TEXT("Save paused"); break;
    case EReedSaveStatus::Saving: Badge = TEXT("Saving"); break;
    case EReedSaveStatus::Offline: Badge = TEXT("Offline"); break;
    case EReedSaveStatus::Ready: break;
    }
    SaveBadge->SetVisibility(CachedState.SaveStatus == EReedSaveStatus::Ready
        ? EVisibility::Collapsed : EVisibility::HitTestInvisible);
    SaveBadgeText->SetText(FText::FromString(Badge));

    const int32 Steps = FMath::Clamp(CachedState.BasketSteps, 0, NumBasketSteps);
    BasketCountText->SetText(FText::FromString(FString::Printf(TEXT("%d/%d"), Steps, NumBasketSteps)));
    BasketCountText->SetColorAndOpacity(Steps == NumBasketSteps ? ReedHudPalette::StatLift : ReedHudPalette::MutedSlate);
    for (int32 i = 0; i < NumBasketSteps; ++i)
    {
        const bool bDone = i < Steps;
        const bool bCurrent = i == Steps;
        BasketBoxes[i]->SetBorderImage(bDone ? &BasketDoneBrush : bCurrent ? &BasketCurrentBrush : &BasketEmptyBrush);
        BasketChecks[i]->SetVisibility(bDone ? EVisibility::HitTestInvisible : EVisibility::Hidden);
        BasketLabels[i]->SetColorAndOpacity(bCurrent ? ReedHudPalette::AccentGold
            : bDone ? ReedHudPalette::StatLift : ReedHudPalette::MutedSlate);
    }

    const bool DoneFlags[NumTrackerItems] = {
        CachedState.bCompanionPlayed,
        CachedState.bPlacedMatOnClay,
        CachedState.bSensedCurrent,
        CachedState.bCaughtTailwind,
        CachedState.bRodeThermal
    };

    int32 Completed = 0;
    for (int32 i = 0; i < NumTrackerItems; ++i)
    {
        const bool bDone = DoneFlags[i];
        Completed += bDone ? 1 : 0;
        if (TrackerGlyphTexts[i].IsValid())
        {
            TrackerGlyphTexts[i]->SetText(FText::FromString(bDone ? TEXT("\u2713") : TEXT("\u25cb")));
            TrackerGlyphTexts[i]->SetColorAndOpacity(bDone ? ReedHudPalette::AccentGold : ReedHudPalette::MutedSlate);
        }
        if (TrackerLabelTexts[i].IsValid())
        {
            TrackerLabelTexts[i]->SetColorAndOpacity(
                bDone ? ReedHudPalette::AccentGold : ReedHudPalette::MutedSlate);
        }
    }

    if (TrackerCountText.IsValid())
    {
        TrackerCountText->SetText(FText::FromString(FString::Printf(TEXT("%d/%d"), Completed, NumTrackerItems)));
        TrackerCountText->SetColorAndOpacity(
            Completed == NumTrackerItems ? ReedHudPalette::AccentGold : ReedHudPalette::MutedSlate);
    }
}

void SReedControlsOverlay::UpdateCharacterPane()
{
    const bool bPlayerTwo = CachedState.PlayerSlot == 2;
    const bool bAltKeys = bPlayerTwo && CachedState.bUseSplitScreenKeys;

    if (PaneRiderText.IsValid())
    {
        PaneRiderText->SetText(FText::FromString(
            bPlayerTwo ? TEXT("Moss's Partner \u00b7 p2") : TEXT("Pip's Partner \u00b7 p1")));
    }
    if (CurrentSenseBadge.IsValid())
    {
        CurrentSenseBadge->SetVisibility(
            CachedState.bSensedCurrent ? EVisibility::HitTestInvisible : EVisibility::Collapsed);
    }

    const bool bHasWyrm = CachedState.bHasWyrmInfo;
    if (WyrmNameText.IsValid())
    {
        WyrmNameText->SetText(FText::FromString(
            bHasWyrm && !CachedState.WyrmName.IsEmpty() ? CachedState.WyrmName : TEXT("Sky Companion")));
        WyrmNameText->SetColorAndOpacity(bHasWyrm ? ReedHudPalette::CreamText : ReedHudPalette::MutedSlate);
    }
    if (TraitPillWidget.IsValid())
    {
        TraitPillWidget->SetVisibility(
            bHasWyrm && !CachedState.TraitName.IsEmpty() ? EVisibility::HitTestInvisible : EVisibility::Collapsed);
    }
    if (TraitNameText.IsValid())
    {
        TraitNameText->SetText(FText::FromString(CachedState.TraitName));
    }
    if (TraitDescText.IsValid())
    {
        TraitDescText->SetText(FText::FromString(
            bHasWyrm
                ? CachedState.TraitDesc
                : (bAltKeys
                    ? TEXT("Approach a wyrm on the ridge and press U to inspect it.")
                    : TEXT("Approach a wyrm on the ridge and press E to inspect it."))));
    }

    const int32 Stats[NumStatBars] = {
        FMath::Clamp(CachedState.SpeedStat, 1, 10),
        FMath::Clamp(CachedState.LiftStat, 1, 10),
        FMath::Clamp(CachedState.AgilityStat, 1, 10),
        FMath::Clamp(CachedState.VigorStat, 1, 10)
    };
    const FLinearColor StatColors[NumStatBars] = {
        ReedHudPalette::StatSpeed,
        ReedHudPalette::StatLift,
        ReedHudPalette::StatAgility,
        ReedHudPalette::StatVigor
    };

    for (int32 i = 0; i < NumStatBars; ++i)
    {
        const float Fraction = bHasWyrm ? (static_cast<float>(Stats[i]) / 10.f) : 0.f;
        if (StatFillBoxes[i].IsValid())
        {
            StatFillBoxes[i]->SetWidthOverride((StatBarTrackWidth - 2.f) * Fraction);
        }
        if (StatFillBorders[i].IsValid())
        {
            FLinearColor Color = StatColors[i];
            if (!bHasWyrm)
            {
                Color.A = 0.25f;
            }
            StatFillBorders[i]->SetBorderBackgroundColor(Color);
        }
        if (StatValueTexts[i].IsValid())
        {
            StatValueTexts[i]->SetText(FText::FromString(
                bHasWyrm ? FString::FromInt(Stats[i]) : TEXT("-")));
            StatValueTexts[i]->SetColorAndOpacity(bHasWyrm ? ReedHudPalette::CreamText : ReedHudPalette::MutedSlate);
        }
    }

    if (AbilityKeyWingbeatText.IsValid())
    {
        AbilityKeyWingbeatText->SetText(FText::FromString(bAltKeys ? TEXT("RShift") : TEXT("Space")));
    }
    if (AbilityKeySurgeText.IsValid())
    {
        AbilityKeySurgeText->SetText(FText::FromString(bAltKeys ? TEXT("RCtrl") : TEXT("Shift / RMB")));
    }
    if (AbilityKeyMountText.IsValid())
    {
        AbilityKeyMountText->SetText(FText::FromString(bAltKeys ? TEXT("U / M") : TEXT("E / X")));
    }
    if (AbilityKeyHornText.IsValid())
    {
        AbilityKeyHornText->SetText(FText::FromString(bAltKeys ? TEXT("N") : TEXT("H")));
    }

    const bool bQuirkActive = bHasWyrm && CachedState.bDashQuirkActive;
    if (QuirkPillBorder.IsValid())
    {
        QuirkPillBorder->SetBorderImage(bQuirkActive ? &QuirkPillActiveBrush : &QuirkPillBrush);
    }
    if (QuirkHeaderText.IsValid())
    {
        QuirkHeaderText->SetColorAndOpacity(bQuirkActive ? ReedHudPalette::TailwindGlow : ReedHudPalette::AccentGold);
    }
    if (QuirkActiveBadge.IsValid())
    {
        QuirkActiveBadge->SetVisibility(bQuirkActive ? EVisibility::HitTestInvisible : EVisibility::Collapsed);
    }
    if (QuirkNameText.IsValid())
    {
        QuirkNameText->SetText(FText::FromString(
            bHasWyrm && !CachedState.QuirkName.IsEmpty() ? CachedState.QuirkName : TEXT("Unrevealed")));
        QuirkNameText->SetColorAndOpacity(
            bQuirkActive ? ReedHudPalette::TailwindGlow : (bHasWyrm ? ReedHudPalette::CreamText : ReedHudPalette::MutedSlate));
    }
    if (QuirkDescText.IsValid())
    {
        QuirkDescText->SetText(FText::FromString(
            bHasWyrm ? CachedState.QuirkDesc : TEXT("Mount a wyrm to reveal its dash quirk.")));
        QuirkDescText->SetColorAndOpacity(
            bQuirkActive ? ReedHudPalette::CreamText : ReedHudPalette::MutedSlate);
    }

    if (PaneFooterHintText.IsValid())
    {
        PaneFooterHintText->SetText(FText::FromString(
            bAltKeys ? TEXT("[Backspace] Close") : TEXT("[Tab] Close")));
    }
}

void SReedControlsOverlay::UpdateFlightBar()
{
    if (!FlightBarWidget.IsValid())
    {
        return;
    }
    if (!CachedState.bMounted)
    {
        FlightBarWidget->SetVisibility(EVisibility::Collapsed);
        return;
    }

    FlightBarWidget->SetVisibility(EVisibility::HitTestInvisible);

    for (int32 i = 0; i < NumVigorOrbs; ++i)
    {
        const float Charge = FMath::Clamp(CachedState.Vigor - static_cast<float>(i), 0.f, 1.f);
        const bool bFull = Charge >= 0.999f;
        const bool bRecharging = !bFull && Charge > 0.01f;

        if (VigorOrbBezels[i].IsValid())
        {
            VigorOrbBezels[i]->SetBorderImage(bFull ? &VigorOrbBezelFullBrush : &VigorOrbBezelBrush);
        }
        if (VigorOrbFillBoxes[i].IsValid())
        {
            const float Diameter = bFull ? 14.f : (bRecharging ? FMath::Lerp(5.f, 12.f, Charge) : 0.f);
            VigorOrbFillBoxes[i]->SetWidthOverride(Diameter);
            VigorOrbFillBoxes[i]->SetHeightOverride(Diameter);
        }
        if (VigorOrbFills[i].IsValid())
        {
            FLinearColor FillColor = ReedHudPalette::OrbEmptyFill;
            if (bFull)
            {
                FillColor = CachedState.bTailwind ? ReedHudPalette::AccentGold : ReedHudPalette::OrbFullFill;
            }
            else if (bRecharging)
            {
                FillColor = ReedHudPalette::OrbRechargeFill;
            }
            VigorOrbFills[i]->SetBorderBackgroundColor(FillColor);
        }
        if (VigorOrbGlints[i].IsValid())
        {
            VigorOrbGlints[i]->SetVisibility(bFull ? EVisibility::HitTestInvisible : EVisibility::Collapsed);
        }
    }

    const float Speed = FMath::Max(0.f, CachedState.FlightSpeed);
    const float NormalizedSpeed = FMath::Clamp((Speed - 520.f) / (2400.f - 520.f), 0.f, 1.f);
    if (SpeedValueText.IsValid())
    {
        SpeedValueText->SetText(FText::FromString(FString::Printf(TEXT("%d"), FMath::RoundToInt(Speed))));
        SpeedValueText->SetColorAndOpacity(
            CachedState.bTailwind ? ReedHudPalette::TailwindGlow : ReedHudPalette::CreamText);
    }
    if (TailwindBadge.IsValid())
    {
        TailwindBadge->SetVisibility(
            CachedState.bTailwind ? EVisibility::HitTestInvisible : EVisibility::Collapsed);
    }
    if (SpeedFillBox.IsValid())
    {
        const float MinBar = Speed > 0.f ? 6.f : 0.f;
        SpeedFillBox->SetWidthOverride(FMath::Max(MinBar, NormalizedSpeed * SpeedGaugeTrackWidth));
    }
    if (SpeedFillBorder.IsValid())
    {
        SpeedFillBorder->SetBorderBackgroundColor(
            CachedState.bTailwind ? ReedHudPalette::SpeedTailwindFill : ReedHudPalette::SpeedNormalFill);
    }

    if (FlightKeycapsText.IsValid())
    {
        const bool bAltKeys = (CachedState.PlayerSlot == 2) && CachedState.bUseSplitScreenKeys;
        FlightKeycapsText->SetText(FText::FromString(
            bAltKeys
                ? TEXT("[RShift] Wingbeat \u00b7 [RCtrl] Surge \u00b7 [U] Interact \u00b7 [M] Dismount")
                : TEXT("[Space] Wingbeat \u00b7 [Shift] Surge \u00b7 [E] Interact \u00b7 [X] Dismount")));
    }
}
