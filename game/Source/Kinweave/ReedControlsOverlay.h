#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class STextBlock;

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

    void Construct(const FArguments& InArgs);
    void SetPlayerSlot(int32 InPlayerSlot, bool bUseSplitScreenKeys = false);

private:
    TSharedPtr<STextBlock> TitleText;
    TSharedPtr<STextBlock> LineTexts[3];
};
