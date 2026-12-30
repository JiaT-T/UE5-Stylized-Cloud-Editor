#pragma once

#include "A0GameMode.h"
#include "G1GameMode.generated.h"

class ACloudLayerActor;

UCLASS()
class CLOUDTOOLS_API AG1GameMode : public AA0GameMode
{
    GENERATED_BODY()
protected:
    virtual void SetShot() override;
    virtual int32 ShotCount() const override;
    virtual void SetView(int32 Index) override;
    virtual bool ApplyMode() override;
    virtual FString OutputRoot() const override;

private:
    UPROPERTY()
    TObjectPtr<ACloudLayerActor> Controller;
    bool Configure(const FString& Name);
};
