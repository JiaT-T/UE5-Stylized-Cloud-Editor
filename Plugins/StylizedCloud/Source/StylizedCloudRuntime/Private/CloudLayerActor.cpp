#include "CloudLayerActor.h"

#include "Components/SceneComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Engine/Texture2D.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"

ACloudLayerActor::ACloudLayerActor()
{
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("FootprintOrigin")));
}

void ACloudLayerActor::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    Apply();
}

void ACloudLayerActor::PostRegisterAllComponents()
{
    Super::PostRegisterAllComponents();
    if (!IsRunningCommandlet()) Apply();
}

void ACloudLayerActor::BeginPlay()
{
    Super::BeginPlay();
    Apply();
}

bool ACloudLayerActor::Apply()
{
    return Bind(Shape.Mask, true);
}

bool ACloudLayerActor::Bind(UTexture2D* Footprint, bool bHasCoverage)
{
    if (!IsValid(Target) || Target->GetWorld() != GetWorld()) return false;
    auto* Layer = Target->FindComponentByClass<UVolumetricCloudComponent>();
    if (!Layer) return false;

    if (!Footprint || !VolumeMaterial || VolumeMaterial->GetMaterial()->MaterialDomain != MD_Volume
        || !VolumeMaterial->GetMaterial()->GetUsageByFlag(MATUSAGE_VolumetricCloud))
    {
        Layer->SetVisibility(false);
        return false;
    }

    if (!Preview || Preview->Parent != VolumeMaterial)
    {
        Preview = UMaterialInstanceDynamic::Create(VolumeMaterial, this);
        Preview->SetFlags(RF_Transient);
    }
    FRandomStream Sequence(FMath::Clamp(Style.Seed, 0, 65535));
    const float U = Sequence.FRand(), V = Sequence.FRand(), W = Sequence.FRand();
    const FVector Km = GetActorLocation() * 1.e-5;
    const float Width = FMath::Clamp(Shape.WidthKm, 1.f, 12.f);
    Preview->SetTextureParameterValue(TEXT("Footprint"), Footprint);
    Preview->SetVectorParameterValue(TEXT("Area"), FLinearColor(Km.X, Km.Y, Width, 0));
    Preview->SetVectorParameterValue(TEXT("NoiseOffset"), FLinearColor(U, V, W));
    Preview->SetScalarParameterValue(TEXT("Density"), FMath::Clamp(Style.Density, 0.f, 3.f));
    Preview->SetScalarParameterValue(TEXT("DetailScale"), FMath::Clamp(Style.DetailScale, .4f, 2.5f));
    Preview->SetScalarParameterValue(TEXT("Erosion"), FMath::Clamp(Style.Erosion, 0.f, 2.f));
    Preview->SetScalarParameterValue(TEXT("Scattering"), FMath::Clamp(Style.Scattering, 0.f, 1.f));

    Layer->SetLayerBottomAltitude(FMath::Clamp(BaseKm, .5f, 5.f));
    Layer->SetLayerHeight(FMath::Clamp(ThicknessKm, .4f, 4.f));
    Layer->SetMaterial(Preview);
    Layer->SetVisibility(bHasCoverage && Style.Density > 0.f);
    return Layer->GetMaterial() == Preview;
}
