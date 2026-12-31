#pragma once

#include "Commandlets/Commandlet.h"
#include "BuildG3Commandlet.generated.h"

UCLASS()
class UBuildG3Commandlet : public UCommandlet
{
    GENERATED_BODY()
public:
    virtual int32 Main(const FString& Params) override;
};
