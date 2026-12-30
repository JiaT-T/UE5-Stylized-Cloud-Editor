#pragma once

#include "Commandlets/Commandlet.h"
#include "BuildG1Commandlet.generated.h"

UCLASS()
class UBuildG1Commandlet : public UCommandlet
{
    GENERATED_BODY()
public:
    virtual int32 Main(const FString& Params) override;
};
