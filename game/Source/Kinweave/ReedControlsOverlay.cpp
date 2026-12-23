#include "ReedControlsOverlay.h"

#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

void SReedControlsOverlay::Construct(const FArguments& InArgs)
{
    ChildSlot
    .HAlign(HAlign_Left)
    .VAlign(VAlign_Top)
    .Padding(14.f)
    [
        SNew(SBox)
        [
            SNew(SBorder)
            .BorderImage(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")))
            .BorderBackgroundColor(FLinearColor(0.05f, 0.04f, 0.03f, 0.72f))
            .Padding(FMargin(12.f, 8.f))
            [
                SNew(SVerticalBox)
                + SVerticalBox::Slot()
                .AutoHeight()
                .Padding(FMargin(0.f, 0.f, 0.f, 3.f))
                [
                    SAssignNew(TitleText, STextBlock)
                    .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 11))
                    .ColorAndOpacity(FLinearColor(0.96f, 0.78f, 0.42f))
                ]
                + SVerticalBox::Slot()
                .AutoHeight()
                [
                    SAssignNew(LineTexts[0], STextBlock)
                    .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 10))
                    .ColorAndOpacity(FLinearColor(0.95f, 0.92f, 0.85f))
                ]
                + SVerticalBox::Slot()
                .AutoHeight()
                [
                    SAssignNew(LineTexts[1], STextBlock)
                    .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 10))
                    .ColorAndOpacity(FLinearColor(0.95f, 0.92f, 0.85f))
                ]
                + SVerticalBox::Slot()
                .AutoHeight()
                [
                    SAssignNew(LineTexts[2], STextBlock)
                    .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 10))
                    .ColorAndOpacity(FLinearColor(0.95f, 0.92f, 0.85f))
                ]
            ]
        ]
    ];

    SetVisibility(EVisibility::HitTestInvisible);
    SetPlayerSlot(InArgs._PlayerSlot, InArgs._bUseSplitScreenKeys);
}

void SReedControlsOverlay::SetPlayerSlot(int32 InPlayerSlot, bool bUseSplitScreenKeys)
{
    const bool bPlayerTwo = InPlayerSlot == 2;
    const bool bAltKeys = bPlayerTwo && bUseSplitScreenKeys;
    if (TitleText.IsValid())
    {
        TitleText->SetText(FText::FromString(
            bPlayerTwo ? TEXT("Moss \u00b7 Player 2") : TEXT("Pip \u00b7 Player 1")));
    }
    if (LineTexts[0].IsValid())
    {
        LineTexts[0]->SetText(FText::FromString(
            bAltKeys
                ? TEXT("IJKL Move \u00b7 Arrows Look \u00b7 RShift Jump")
                : TEXT("WASD Move \u00b7 Mouse Look \u00b7 Space Jump")));
    }
    if (LineTexts[1].IsValid())
    {
        LineTexts[1]->SetText(FText::FromString(
            bAltKeys
                ? TEXT("U Retrieve / Forage \u00b7 O Throw \u00b7 P Kick")
                : TEXT("E Retrieve / Forage \u00b7 LMB Throw \u00b7 RMB Kick")));
    }
    if (LineTexts[2].IsValid())
    {
        LineTexts[2]->SetText(FText::FromString(
            bAltKeys
                ? TEXT("H Rush Mat \u00b7 F1 Hide Controls")
                : TEXT("F Rush Mat \u00b7 F1 Hide Controls")));
    }
}
