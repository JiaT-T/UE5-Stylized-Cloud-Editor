#pragma once

#include "Commandlets/Commandlet.h"
#include "BuildA0Commandlet.generated.h"

UCLASS()
class UBuildA0Commandlet : public UCommandlet
{
    GENERATED_BODY()
public:
    virtual int32 Main(const FString& Params) override;
};
