#include "BuildA0Commandlet.h"
#include "A0Assets.h"
#include "A0Fixture.h"
#include "A0GameMode.h"
#include "A0Path.h"
#include "G0Probe.h"
#include "Camera/CameraActor.h"
#include "Editor/UnrealEdTypes.h"
#include "Camera/CameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/WorldSettings.h"

namespace
{
template<class T>
T* Place(UWorld* World, const FString& Name, FVector Location = FVector::ZeroVector)
{
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    T* Actor = World->SpawnActor<T>(Location, FRotator::ZeroRotator, Params);
    Actor->SetActorLabel(Name);
    return Actor;
}

void Sky(UWorld* World, UMaterialInterface* Arc)
{
    Place<ASkyAtmosphere>(World, TEXT("A0 Atmosphere"));
    auto* Fog = Place<AExponentialHeightFog>(World, TEXT("A0 Haze"))->GetComponent();
    Fog->SetFogDensity(.001f);
    Fog->SetFogHeightFalloff(.12f);
    Fog->SetFogMaxOpacity(.18f);

    auto* Sun = Place<ADirectionalLight>(World, TEXT("A0 Sun"), FVector(0, 0, 25000));
    auto* Key = Sun->FindComponentByClass<UDirectionalLightComponent>();
    Key->SetMobility(EComponentMobility::Movable);
    Sun->SetActorRotation(A0::SunA);
    Key->SetAtmosphereSunLight(true);
    Key->SetIntensity(85000.f);
    Key->bCastCloudShadows = true;
    Key->CloudShadowExtent = 18.f;
    Key->CloudShadowMapResolutionScale = 1.f;
    Key->CloudShadowRaySampleCountScale = 1.f;
    Key->CloudShadowOnSurfaceStrength = 1.f;
    Key->SetDynamicShadowDistanceMovableLight(1000000.f);

    auto* Fill = Place<ASkyLight>(World, TEXT("A0 Sky Light"))->FindComponentByClass<USkyLightComponent>();
    Fill->SetMobility(EComponentMobility::Movable);
    Fill->SetRealTimeCaptureEnabled(true);

    auto* Cloud = Place<AVolumetricCloud>(World, TEXT("A0 Volume"))->FindComponentByClass<UVolumetricCloudComponent>();
    Cloud->ComponentTags.Add(G0Probe::Tag);
    Cloud->SetMobility(EComponentMobility::Movable);
    Cloud->SetLayerBottomAltitude(1.3f);
    Cloud->SetLayerHeight(1.2f);
    // From layer entry. The farthest A0 footprint is within 10 km on grazing rays.
    Cloud->SetTracingMaxDistance(14.f);
    Cloud->SetViewSampleCountScale(1.f);
    Cloud->SetShadowViewSampleCountScale(1.f);
    Cloud->SetReflectionViewSampleCountScale(1.f);
    Cloud->SetShadowReflectionViewSampleCountScale(1.f);
    Cloud->SetMaterial(Arc);
}

void Cameras(UWorld* World)
{
    auto* PP = Place<APostProcessVolume>(World, TEXT("A0 Fixed Exposure"));
    PP->bUnbound = true;
    auto& S = PP->Settings;
    S.bOverride_AutoExposureMethod = true;
    S.AutoExposureMethod = AEM_Manual;
    S.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
    S.AutoExposureApplyPhysicalCameraExposure = false;
    S.bOverride_AutoExposureBias = true;
    S.AutoExposureBias = -14.f;
    S.bOverride_VignetteIntensity = true;
    S.VignetteIntensity = 0.f;
    for (int32 I = 1; I <= 4; I++)
    {
        auto* Camera = Place<ACameraActor>(World, FString::Printf(TEXT("A0 Camera %d"), I));
        Camera->SetActorTransform(A0::View(I));
        Camera->GetCameraComponent()->SetFieldOfView(A0::Fov);
        Camera->GetCameraComponent()->SetAspectRatio(16.f / 9.f);
        Camera->Tags.Add(FName(*FString::Printf(TEXT("A0Camera%d"), I)));
    }
    Place<APlayerStart>(World, TEXT("A0 Start"), A0::View(1).GetLocation());
}
}

int32 UBuildA0Commandlet::Main(const FString& Params)
{
    if (!FParse::Param(*Params, TEXT("GenerateA0")))
    {
        UE_LOG(LogTemp, Error, TEXT("Pass -GenerateA0 only to recreate the G0 fixtures in a clean workspace"));
        return 1;
    }
    for (const TCHAR* Path : { TEXT("/Game/Examples/A0"), TEXT("/Game/Examples/M_Ground"), TEXT("/Game/Examples/M_Marker"),
        TEXT("/StylizedCloud/G0/M_G0Volume"), TEXT("/StylizedCloud/G0/T_Arc"), TEXT("/StylizedCloud/G0/T_Circle"),
        TEXT("/StylizedCloud/G0/T_Square"), TEXT("/StylizedCloud/G0/MI_Arc"), TEXT("/StylizedCloud/G0/MI_Circle"),
        TEXT("/StylizedCloud/G0/MI_Square") })
    {
        if (FPackageName::DoesPackageExist(Path))
        {
            UE_LOG(LogTemp, Error, TEXT("[G0] Refusing to overwrite %s. Start in a workspace without generated assets."), Path);
            return 1;
        }
    }
    UMaterialInterface* Arc = A0Assets::MakeProbes();
    auto* Ground = A0Assets::MakeSurface(TEXT("M_Ground"), FLinearColor(.12f, .205f, .185f));
    auto* Marker = A0Assets::MakeSurface(TEXT("M_Marker"), FLinearColor(.76f, .225f, .055f));
    auto* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (!Arc || !Ground || !Marker || !Cube)
    {
        UE_LOG(LogTemp, Error, TEXT("[G0] Missing A0 assets"));
        return 2;
    }

    UPackage* Package = CreatePackage(TEXT("/Game/Examples/A0"));
    UWorld* World = UWorld::CreateWorld(EWorldType::Editor, false, TEXT("A0"), Package);
    World->SetFlags(RF_Public | RF_Standalone);
    World->EditorViews[LVT_Perspective] = FLevelViewportInfo(A0::View(1).GetLocation(), A0::View(1).Rotator(), DEFAULT_ORTHOZOOM);
    A0Fixture::Populate(World, Arc, Ground, Marker, Cube);
    const bool bSaved = A0Assets::Save(World);
    World->DestroyWorld(false);
    return bSaved ? 0 : 3;
}

void A0Fixture::Populate(UWorld* World, UMaterialInterface* Arc, UMaterialInterface* Ground,
    UMaterialInterface* Marker, UStaticMesh* Cube)
{
    World->GetWorldSettings()->DefaultGameMode = AA0GameMode::StaticClass();
    Sky(World, Arc);
    Cameras(World);

    auto Block = [&](const FString& Label, FVector Metres, FVector Size, UMaterialInterface* Material)
    {
        auto* Actor = Place<AStaticMeshActor>(World, Label, Metres * 100.);
        auto* Mesh = Actor->GetStaticMeshComponent();
        Mesh->SetStaticMesh(Cube);
        Mesh->SetMaterial(0, Material);
        Actor->SetActorScale3D(Size);
    };
    Block(TEXT("A0 Ground"), FVector(0, 0, -5), FVector(360000, 360000, 10), Ground);
    Block(TEXT("A0 Origin 1 km"), FVector(0, 0, 500), FVector(130, 130, 1000), Marker);
    for (int32 X : {-4, 4})
    {
        for (int32 Y : {-4, 4})
        {
            Block(FString::Printf(TEXT("A0 Corner %d %d"), X, Y), FVector(X * 1000, Y * 1000, 125),
                FVector(110, 110, 250), Marker);
        }
    }
}
