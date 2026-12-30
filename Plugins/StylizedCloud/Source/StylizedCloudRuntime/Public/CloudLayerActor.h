#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CloudLayerActor.generated.h"

class AVolumetricCloud;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UTexture2D;

// The normalized mask is authoritative. The style never edits its pixels.
USTRUCT(BlueprintType)
struct STYLIZEDCLOUDRUNTIME_API FCloudShape
{
    GENERATED_BODY()

    /** Linear greyscale mask, +X to U, +Y to V. Black always means empty. */
    UPROPERTY(EditAnywhere, Category="Shape")
    TObjectPtr<UTexture2D> Mask;

    /** Width of the square footprint, centred on this actor's world XY. */
    UPROPERTY(EditAnywhere, Category="Shape", meta=(ClampMin="1", ClampMax="12", Units="km"))
    float WidthKm = 8.f;
};

USTRUCT(BlueprintType)
struct STYLIZEDCLOUDRUNTIME_API FCloudStyle
{
    GENERATED_BODY()

    /** Multiplier on optical extinction. Zero removes the layer and its shadow. */
    UPROPERTY(EditAnywhere, Category="Style", meta=(ClampMin="0", ClampMax="3"))
    float Density = 1.f;

    /** Physical size of billows. Values above one enlarge the details. */
    UPROPERTY(EditAnywhere, Category="Style", meta=(ClampMin="0.4", ClampMax="2.5"))
    float DetailScale = 1.f;

    /** Amplitude of fine, three-dimensional edge breakup. */
    UPROPERTY(EditAnywhere, Category="Style", meta=(ClampMin="0", ClampMax="2"))
    float Erosion = 1.f;

    /** Offsets the noise field in world space without moving the footprint. */
    UPROPERTY(EditAnywhere, Category="Style", meta=(ClampMin="0", ClampMax="65535"))
    int32 Seed = 2;

    /** Contribution of higher orders of scattering. */
    UPROPERTY(EditAnywhere, Category="Style", meta=(ClampMin="0", ClampMax="1"))
    float Scattering = 0.685f;
};

/** Controls exactly one existing native cloud. XY translates the mask, altitude is in km. */
UCLASS(HideCategories=(Replication, Networking, Collision, Input, HLOD, Physics))
class STYLIZEDCLOUDRUNTIME_API ACloudLayerActor : public AActor
{
    GENERATED_BODY()
public:
    ACloudLayerActor();

    UPROPERTY(EditAnywhere, Category="Cloud")
    FCloudShape Shape;

    UPROPERTY(EditAnywhere, Category="Cloud")
    FCloudStyle Style;

    UPROPERTY(EditAnywhere, Category="Cloud", meta=(ClampMin="0.5", ClampMax="5", Units="km"))
    float BaseKm = 1.30f;

    UPROPERTY(EditAnywhere, Category="Cloud", meta=(ClampMin="0.4", ClampMax="4", Units="km"))
    float ThicknessKm = 2.56f;

    UPROPERTY(EditInstanceOnly, Category="Cloud|Binding")
    TObjectPtr<AVolumetricCloud> Target;

    UPROPERTY(EditAnywhere, Category="Cloud|Binding")
    TObjectPtr<UMaterialInterface> VolumeMaterial;

    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void PostRegisterAllComponents() override;
    virtual void BeginPlay() override;
    virtual bool Apply();

protected:
    bool Bind(UTexture2D* Footprint, bool bHasCoverage);

private:
    UPROPERTY(Transient, DuplicateTransient)
    TObjectPtr<UMaterialInstanceDynamic> Preview;
};
