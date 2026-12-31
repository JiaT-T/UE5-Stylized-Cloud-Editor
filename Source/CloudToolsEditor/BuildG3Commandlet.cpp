#include "BuildG3Commandlet.h"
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

#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "StaticMeshAttributes.h"
#include "StaticMeshDescription.h"
#include "MeshDescription.h"
#include "AssetCompilingManager.h"

namespace
{
// Low polygon occluder in metres. No cloud geometry is part of this mesh.
UStaticMesh* MakePeak()
{
    auto* Rock=A0Assets::MakeSurface(TEXT("M_G3_Slate"),FLinearColor(.115f,.128f,.183f));
    auto* Snow=A0Assets::MakeSurface(TEXT("M_G3_Snow"),FLinearColor(.68f,.75f,.82f));
    if (!Rock || !Snow) return nullptr;
    auto* Peak=NewObject<UStaticMesh>(CreatePackage(TEXT("/Game/Examples/SM_G3_Peak")),
        TEXT("SM_G3_Peak"),RF_Public|RF_Standalone|RF_Transactional);
    Peak->GetStaticMaterials().Emplace(Rock,FName("Rock"),FName("Rock"));
    Peak->GetStaticMaterials().Emplace(Snow,FName("Snow"),FName("Snow"));
    auto& Source=Peak->AddSourceModel();
    Source.BuildSettings.bRecomputeNormals=true;
    Source.BuildSettings.bRecomputeTangents=true;
    Source.BuildSettings.bGenerateLightmapUVs=false;
    Source.BuildSettings.bUseMikkTSpace=false;
    FMeshDescription Desc;
    FStaticMeshAttributes Attr(Desc);
    Attr.Register();
    auto UV=Attr.GetVertexInstanceUVs();
    UV.SetNumChannels(1);
    auto Base=Desc.CreatePolygonGroup(), Summit=Desc.CreatePolygonGroup();
    Attr.GetPolygonGroupMaterialSlotNames()[Base]=FName("Rock");
    Attr.GetPolygonGroupMaterialSlotNames()[Summit]=FName("Snow");
    auto V=[&](FVector3f P)
    {
        const auto Id=Desc.CreateVertex();
        Attr.GetVertexPositions()[Id]=P*100;
        return Id;
    };
    auto Face=[&](FVertexID A,FVertexID B,FVertexID C,bool White)
    {
        TArray<FVertexInstanceID> Corners;
        for (auto Id:{A,B,C})
        {
            const auto I=Desc.CreateVertexInstance(Id);
            const FVector3f P=Attr.GetVertexPositions()[Id];
            UV.Set(I,0,FVector2f(P.X,P.Y)/500000.f);
            Corners.Add(I);
        }
        Desc.CreateTriangle(White ? Summit : Base,Corners);
    };
    constexpr int N=32;
    constexpr float Height[]={-65,360,1070,1800,2530,3200,3760};
    constexpr float Radius[]={2980,2360,1580,1140,778,465,190};
    FVertexID Rings[7][N];
    FRandomStream Rand(531);
    for (int K=0;K<7;K++)
    for (int I=0;I<N;I++)
    {
        const float A=I*(2.f*PI/N)+.02f*K;
        const float R=Radius[K]*(1.f+.135f*FMath::Sin(5*A)+.13f*FMath::Sin(11*A)+Rand.FRandRange(-.11f,.11f));
        const float Z=Height[K]+(K ? Rand.FRandRange(-165.f,165.f) : 0.f);
        Rings[K][I]=V({R*FMath::Cos(A)+K*30,R*FMath::Sin(A)-K*23,Z});
    }
    const auto Apex=V({205,-170,4200});
    for (int I=0;I<N;I++)
    {
        const int J=(I+1)%N;
        for (int K=0;K<6;K++)
        {
            Face(Rings[K][I],Rings[K+1][I],Rings[K][J],K>=5 || (K==4 && I%4==0));
            Face(Rings[K][J],Rings[K+1][I],Rings[K+1][J],K>=5 || (K==4 && I%4<2));
        }
        Face(Rings[6][I],Apex,Rings[6][J],true);
    }
    for (const auto E:Desc.Edges().GetElementIDs()) Attr.GetEdgeHardnesses()[E]=true;
    Peak->CreateMeshDescription(0,MoveTemp(Desc));
    Peak->CommitMeshDescription(0);
    Peak->Build(false);
    FAssetCompilingManager::Get().FinishAllCompilation();
    return A0Assets::Save(Peak) ? Peak : nullptr;
}

void Example(int Index,FCloudDrawing& Drawing)
{
    auto Add=[&](std::initializer_list<FVector2f> Path,bool Loop,float R)
    {
        auto& Band=Drawing.Add(FVector2f::ZeroVector).Ribbon;
        Band.bClosed=Loop;
        Band.Seed=17*Drawing.Groups.Num();
        for (auto P:Path)
        {
            auto& Knot=Band.Points.AddDefaulted_GetRef();
            Knot.Position=P;
            Knot.Radius=R;
        }
    };
    if (Index==1) Add({{-1800,-2560},{-1800,2560}},false,530);
    if (Index==2 || Index==3)
    {
        Add({{-1680,-1410},{-280,-2250},{1330,-1730},{2070,0},
             {1660,1600},{0,2160},{-1460,1740}},Index==3,670);
        auto& P=Drawing.Groups[0].Ribbon.Points;
        P[1].Radius=915;
        P[3].Strength=.78f;
        P[5].Radius=835;
    }
    if (Index==4)
    {
        Add({{-2660,-2340},{-1570,0},{-500,2600}},false,500);
        Add({{-300,-2470},{-1570,0},{-2760,2360}},false,580);
    }
}
}

int32 UBuildG3Commandlet::Main(const FString& Params)
{
    const TCHAR* Maps[]={TEXT("G3_C"),TEXT("G3_Line"),TEXT("G3_Arc"),TEXT("G3_Ring"),TEXT("G3_Cross")};
    const FString Root=TEXT("/Game/Examples/");
    if (!FParse::Param(*Params,TEXT("GenerateG3"))) return 1;
    for (auto Name:Maps) if (FPackageName::DoesPackageExist(Root+Name)) return 1;
    for (auto Name:{TEXT("SM_G3_Peak"),TEXT("M_G3_Slate"),TEXT("M_G3_Snow")})
        if (FPackageName::DoesPackageExist(Root+Name)) return 1;
    UStaticMesh* Peak=MakePeak();
    if (!Peak) return 2;
    auto* Material = LoadObject<UMaterialInterface>(nullptr,TEXT("/StylizedCloud/G1/M_Cumulus.M_Cumulus"));
    auto* Ground = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Examples/M_Ground.M_Ground"));
    auto* Marker = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Examples/M_Marker.M_Marker"));
    auto* Cube = LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (!Material || !Ground || !Marker || !Cube) return 2;
    for (int Index=0; Index<UE_ARRAY_COUNT(Maps); ++Index)
    {
        const auto Name=Maps[Index];
        auto* World = UWorld::CreateWorld(EWorldType::Editor,false,FName(Name),CreatePackage(*(Root+Name)));
        World->SetFlags(RF_Public | RF_Standalone);
        A0Fixture::Populate(World,Material,Ground,Marker,Cube);
        World->GetWorldSettings()->DefaultGameMode = AG1GameMode::StaticClass();
        World->EditorViews[LVT_Perspective] = FLevelViewportInfo(G1Views::Eye(5).GetLocation(),
            G1Views::Eye(5).Rotator(),DEFAULT_ORTHOZOOM);
        auto* Layer = World->SpawnActor<APaintedCloudLayer>();
        Layer->SetActorLabel(TEXT("G3 Cloud Canvas"));
        Layer->VolumeMaterial = Material;
        Layer->BaseKm=1.38f;
        Layer->ThicknessKm=1.65f;
        Example(Index,Layer->Drawing);
        TArray<AActor*> Markers;
        for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
            if (It->GetActorLocation().Z>0) Markers.Add(*It);
        for (auto* Actor:Markers) World->DestroyActor(Actor);
        auto* Mountain=World->SpawnActor<AStaticMeshActor>();
        Mountain->SetActorLabel(TEXT("Summit 4200 m"));
        Mountain->GetStaticMeshComponent()->SetStaticMesh(Peak);
        for (TActorIterator<AVolumetricCloud> It(World); It; ++It)
        {
            Layer->Target = *It;
            It->SetActorLabel(TEXT("G3 Native Volume"));
            auto* Cloud = It->FindComponentByClass<UVolumetricCloudComponent>();
            Cloud->ComponentTags.Remove(G0Probe::Tag);
            Cloud->SetLayerBottomAltitude(Layer->BaseKm);
            Cloud->SetLayerHeight(Layer->ThicknessKm);
            Cloud->SetVisibility(Index!=0);
        }
        for (TActorIterator<ADirectionalLight> It(World); It; ++It)
            It->SetActorRotation(G1Views::Light(TEXT("C")));
        const bool bSaved = Layer->Target && A0Assets::Save(World);
        World->DestroyWorld(false);
        if (!bSaved) return 3;
        UE_LOG(LogTemp,Display,TEXT("[G3] created %s"),Name);
    }
    return 0;
}
