#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "ReedArtBakeCommandlet.generated.h"

UCLASS()
class KINWEAVE_API UReedArtBakeCommandlet : public UCommandlet
{
    GENERATED_BODY()

public:
    UReedArtBakeCommandlet();
    virtual int32 Main(const FString& Params) override;
};
