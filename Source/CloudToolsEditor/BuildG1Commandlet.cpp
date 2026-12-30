#include "BuildG1Commandlet.h"
#include "A0Assets.h"
#include "A0Fixture.h"
#include "G1GameMode.h"
#include "G1Views.h"
#include "CloudLayerActor.h"
#include "Engine/World.h"
#include "Engine/Texture2D.h"
#include "Engine/VolumeTexture.h"
#include "Components/VolumetricCloudComponent.h"
#include "Engine/DirectionalLight.h"
#include "EngineUtils.h"
#include "Editor/UnrealEdTypes.h"
#include "GameFramework/WorldSettings.h"
#include "Materials/Material.h"
#include "MaterialEditingLibrary.h"
#include "Materials/MaterialExpressionUtils.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialExpressionTextureObject.h"
#include "Materials/MaterialExpressionTextureObjectParameter.h"
#include "Materials/MaterialExpressionVolumetricAdvancedMaterialOutput.h"
#include "Materials/MaterialExpressionWorldPosition.h"
#include "Misc/FileHelper.h"

namespace
{
template<typename T>
T* Asset(const TCHAR* Name)
{
    const FString Path = FString(TEXT("/StylizedCloud/G1/")) + Name;
    return NewObject<T>(CreatePackage(*Path), Name, RF_Public | RF_Standalone | RF_Transactional);
}

// Only this fixture specifies the crown composition. The volume shader knows no locations.
UTexture2D* MakeCrown()
{
    // X,Y and radii in km. Coverage is also the local growth envelope.
    struct FBud { double X, Y, Rx, Ry, Growth; };
    constexpr FBud Buds[] = {
        { .16, -.35, 1.04,  .94, .955}, { .24,  .44, .86, .74, .80}, {-.36, -.20, .68, .77, .74},
        { .31,-1.05,  .74,  .64, .72}, {-.60, -.86, .76, .81, .65},
        {-1.02,  .31,  .58,  .56, .48}, {-.25, 1.23, .79, .66, .50},
        {-.72, 1.56, .45, .56, .37}, { .45, 1.60,  .72,  .65, .36}, {-.46, 1.96, .44, .54, .30},
        { .02,-1.61,  .82,  .77, .41}, {-.25,-2.17, .54, .48, .28},
        {-1.1,-1.44,  .56,  .59, .28}, {-1.29,-.31, .52, .56, .26},
        { .89,  .04,  .94, 1.52, .46}, { .05,  .15, 1.69,2.21, .29},
        {-1.03,-.51,  .48, .53, .52}, {-.32,-1.24, .55, .52, .55}
    };
    constexpr int32 Size = 512;
    TArray<uint8> Pixels;
    Pixels.Reserve(Size * Size);
    for (int32 Y = 0; Y < Size; ++Y)
    for (int32 X = 0; X < Size; ++X)
    {
        const FVector2D P = (FVector2D(X+.5, Y+.5) / Size - FVector2D(.5,.5)) * 8.;
        double Value = 0.;
        for (const auto& Bud : Buds)
        {
            const double D2 = FMath::Square((P.X-Bud.X)/Bud.Rx) + FMath::Square((P.Y-Bud.Y)/Bud.Ry);
            const double Cap = Bud.Growth * FMath::Sqrt(FMath::Max(0., 1.-D2));
            const double Fringe = .16 * (1. - FMath::SmoothStep(.74, 1.65, D2));
            Value = FMath::Max3(Value, Cap, Fringe);
        }
        Pixels.Add(uint8(FMath::RoundToInt(255.*Value)));
    }
    auto* T = Asset<UTexture2D>(TEXT("T_Crown"));
    T->Source.Init(Size, Size, 1, 1, TSF_G8, Pixels.GetData());
    T->CompressionSettings = TC_Grayscale;
    T->SRGB = false;
    T->NeverStream = true;
    T->MipGenSettings = TMGS_NoMipmaps;
    T->AddressX = TA_Clamp;
    T->AddressY = TA_Clamp;
    T->PostEditChange();
    return A0Assets::Save(T) ? T : nullptr;
}

// A periodic 3D field, not a baked model. R is inverse cellular distance.
// GBA store independent smooth displacement channels, all sampled trilinearly.
UVolumeTexture* MakeBillows()
{
    constexpr int32 N = 6;
    constexpr int32 Side = 96;
    struct FCell { FVector3f Point; FVector3f Vector; float Radius; };
    FCell Cells[N*N*N];
    FRandomStream Rand(31071);
    for (auto& Cell : Cells)
    {
        auto Noise = [&Rand]() { return FVector3f{Rand.FRand(), Rand.FRand(), Rand.FRand()}; };
        Cell = {Noise() * .9f + FVector3f(.05f), Noise(), .84f + .34f * Rand.FRand()};
    }
    auto At = [&Cells](int32 X, int32 Y, int32 Z) -> const FCell&
    {
        return Cells[(X+N)%N + N*((Y+N)%N + N*((Z+N)%N))];
    };
    TArray<FColor> Data;
    Data.SetNumUninitialized(Side*Side*Side);
    ParallelFor(Side, [&](int32 Z)
    {
        for (int32 Y=0; Y<Side; ++Y)
        for (int32 X=0; X<Side; ++X)
        {
            const FVector3f P = (FVector3f(X,Y,Z)+FVector3f(.5f)) * (float(N)/Side);
            const FIntVector C(int32(P.X), int32(P.Y), int32(P.Z));
            const FVector3f Frac = P - FVector3f(C.X,C.Y,C.Z);
            const FVector3f W = Frac*Frac*(FVector3f(3)-2.f*Frac);
            float DistanceSq = 1.8f;
            FVector3f Warp(0);
            for (int32 K=-1; K<=1; ++K)
            for (int32 J=-1; J<=1; ++J)
            for (int32 I=-1; I<=1; ++I)
            {
                const FCell& Cell = At(C.X+I,C.Y+J,C.Z+K);
                const FVector3f D = Frac - FVector3f(I,J,K) - Cell.Point;
                DistanceSq = FMath::Min(DistanceSq, D.SizeSquared() / FMath::Square(Cell.Radius));
                if (I>=0 && J>=0 && K>=0)
                    Warp += Cell.Vector * ((I?W.X:1-W.X)*(J?W.Y:1-W.Y)*(K?W.Z:1-W.Z));
            }
            const float R = FMath::Max(0.f,1.f - FMath::Sqrt(DistanceSq)*.94f);
            Data[X+Side*(Y+Side*Z)] = FLinearColor(R,Warp.X,Warp.Y,Warp.Z).ToFColor(false);
        }
    });
    auto* T = Asset<UVolumeTexture>(TEXT("T_Billows"));
    T->Source.Init(Side, Side, Side, 1, TSF_BGRA8, reinterpret_cast<uint8*>(Data.GetData()));
    T->SRGB = false;
    T->CompressionSettings = TC_VectorDisplacementmap;
    T->NeverStream = true;
    T->MipGenSettings = TMGS_NoMipmaps;
    T->PostEditChange();
    return A0Assets::Save(T) ? T : nullptr;
}

template<class T>
T* Node(UMaterial* M, int32 X, int32 Y, const TCHAR* Note)
{
    auto* N = CastChecked<T>(UMaterialEditingLibrary::CreateMaterialExpression(M,T::StaticClass(),X,Y));
    N->Desc = Note;
    return N;
}

UMaterial* MakeCumulus(UTexture2D* Mask, UVolumeTexture* Field, const FString& Code)
{
    auto* M = Asset<UMaterial>(TEXT("M_Cumulus"));
    M->MaterialDomain = MD_Volume;
    M->SetUsageByFlag(MATUSAGE_VolumetricCloud, true);
    M->BlendMode = BLEND_Additive;

    auto* Shape = Node<UMaterialExpressionTextureObjectParameter>(M,-1360,220,TEXT("Linear coverage / growth"));
    Shape->ParameterName = TEXT("Footprint");
    Shape->Group = TEXT("Shape");
    Shape->Texture = Mask;
    Shape->SamplerType = MaterialExpressionUtils::GetSamplerTypeForTexture(Mask);
    auto* Noise = Node<UMaterialExpressionTextureObject>(M,-1360,540,TEXT("R cells, GBA displacement"));
    Noise->Texture = Field;
    Noise->SamplerType = MaterialExpressionUtils::GetSamplerTypeForTexture(Field);
    auto* Position = Node<UMaterialExpressionWorldPosition>(M,-1360,-320,TEXT("World cm"));
    auto* HeightClass = FindObject<UClass>(nullptr,TEXT("/Script/Engine.MaterialExpressionCloudSampleAttribute"));
    if (!HeightClass) return nullptr;
    auto* Height = UMaterialEditingLibrary::CreateMaterialExpression(M,HeightClass,-1360,-110);
    Height->Desc = TEXT("Normalized altitude");

    auto Vector = [M](const TCHAR* Name, int32 Y, FLinearColor Value, const TCHAR* Group)
    {
        auto* V = Node<UMaterialExpressionVectorParameter>(M,-930,Y,Name);
        V->ParameterName = Name;
        V->Group = Group;
        V->DefaultValue = Value;
        return V;
    };
    auto Scalar = [M](const TCHAR* Name, int32 Y, float Value)
    {
        auto* S = Node<UMaterialExpressionScalarParameter>(M,-930,Y,Name);
        S->ParameterName = Name;
        S->Group = TEXT("Style");
        S->DefaultValue = Value;
        return S;
    };
    auto* Extinction = Node<UMaterialExpressionCustom>(M,-550,115,TEXT("Inverse metres"));
    Extinction->Description = TEXT("Cumulus | profile and billows");
    Extinction->Inputs.Reset();
    auto Link = [Extinction](FName Name, UMaterialExpression* Input, int32 Pin=0)
    {
        auto& Slot = Extinction->Inputs.AddDefaulted_GetRef();
        Slot.InputName = Name;
        Slot.Input.Connect(Pin,Input);
    };
    Link(TEXT("PosCm"),Position);
    Link(TEXT("Height01"),Height,2);
    Link(TEXT("ShadowCm"),Height,3);
    Link(TEXT("Mask"),Shape);
    Link(TEXT("Cells"),Noise);
    Link(TEXT("Bounds"),Vector(TEXT("Area"),-360,FLinearColor(0,0,8),TEXT("Shape")));
    Link(TEXT("OffsetUVW"),Vector(TEXT("NoiseOffset"),-80,FLinearColor(.5,.5,.5),TEXT("Style")));
    Link(TEXT("Optical"),Scalar(TEXT("Density"),205,1));
    Link(TEXT("Scale"),Scalar(TEXT("DetailScale"),355,1));
    Link(TEXT("Erode"),Scalar(TEXT("Erosion"),505,1));
    Extinction->OutputType = CMOT_Float1;
    Extinction->Code = Code;
    Extinction->RebuildOutputs();
    M->GetEditorOnlyData()->SubsurfaceColor.Connect(0,Extinction);

    auto* Albedo = Node<UMaterialExpressionCustom>(M,-395,-230,TEXT("Cool base, nearly neutral crown"));
    Albedo->Description = TEXT("Altitude albedo");
    Albedo->Inputs.Reset();
    auto& Altitude = Albedo->Inputs.AddDefaulted_GetRef();
    Altitude.InputName = TEXT("H");
    Altitude.Input.Connect(2, Height);
    Albedo->OutputType = CMOT_Float3;
    Albedo->Code = TEXT("return lerp(float3(0.70, 0.83, 0.995), float3(0.998, 0.992, 0.978), smoothstep(0.01, 0.60, H));");
    Albedo->RebuildOutputs();
    M->GetEditorOnlyData()->BaseColor.Connect(0,Albedo);
    auto* Light = Node<UMaterialExpressionVolumetricAdvancedMaterialOutput>(M,-500,640,TEXT("Sun and volume self-shadow"));
    Light->ConstPhaseG = -.63f;
    Light->ConstPhaseG2 = .11f;
    Light->ConstPhaseBlend = .52f;
    Light->bRayMarchVolumeShadow = true;
    Light->bGroundContribution = true;
    Light->MultiScatteringApproximationOctaveCount = 2;
    Light->ConstMultiScatteringOcclusion = .565f;
    Light->ConstMultiScatteringEccentricity = .45f;
    Light->MultiScatteringContribution.Connect(0,Scalar(TEXT("Scattering"),740,.685f));
    M->PostEditChange();
    return A0Assets::Save(M) ? M : nullptr;
}
}

int32 UBuildG1Commandlet::Main(const FString& Params)
{
    if (!FParse::Param(*Params, TEXT("GenerateG1"))) return 1;
    for (const TCHAR* Path : { TEXT("/Game/Examples/G1"), TEXT("/StylizedCloud/G1/M_Cumulus"),
        TEXT("/StylizedCloud/G1/T_Crown"), TEXT("/StylizedCloud/G1/T_Billows") })
    {
        if (FPackageName::DoesPackageExist(Path))
        {
            UE_LOG(LogTemp,Error,TEXT("[G1] Refusing to replace %s"),Path);
            return 1;
        }
    }
    FString DensityCode;
    if (!FFileHelper::LoadFileToString(DensityCode, *(FPaths::ProjectDir() / TEXT("Source/CloudToolsEditor/Cumulus.ush"))))
        return 2;
    auto* Crown = MakeCrown();
    auto* Field = MakeBillows();
    if (!Crown || !Field) return 3;
    auto* Cumulus = MakeCumulus(Crown,Field,DensityCode);
    auto* Ground = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Examples/M_Ground.M_Ground"));
    auto* Marker = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Examples/M_Marker.M_Marker"));
    auto* Cube = LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (!Cumulus || !Ground || !Marker || !Cube) return 4;
    auto* World = UWorld::CreateWorld(EWorldType::Editor,false,TEXT("G1"),CreatePackage(TEXT("/Game/Examples/G1")));
    World->SetFlags(RF_Public | RF_Standalone);
    A0Fixture::Populate(World,Cumulus,Ground,Marker,Cube);
    World->GetWorldSettings()->DefaultGameMode = AG1GameMode::StaticClass();
    World->EditorViews[LVT_Perspective] = FLevelViewportInfo(G1Views::Eye(5).GetLocation(),
        G1Views::Eye(5).Rotator(),DEFAULT_ORTHOZOOM);
    auto* Layer = World->SpawnActor<ACloudLayerActor>();
    Layer->SetActorLabel(TEXT("G1 Cloud Layer"));
    Layer->Shape.Mask = Crown;
    Layer->VolumeMaterial = Cumulus;
    for (TActorIterator<AVolumetricCloud> It(World); It; ++It)
    {
        Layer->Target = *It;
        It->SetActorLabel(TEXT("G1 Native Volume"));
        It->FindComponentByClass<UVolumetricCloudComponent>()->SetLayerHeight(Layer->ThicknessKm);
    }
    for (TActorIterator<ADirectionalLight> It(World); It; ++It)
        It->SetActorRotation(G1Views::Light(TEXT("C")));
    const bool bSaved = Layer->Target && A0Assets::Save(World);
    World->DestroyWorld(false);
    return bSaved ? 0 : 5;
}
