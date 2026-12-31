#pragma once

#include "CloudLayerActor.h"
#include "PaintedCloudLayer.generated.h"

// Knots are in the group's unscaled local metres. Keep pen lifts separate
// so a trip outside the square never bridges across an unpainted area.
USTRUCT()
struct STYLIZEDCLOUDRUNTIME_API FCloudStroke
{
    GENERATED_BODY()

    UPROPERTY() TArray<FVector2f> Knots;
    UPROPERTY() TArray<int32> Breaks;
    UPROPERTY() float Radius = 850.f;
    UPROPERTY() float Strength = .92f;
    UPROPERTY() float Hardness = .53f;
    UPROPERTY() bool bErase = false;
    UPROPERTY() int32 Seed = 0;
};


USTRUCT()
struct STYLIZEDCLOUDRUNTIME_API FCloudKnot
{
    GENERATED_BODY()

    UPROPERTY() FVector2f Position = FVector2f::ZeroVector;
    UPROPERTY() float Radius = 720.f;
    UPROPERTY() float Strength = .88f;
};

USTRUCT()
struct STYLIZEDCLOUDRUNTIME_API FCloudRibbon
{
    GENERATED_BODY()

    UPROPERTY() TArray<FCloudKnot> Points;
    UPROPERTY() bool bClosed = false;
    UPROPERTY() float Hardness = .4f;
    UPROPERTY() int32 Seed = 17;
};

struct FCloudUpdateTime
{
    double SampleMs=0, RasterMs=0, UnionMs=0, UploadMs=0;
    int32 Segments=0;
};

USTRUCT()
struct STYLIZEDCLOUDRUNTIME_API FCloudGroup
{
    GENERATED_BODY()

    UPROPERTY() int32 Id = 0;
    UPROPERTY() bool bEnabled = true;
    UPROPERTY() FVector2f Centre = FVector2f::ZeroVector;
    UPROPERTY() float Scale = 1;
    UPROPERTY() TArray<FCloudStroke> Strokes;

    // Non-empty control points designate a ribbon. Old brush groups default to none.
    UPROPERTY() FCloudRibbon Ribbon;
    bool IsRibbon() const { return !Ribbon.Points.IsEmpty(); }
    FVector2f World(FVector2f Point) const { return Centre + Scale * Point; }
    FVector2f Local(FVector2f Point) const { return (Point - Centre) / Scale; }
};

USTRUCT()
struct STYLIZEDCLOUDRUNTIME_API FCloudDrawing
{
    GENERATED_BODY()

    UPROPERTY() int32 NextId = 1;
    UPROPERTY() TArray<FCloudGroup> Groups;

    FCloudGroup* Find(int32 Id);
    FCloudGroup& Add(FVector2f Centre);
    uint32 Digest() const;
};

// Deterministic grayscale, independent of GPU, frame rate and camera.
namespace CloudMask
{
    constexpr int32 Side = 1024;
    STYLIZEDCLOUDRUNTIME_API bool Raster(const FCloudDrawing& Source, float WidthM, TArray<uint8>& Out, FCloudUpdateTime* Time=nullptr);
    STYLIZEDCLOUDRUNTIME_API void Sample(const FCloudGroup& Group, float WidthM, TArray<FCloudKnot>& Out);
    void RenderRibbon(const FCloudGroup& Group, float PixelsPerM, TArray<uint8>& Image, FCloudUpdateTime* Time);
    STYLIZEDCLOUDRUNTIME_API int32 Pick(const FCloudDrawing& Source, float WidthM, FVector2f Point, int32 Preferred=0);
}

UCLASS()
class STYLIZEDCLOUDRUNTIME_API APaintedCloudLayer : public ACloudLayerActor
{
    GENERATED_BODY()
public:
    UPROPERTY() FCloudDrawing Drawing;

    float WidthM() const { return 1000.f * FMath::Clamp(Shape.WidthKm,1.f,12.f); }
    double PlaneCm() const { return 100000. * (BaseKm + 0.35 * ThicknessKm); }
    UTexture2D* GetCanvas() const { return CanvasTexture; }
    uint64 PreviewRevision() const { return Revision; }
    uint32 MaskDigest() const { return LastDigest; }
    const FCloudUpdateTime& UpdateTime() const { return Timing; }
    bool HasCoverage() const { return bCovered; }
    bool Present(const FCloudDrawing& Source, bool bShow);
    virtual bool Apply() override;
#if WITH_EDITOR
    virtual void PostEditUndo() override;
    virtual bool CanEditChange(const FProperty* Property) const override;
#endif
private:
    UPROPERTY(Transient, DuplicateTransient, NonTransactional)
    TObjectPtr<UTexture2D> CanvasTexture;
    uint32 LastDigest = 0;
    FCloudUpdateTime Timing;
    uint64 Revision = 0;
    bool bCovered = false;
};
