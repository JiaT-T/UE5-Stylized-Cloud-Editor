#include "A0Assets.h"
#include "G0Probe.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/Texture2D.h"
#include "Engine/VolumeTexture.h"
#include "MaterialEditingLibrary.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionTextureObject.h"
#include "Materials/MaterialExpressionTextureObjectParameter.h"
#include "Materials/MaterialExpressionUtils.h"
#include "Materials/MaterialExpressionVolumetricAdvancedMaterialOutput.h"
#include "Materials/MaterialExpressionWorldPosition.h"
#include "Materials/MaterialInstanceConstant.h"
#include "UObject/SavePackage.h"

namespace A0Assets
{
bool Save(UObject* Asset)
{
    UPackage* Package = Asset->GetOutermost();
    const FString Filename = FPackageName::LongPackageNameToFilename(Package->GetName(),
        Package->ContainsMap() ? FPackageName::GetMapPackageExtension() : FPackageName::GetAssetPackageExtension());
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Filename), true);
    FAssetRegistryModule::AssetCreated(Asset);
    Asset->MarkPackageDirty();
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public | RF_Standalone;
    const bool bSaved = UPackage::SavePackage(Package, Asset, *Filename, Args);
    UE_LOG(LogTemp, Display, TEXT("[G0] save=%d %s"), bSaved, *Filename);
    return bSaved;
}

template<class T>
static T* NewAsset(const FString& Path)
{
    UPackage* Package = CreatePackage(*Path);
    return NewObject<T>(Package, *FPackageName::GetLongPackageAssetName(Path),
        RF_Public | RF_Standalone | RF_Transactional);
}

// Signed distances in kilometres. All three textures have a fully black border.
static double Distance(int32 Shape, const FVector2D& P)
{
    if (Shape == 0) return P.Size() - 2.25;
    if (Shape == 1) return FMath::Max(FMath::Abs(P.X), FMath::Abs(P.Y)) - 1.90;
    const double A = FMath::Clamp(FMath::Atan2(P.Y, P.X), -2.30, 2.30);
    return (P - 2.18 * FVector2D(FMath::Cos(A), FMath::Sin(A))).Size() - 0.64;
}

static UTexture2D* MakeMask(const FString& Name, int32 Shape)
{
    constexpr int32 Side = 256;
    TArray64<uint8> Pixels;
    Pixels.Reserve(Side * Side);
    for (int32 Y = 0; Y < Side; ++Y)
    {
        for (int32 X = 0; X < Side; ++X)
        {
            const FVector2D P = (FVector2D(X + .5, Y + .5) / Side - FVector2D(.5, .5)) * 8.;
            const double D = Distance(Shape, P);
            Pixels.Add(uint8(FMath::RoundToInt(255. * (1. - FMath::SmoothStep(-.38, .20, D)))));
        }
    }
    UTexture2D* T = NewAsset<UTexture2D>(TEXT("/StylizedCloud/G0/T_") + Name);
    T->Source.Init(Side, Side, 1, 1, TSF_G8, Pixels.GetData());
    T->SRGB = false;
    T->CompressionSettings = TC_Grayscale;
    T->MipGenSettings = TMGS_NoMipmaps;
    T->AddressX = TA_Clamp;
    T->AddressY = TA_Clamp;
    T->NeverStream = true;
    T->PostEditChange();
    return Save(T) ? T : nullptr;
}

template<class T>
static T* Node(UMaterial* M, int32 X, int32 Y, const TCHAR* Note)
{
    T* N = CastChecked<T>(UMaterialEditingLibrary::CreateMaterialExpression(M, T::StaticClass(), X, Y));
    N->Desc = Note;
    return N;
}

static void SetBase(UMaterial* M, FLinearColor Tint)
{
    auto* Color = Node<UMaterialExpressionConstant3Vector>(M, -380, -190, TEXT("Diffuse albedo"));
    Color->Constant = Tint;
    M->GetEditorOnlyData()->BaseColor.Connect(0, Color);
}

UMaterialInterface* MakeSurface(const TCHAR* Name, FLinearColor Color)
{
    auto* M = NewAsset<UMaterial>(FString(TEXT("/Game/Examples/")) + Name);
    SetBase(M, Color);
    M->PostEditChange();
    return Save(M) ? M : nullptr;
}

static UMaterial* MakeVolume(UTexture2D* DefaultMask)
{
    auto* Noise = LoadObject<UVolumeTexture>(nullptr,
        TEXT("/Engine/EngineSky/VolumetricClouds/T_VolumeNoiseShape64.T_VolumeNoiseShape64"));
    // This expression is reflected in 5.9 but its class has no DLL export.
    UClass* HeightClass = FindObject<UClass>(nullptr, TEXT("/Script/Engine.MaterialExpressionCloudSampleAttribute"));
    if (!Noise || !HeightClass) return nullptr;

    auto* M = NewAsset<UMaterial>(TEXT("/StylizedCloud/G0/M_G0Volume"));
    M->MaterialDomain = MD_Volume;
    M->SetUsageByFlag(MATUSAGE_VolumetricCloud, true);
    M->BlendMode = BLEND_Additive;
    SetBase(M, FLinearColor(.96f, .97f, .99f));
    auto* XYZ = Node<UMaterialExpressionWorldPosition>(M, -1070, -95, TEXT("Absolute sample position in cm"));
    auto* Height = UMaterialEditingLibrary::CreateMaterialExpression(M, HeightClass, -1070, 95);
    Height->Desc = TEXT("Native layer height 0..1");
    auto* Mask = Node<UMaterialExpressionTextureObjectParameter>(M, -1070, 360, TEXT("Bounded 8 km square"));
    Mask->ParameterName = G0Probe::MaskName;
    Mask->Group = TEXT("G0");
    Mask->Texture = DefaultMask;
    Mask->SamplerType = MaterialExpressionUtils::GetSamplerTypeForTexture(DefaultMask);
    auto* Volume = Node<UMaterialExpressionTextureObject>(M, -1070, 645, TEXT("One 3D noise lookup"));
    Volume->Texture = Noise;
    Volume->SamplerType = MaterialExpressionUtils::GetSamplerTypeForTexture(Noise);

    auto* Density = Node<UMaterialExpressionCustom>(M, -570, 150, TEXT("Extinction in inverse metres"));
    Density->Description = TEXT("G0 | footprint x height - erosion");
    Density->Inputs.Reset();
    auto Wire = [Density](FName Name, UMaterialExpression* Input, int32 Pin = 0)
    {
        FCustomInput& Slot = Density->Inputs.AddDefaulted_GetRef();
        Slot.InputName = Name;
        Slot.Input.Connect(Pin, Input);
    };
    Wire(TEXT("PosCm"), XYZ);
    Wire(TEXT("Height01"), Height, 2);
    Wire(TEXT("Footprint"), Mask);
    Wire(TEXT("NoiseField"), Volume);
    Density->OutputType = CMOT_Float1;
    Density->Code = TEXT(R"(
float3 km = PosCm * 0.00001;
float2 uv = km.xy / 8.0 + 0.5;
if (any(uv < 0.0) || any(uv >= 1.0)) return 0.0;
float mask = Texture2DSampleLevel(Footprint, FootprintSampler, uv, 0).r;
float profile = saturate(4.0 * Height01 * (1.0 - Height01));
float n = Texture3DSampleLevel(NoiseField, NoiseFieldSampler, km / 1.65, 0).r;
return 0.018 * max(0.0, mask * profile - 0.72 * (1.0 - saturate(n)));
)");
    Density->RebuildOutputs();
    M->GetEditorOnlyData()->SubsurfaceColor.Connect(0, Density); // Volume domain: Extinction
    auto* Light = Node<UMaterialExpressionVolumetricAdvancedMaterialOutput>(M, -510, 530,
        TEXT("Native volume self-shadow"));
    Light->bRayMarchVolumeShadow = true;
    Light->MultiScatteringApproximationOctaveCount = 1;
    M->PostEditChange();
    return Save(M) ? M : nullptr;
}

UMaterialInterface* MakeProbes()
{
    UMaterial* Master = nullptr;
    UMaterialInstanceConstant* Instance = nullptr;
    int32 Shape = 0;
    for (const FString& Name : { FString(TEXT("Circle")), FString(TEXT("Square")), FString(TEXT("Arc")) })
    {
        auto* Mask = MakeMask(Name, Shape++);
        if (!Mask) return nullptr;
        if (!Master) Master = MakeVolume(Mask);
        if (!Master) return nullptr;
        Instance = NewAsset<UMaterialInstanceConstant>(TEXT("/StylizedCloud/G0/MI_") + Name);
        Instance->SetParentEditorOnly(Master);
        Instance->SetTextureParameterValueEditorOnly(FMaterialParameterInfo(G0Probe::MaskName), Mask);
        Instance->PostEditChange();
        if (!Save(Instance)) return nullptr;
    }
    return Instance;
}
}
