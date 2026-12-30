#include "BuildG2Commandlet.h"
#include "A0Fixture.h"
#include "A0Assets.h"
#include "G1GameMode.h"
#include "G1Views.h"
#include "G0Probe.h"
#include "PaintedCloudLayer.h"
#include "Components/VolumetricCloudComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Materials/MaterialInterface.h"
#include "Editor/EditorEngine.h"

int32 UBuildG2Commandlet::Main(const FString& Params)
{
    const TCHAR* Name = TEXT("/Game/Examples/G2");
    if (!FParse::Param(*Params,TEXT("GenerateG2")) || FPackageName::DoesPackageExist(Name))
    {
        UE_LOG(LogTemp,Error,TEXT("Provide -GenerateG2 in a workspace without G2.umap"));
        return 1;
    }
    auto* Material = LoadObject<UMaterialInterface>(nullptr,TEXT("/StylizedCloud/G1/M_Cumulus.M_Cumulus"));
    auto* Ground = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Examples/M_Ground.M_Ground"));
    auto* Marker = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Examples/M_Marker.M_Marker"));
    auto* Cube = LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (!Material || !Ground || !Marker || !Cube) return 2;
    auto* World = UWorld::CreateWorld(EWorldType::Editor,false,TEXT("G2"),CreatePackage(Name));
    World->SetFlags(RF_Public | RF_Standalone);
    A0Fixture::Populate(World,Material,Ground,Marker,Cube);
    World->GetWorldSettings()->DefaultGameMode = AG1GameMode::StaticClass();
    World->EditorViews[LVT_Perspective] = FLevelViewportInfo(G1Views::Eye(5).GetLocation(),
        G1Views::Eye(5).Rotator(),DEFAULT_ORTHOZOOM);
    auto* Layer = World->SpawnActor<APaintedCloudLayer>();
    Layer->SetActorLabel(TEXT("G2 Cloud Canvas"));
    Layer->VolumeMaterial = Material;
    for (TActorIterator<AVolumetricCloud> It(World); It; ++It)
    {
        Layer->Target = *It;
        It->SetActorLabel(TEXT("G2 Native Volume"));
        auto* Cloud = It->FindComponentByClass<UVolumetricCloudComponent>();
        Cloud->ComponentTags.Remove(G0Probe::Tag);
        Cloud->SetLayerHeight(Layer->ThicknessKm);
        Cloud->SetVisibility(false);
    }
    for (TActorIterator<ADirectionalLight> It(World); It; ++It)
        It->SetActorRotation(G1Views::Light(TEXT("C")));
    const bool bSaved = Layer->Target && A0Assets::Save(World);
    World->DestroyWorld(false);
    return bSaved ? 0 : 3;
}
