#include "A0GameMode.h"
#include "A0Path.h"
#include "G0Probe.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "ProfilingDebugging/CsvProfiler.h"
#include "Scalability.h"
#include "UnrealClient.h"
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#endif

CSV_DEFINE_CATEGORY(A0, true);

namespace
{
struct FShot
{
    const TCHAR* Shape;
    int32 View;
    bool bSunB = false;
};

constexpr FShot Shots[] = {
    {TEXT("None"),1}, {TEXT("None"),2}, {TEXT("None"),3}, {TEXT("None"),4},
    {TEXT("Native"),1}, {TEXT("Native"),2}, {TEXT("Native"),3},
    {TEXT("Circle"),1}, {TEXT("Circle"),2}, {TEXT("Circle"),3}, {TEXT("Circle"),4},
    {TEXT("Square"),1}, {TEXT("Square"),2}, {TEXT("Square"),3}, {TEXT("Square"),4},
    {TEXT("Arc"),1}, {TEXT("Arc"),2}, {TEXT("Arc"),3}, {TEXT("Arc"),4},
    {TEXT("Arc"),1,true}, {TEXT("Arc"),2,true}, {TEXT("Arc"),3,true},
    {TEXT("None"),3,true}
};

void LogSettings()
{
    for (const TCHAR* Name : { TEXT("sg.ViewDistanceQuality"), TEXT("sg.AntiAliasingQuality"),
        TEXT("sg.ShadowQuality"), TEXT("sg.GlobalIlluminationQuality"), TEXT("sg.ReflectionQuality"),
        TEXT("sg.PostProcessQuality"), TEXT("sg.TextureQuality"), TEXT("sg.EffectsQuality"),
        TEXT("sg.FoliageQuality"), TEXT("sg.ShadingQuality"), TEXT("sg.LandscapeQuality"),
        TEXT("r.ScreenPercentage"), TEXT("r.DynamicRes.OperationMode"), TEXT("r.HDR.EnableHDROutput"),
        TEXT("r.VSync"), TEXT("t.MaxFPS"), TEXT("r.AntiAliasingMethod"), TEXT("r.VolumetricCloud"),
        TEXT("r.VolumetricCloud.SampleMinCount"), TEXT("r.VolumetricCloud.DistanceToSampleMaxCount"),
        TEXT("r.VolumetricCloud.ViewRaySampleMaxCount"), TEXT("r.VolumetricCloud.Shadow.ViewRaySampleMaxCount"),
        TEXT("r.VolumetricCloud.ReflectionRaySampleMaxCount"), TEXT("r.VolumetricCloud.Shadow.ReflectionRaySampleMaxCount"),
        TEXT("r.VolumetricCloud.ShadowMap.RaySampleMaxCount"), TEXT("r.VolumetricRenderTarget"),
        TEXT("r.VolumetricRenderTarget.Mode"), TEXT("r.VolumetricRenderTarget.PreferAsyncCompute"),
        TEXT("r.VolumetricRenderTarget.ReprojectionBoxConstraint"),
        TEXT("r.VolumetricRenderTarget.MinimumDistanceKmToEnableReprojection"),
        TEXT("r.VolumetricRenderTarget.UpsamplingMode"),
        TEXT("r.AllowOcclusionQueries"), TEXT("r.HZBOcclusion"), TEXT("r.GPUCsvStatsEnabled") })
    {
        auto* Var = IConsoleManager::Get().FindConsoleVariable(Name);
        UE_LOG(LogTemp, Display, TEXT("[A0] %s=%s"), Name, Var ? *Var->GetString() : TEXT("missing"));
    }
}
}

AA0GameMode::AA0GameMode()
{
    PrimaryActorTick.bCanEverTick = true;
    DefaultPawnClass = nullptr;
}

void AA0GameMode::BeginPlay()
{
    Super::BeginPlay();
    Task = TEXT("View");
    Mode = TEXT("Arc");
    FParse::Value(FCommandLine::Get(), TEXT("A0Task="), Task);
    FParse::Value(FCommandLine::Get(), TEXT("A0Mode="), Mode);
    int32 Index = 1;
    FParse::Value(FCommandLine::Get(), TEXT("A0View="), Index);

    UWorld* World = GetWorld();
    for (TActorIterator<ADirectionalLight> It(World); It; ++It) Sun = *It;
    for (TActorIterator<AVolumetricCloud> It(World); It; ++It)
    {
        Cloud = It->FindComponentByClass<UVolumetricCloudComponent>();
    }
    APlayerController* PC = World->GetFirstPlayerController();
    if (!Sun || !Cloud || !PC || !ApplyMode())
    {
        Finish(false);
        return;
    }
    Camera = World->SpawnActor<ACameraActor>();
    Camera->GetCameraComponent()->SetFieldOfView(A0::Fov);
    Camera->GetCameraComponent()->SetAspectRatio(16.f / 9.f);
    PC->bAutoManageActiveCameraTarget = false;
    PC->SetViewTarget(Camera);
    SetView(Index);
    if (!IsRunningGame())
    {
        SetActorTickEnabled(false);
        return;
    }

    // Keep PIE and the editor's own scalability settings untouched.
    Scalability::FQualityLevels Quality;
    Quality.SetFromSingleQualityLevel(1);
    Quality.ResolutionQuality = 100;
    Scalability::SetQualityLevels(Quality, true);
    if (Task == TEXT("View") || Task == TEXT("Tour"))
    {
        SetActorTickEnabled(Task == TEXT("Tour"));
        return;
    }
    Output = OutputRoot() / Task;
    IFileManager::Get().MakeDirectory(*Output, true);
    if (Task == TEXT("Stills")) SetShot();
    else if (Task != TEXT("Movie") && Task != TEXT("Perf"))
    {
        Finish(false);
        return;
    }
    LogSettings();
    UE_LOG(LogTemp, Display, TEXT("[A0] tracingMaxKm=%.2f shadowMaxKm=%.2f stop=%.3f"),
        Cloud->TracingMaxDistance, Cloud->ShadowTracingDistance, Cloud->StopTracingTransmittanceThreshold);
    UE_LOG(LogTemp, Display, TEXT("[A0] start task=%s mode=%s fixedDt=%.6f sun=%s base=%.2f height=%.2f samples=%.1f shadow=%.1f"),
        *Task, *Mode, FApp::GetFixedDeltaTime(), *Sun->GetActorRotation().ToString(),
        Cloud->LayerBottomAltitude, Cloud->LayerHeight, Cloud->ViewSampleCountScale, Cloud->ShadowViewSampleCountScale);
}

bool AA0GameMode::ApplyMode()
{
    return G0Probe::Apply(*Cloud, Mode);
}

FString AA0GameMode::OutputRoot() const
{
    return A0::OutputRoot();
}

void AA0GameMode::SetView(int32 Index)
{
    Camera->SetActorTransform(A0::View(Index));
    Sun->SetActorRotation(FParse::Param(FCommandLine::Get(), TEXT("A0SunB")) ? A0::SunB : A0::SunA);
}

int32 AA0GameMode::ShotCount() const
{
    return UE_ARRAY_COUNT(Shots);
}

void AA0GameMode::SetShot()
{
    const FShot& Shot = Shots[ShotIndex];
    if (!G0Probe::Apply(*Cloud, Shot.Shape))
    {
        Finish(false);
        return;
    }
    ShotFile = FString::Printf(TEXT("%s_%d_%s.png"), Shot.Shape, Shot.View, Shot.bSunB ? TEXT("B") : TEXT("A"));
    Camera->SetActorTransform(A0::View(Shot.View));
    Sun->SetActorRotation(Shot.bSunB ? A0::SunB : A0::SunA);
}

void AA0GameMode::Finish(bool bSuccess)
{
    SetActorTickEnabled(false);
    if (bSuccess)
    {
        UE_LOG(LogTemp, Display, TEXT("[A0] complete task=%s mode=%s"), *Task, *Mode);
    }
    else
    {
        UE_LOG(LogTemp, Error, TEXT("[A0] invalid setup or capture failure"));
    }
    if (IsRunningGame() && Task != TEXT("View"))
    {
        FPlatformMisc::RequestExitWithStatus(false, bSuccess ? 0 : 1);
    }
}

void AA0GameMode::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (Task == TEXT("View") || !Camera) return;
    if (Task == TEXT("Tour"))
    {
        const double Step = FMath::Min(GetWorld()->GetTimeSeconds() * 30., double(A0::Frames - 1));
        Camera->SetActorTransform(A0::Route(Step));
        if (Step == A0::Frames - 1) SetActorTickEnabled(false);
        return;
    }

    if (Frame == 2 && ShotIndex == 0)
    {
        const FIntPoint Size = GetWorld()->GetGameViewport()->Viewport->GetSizeXY();
        UE_LOG(LogTemp, Display, TEXT("[A0] viewport=%dx%d"), Size.X, Size.Y);
        if (Size != FIntPoint(1920, 1080))
        {
            Finish(false);
            return;
        }
    }
#if WITH_EDITOR
    // Includes native material variants loaded after the map.
    if (Frame == 4) FAssetCompilingManager::Get().FinishAllCompilation();
#endif
    if (Task == TEXT("Stills"))
    {
        if (Frame == 95)
        {
            const FString File = ShotFile;
            UE_LOG(LogTemp, Display, TEXT("[A0] shot=%s eye=%s sun=%s"), *File,
                *Camera->GetActorLocation().ToString(), *Sun->GetActorRotation().ToString());
            FScreenshotRequest::RequestScreenshot(Output / File, false, false);
        }
        if (++Frame == 100)
        {
            if (++ShotIndex == ShotCount()) Finish(true);
            else SetShot();
            Frame = 0;
        }
        return;
    }

    if (Task == TEXT("Movie"))
    {
        const int32 Step = Frame++ - 120;
        if (Step >= 0 && Step < A0::Frames)
        {
            Camera->SetActorTransform(A0::Route(Step));
            FScreenshotRequest::RequestScreenshot(Output / FString::Printf(TEXT("%04d.png"), Step), false, false);
        }
        if (Step == A0::Frames + 5) Finish(true);
        return;
    }
#if CSV_PROFILER
    // Each run has an entire warm-up flight followed by the measured one.
    // Record both with pre/post roll to retain startup and delayed GPU results.
    constexpr int32 Lead = 64;
    constexpr int32 Count = Lead + 6 * A0::Frames;
    if (Frame == 8)
    {
        FCsvProfiler::Get()->BeginCapture(Count + 28, Output, Mode + TEXT(".csv"));
    }
    const int32 Flight = Frame - Lead;
    if (Flight >= 0 && Frame < Count)
    {
        Camera->SetActorTransform(A0::Route(Flight % A0::Frames));
        if (Flight % A0::Frames == 0)
        {
            UE_LOG(LogTemp, Display, TEXT("[A0] frame=%d run=%d %s"), Frame, Flight / (2 * A0::Frames) + 1,
                (Flight / A0::Frames) % 2 == 0 ? TEXT("warmup") : TEXT("measure"));
        }
    }
    CSV_CUSTOM_STAT(A0, Frame, Frame, ECsvCustomStatOp::Set);
    if (++Frame >= Count + 64 && !FCsvProfiler::IsCapturing() && !FCsvProfiler::Get()->IsWritingFile())
    {
        Finish(IFileManager::Get().FileExists(*(Output / (Mode + TEXT(".csv")))));
    }
#else
    Finish(false);
#endif
}
