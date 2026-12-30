#include "G1GameMode.h"
#include "A0Path.h"
#include "G0Probe.h"
#include "G1Views.h"
#include "CloudLayerActor.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"
#include "Components/VolumetricCloudComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
struct FG1Shot
{
    const TCHAR* Name;
    int32 View;
    const TCHAR* Sun = TEXT("A");
};

// First eight framesets make a short, fixed contact sheet during look development.
constexpr FG1Shot Cases[] = {
    {TEXT("Cumulus"),1}, {TEXT("Cumulus"),2}, {TEXT("Cumulus"),3},
    {TEXT("Cumulus"),5,TEXT("C")}, {TEXT("Cumulus"),6,TEXT("C")},
    {TEXT("Cumulus"),5,TEXT("D")}, {TEXT("Cumulus"),1,TEXT("B")}, {TEXT("Cumulus"),5},
    {TEXT("Cumulus"),4}, {TEXT("Cumulus"),2,TEXT("B")},
    {TEXT("Cumulus"),1,TEXT("C")}, {TEXT("Cumulus"),2,TEXT("C")},
    {TEXT("Cumulus"),1,TEXT("D")}, {TEXT("Cumulus"),6,TEXT("D")}, {TEXT("Cumulus"),6},
    {TEXT("Arc"),1}, {TEXT("Arc"),2}, {TEXT("Arc"),3},
    {TEXT("MatchedArc"),1}, {TEXT("MatchedArc"),2}, {TEXT("MatchedArc"),3}, {TEXT("MatchedArc"),4},
    {TEXT("Legacy"),1}, {TEXT("Legacy"),2}, {TEXT("Legacy"),3},
    {TEXT("Legacy"),5,TEXT("C")}, {TEXT("Legacy"),6,TEXT("C")}, {TEXT("Legacy"),5,TEXT("D")},
    {TEXT("Thin"),1}, {TEXT("Coarse"),5,TEXT("C")}, {TEXT("Smooth"),5,TEXT("C")},
    {TEXT("Low"),1}, {TEXT("Seed"),5,TEXT("C")}, {TEXT("Repeat"),5,TEXT("C")},
    {TEXT("CircleG1"),3}, {TEXT("None"),3}, {TEXT("Zero"),3}, {TEXT("ZeroVisible"),3},
    {TEXT("Outside"),3}, {TEXT("Outside"),1}, {TEXT("None"),1}, {TEXT("Zero"),1}, {TEXT("ZeroVisible"),1}
};
}

FString AG1GameMode::OutputRoot() const
{
    return A0::OutputRoot(TEXT("G1"));
}

int32 AG1GameMode::ShotCount() const
{
    return FParse::Param(FCommandLine::Get(), TEXT("G1Quick")) ? 8 : UE_ARRAY_COUNT(Cases);
}

bool AG1GameMode::ApplyMode()
{
    for (TActorIterator<ACloudLayerActor> It(GetWorld()); It; ++It) Controller = *It;
    if (!Controller || Controller->Target != Cloud->GetOwner()) return false;
    // Normal PIE uses the actor values currently visible in Details.
    if (!FParse::Value(FCommandLine::Get(), TEXT("A0Mode="), Mode))
    {
        Mode = TEXT("Cumulus");
        return Controller->Apply();
    }
    return Configure(Mode);
}

void AG1GameMode::SetView(int32 Index)
{
    const bool bInteractive = Task == TEXT("View");
    FString Direction = bInteractive ? TEXT("C") : TEXT("A");
    FParse::Value(FCommandLine::Get(), TEXT("G1Sun="), Direction);
    if (bInteractive && !FParse::Value(FCommandLine::Get(), TEXT("A0View="), Index)) Index = 5;
    Camera->SetActorTransform(G1Views::Eye(Index));
    Camera->GetCameraComponent()->SetFieldOfView(G1Views::Fov(Index));
    Sun->SetActorRotation(G1Views::Light(Direction));
}

void AG1GameMode::SetShot()
{
    const FG1Shot& Case = Cases[ShotIndex];
    if (!Configure(Case.Name))
    {
        Finish(false);
        return;
    }
    ShotFile = FString::Printf(TEXT("%s_%d_%s.png"), Case.Name, Case.View, Case.Sun);
    Camera->SetActorTransform(G1Views::Eye(Case.View));
    Camera->GetCameraComponent()->SetFieldOfView(G1Views::Fov(Case.View));
    Sun->SetActorRotation(G1Views::Light(Case.Sun));
}

bool AG1GameMode::Configure(const FString& Name)
{
    auto& Layer = *Controller;
    Layer.Style = FCloudStyle();
    Layer.Shape = FCloudShape();
    Layer.ThicknessKm = 2.56f;
    Layer.BaseKm = 1.30f;
    FString Mask = TEXT("/StylizedCloud/G1/T_Crown.T_Crown");

    if (!Layer.GetActorLocation().IsNearlyZero()) Layer.SetActorLocation(FVector::ZeroVector);
    if (Name == TEXT("Arc") || Name == TEXT("None"))
    {
        Cloud->SetLayerHeight(1.2f);
        return G0Probe::Apply(*Cloud, Name);
    }
    if (Name == TEXT("MatchedArc"))
    {
        Mask = TEXT("/StylizedCloud/G0/T_Arc.T_Arc");
        Layer.ThicknessKm = 1.2f;
    }
    else if (Name == TEXT("CircleG1")) Mask = TEXT("/StylizedCloud/G0/T_Circle.T_Circle");
    else if (Name == TEXT("Outside"))
    {
        // Empty volume control with the same render passes as ZeroVisible.
        Layer.SetActorLocation(FVector(100000000., 0., 0.));
    }
    else if (Name == TEXT("Thin")) Layer.ThicknessKm = 1.2f;
    else if (Name == TEXT("Coarse")) Layer.Style.DetailScale = 1.8f;
    else if (Name == TEXT("Smooth")) Layer.Style.Erosion = 0.f;
    else if (Name == TEXT("Low")) Layer.Style.Density = .18f;
    else if (Name == TEXT("Seed")) Layer.Style.Seed = 713;
    else if (Name == TEXT("Zero") || Name == TEXT("ZeroVisible")) Layer.Style.Density = 0.f;
    else if (Name != TEXT("Cumulus") && Name != TEXT("Repeat") && Name != TEXT("Legacy")) return false;
    Layer.Shape.Mask = LoadObject<UTexture2D>(nullptr, *Mask);
    if (!Layer.Apply()) return false;

    if (Name == TEXT("Legacy"))
    {
        // Isolate the shading change with the G1 coverage and layer held fixed.
        auto* Old = LoadObject<UMaterialInterface>(nullptr, TEXT("/StylizedCloud/G0/M_G0Volume.M_G0Volume"));
        if (!Old) return false;
        auto* Instance = UMaterialInstanceDynamic::Create(Old, this);
        Instance->SetTextureParameterValue(G0Probe::MaskName, Layer.Shape.Mask);
        Cloud->SetMaterial(Instance);
    }
    // Explicitly exercise zero extinction with native cloud rendering still enabled.
    if (Name == TEXT("ZeroVisible")) Cloud->SetVisibility(true);
    UE_LOG(LogTemp, Display,
        TEXT("[G1] %s mask=%s height=%.2f density=%.2f scale=%.2f erosion=%.2f seed=%d scattering=%.3f visible=%d originX=%.1f material=%s"),
        *Name, *GetNameSafe(Layer.Shape.Mask), Cloud->LayerHeight, Layer.Style.Density, Layer.Style.DetailScale,
        Layer.Style.Erosion, Layer.Style.Seed, Layer.Style.Scattering, Cloud->IsVisible(), Layer.GetActorLocation().X * 1.e-5, *GetNameSafe(Cloud->GetMaterial()));
    return true;
}
