#pragma once

#include "Commandlets/Commandlet.h"
#include "BuildG2Commandlet.generated.h"

UCLASS()
class UBuildG2Commandlet : public UCommandlet
{
    GENERATED_BODY()
public:
    virtual int32 Main(const FString& Params) override;
};
