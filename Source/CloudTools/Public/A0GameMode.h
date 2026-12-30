#pragma once

#include "GameFramework/GameModeBase.h"
#include "A0GameMode.generated.h"

class ACameraActor;
class ADirectionalLight;
class UVolumetricCloudComponent;

UCLASS()
class CLOUDTOOLS_API AA0GameMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    AA0GameMode();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;

protected:
    UPROPERTY()
    TObjectPtr<ACameraActor> Camera;
    UPROPERTY()
    TObjectPtr<ADirectionalLight> Sun;
    UPROPERTY()
    TObjectPtr<UVolumetricCloudComponent> Cloud;
    FString Task;
    FString Mode;
    FString Output;
    int32 Frame = 0;
    int32 ShotIndex = 0;
    FString ShotFile;
    // Only case selection varies. Keep the actual trajectory and the timing loop shared.
    virtual void SetShot();
    virtual int32 ShotCount() const;
    virtual void SetView(int32 Index);
    virtual bool ApplyMode();
    virtual FString OutputRoot() const;
    void Finish(bool bSuccess);
};
