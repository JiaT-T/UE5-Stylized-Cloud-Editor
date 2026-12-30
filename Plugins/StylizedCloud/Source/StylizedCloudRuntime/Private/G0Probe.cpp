#include "G0Probe.h"
#include "Components/VolumetricCloudComponent.h"
#include "Materials/MaterialInterface.h"
#include "Materials/Material.h"
#include "Engine/Texture.h"
#include "Modules/ModuleManager.h"

class FStylizedCloudRuntimeModule : public IModuleInterface
{
public:
    void StartupModule() override { UE_LOG(LogTemp, Display, TEXT("[G0] Runtime loaded")); }
};

IMPLEMENT_MODULE(FStylizedCloudRuntimeModule, StylizedCloudRuntime)

bool G0Probe::Apply(UVolumetricCloudComponent& Cloud, const FString& Mode)
{
    if (!Cloud.ComponentHasTag(Tag))
    {
        return false;
    }
    if (Mode == TEXT("None"))
    {
        Cloud.SetVisibility(false);
        UE_LOG(LogTemp, Display, TEXT("[G0] mode=None visible=%d"), Cloud.IsVisible());
        return !Cloud.IsVisible();
    }
    const bool bNative = Mode == TEXT("Native");
    if (!bNative && Mode != TEXT("Circle") && Mode != TEXT("Square") && Mode != TEXT("Arc"))
    {
        return false;
    }

    const FString Path = bNative ? FString(Native) :
        FString::Printf(TEXT("/StylizedCloud/G0/MI_%s.MI_%s"), *Mode, *Mode);
    UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, *Path);
    UTexture* Mask = nullptr;
    if (!Material || Material->GetMaterial()->MaterialDomain != MD_Volume
        || !Material->GetMaterial()->GetUsageByFlag(MATUSAGE_VolumetricCloud)
        || (!bNative && (!Material->GetTextureParameterValue(FMaterialParameterInfo(MaskName), Mask)
        || !Mask || Mask->GetName() != TEXT("T_") + Mode)))
    {
        UE_LOG(LogTemp, Error, TEXT("[G0] Missing material or mismatched mask %s"), *Path);
        return false;
    }
    Cloud.SetMaterial(Material);
    Cloud.SetVisibility(true);
    UE_LOG(LogTemp, Display, TEXT("[G0] mode=%s material=%s mask=%s visible=%d"),
        *Mode, *GetPathNameSafe(Cloud.GetMaterial()), *GetNameSafe(Mask), Cloud.IsVisible());
    return Cloud.IsVisible() && Cloud.GetMaterial() == Material;
}
