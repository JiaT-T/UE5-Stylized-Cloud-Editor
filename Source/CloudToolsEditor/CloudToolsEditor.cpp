#include "A0Path.h"
#include "G1Views.h"
#include "CloudLayerActor.h"
#include "Engine/Texture2D.h"
#include "G0Probe.h"
#include "AssetCompilingManager.h"
#include "Components/VolumetricCloudComponent.h"
#include "Editor.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"
#include "ImageUtils.h"
#include "LevelEditorViewport.h"
#include "Materials/MaterialInterface.h"
#include "Modules/ModuleManager.h"
#include "UnrealClient.h"

namespace
{
// Read the *reopened* texture source, independently of the generator.
bool ProbeMask(const TCHAR* Shape, bool bCentre, bool bCorner, bool bMinusX)
{
    const FString Path = FString::Printf(TEXT("/StylizedCloud/G0/T_%s.T_%s"), Shape, Shape);
    auto* T = LoadObject<UTexture2D>(nullptr, *Path);
    TArray64<uint8> Pixels;
    if (!T || T->SRGB || T->AddressX != TA_Clamp || T->AddressY != TA_Clamp
        || T->Source.GetFormat() != TSF_G8 || T->Source.GetSizeX() != 256 || T->Source.GetSizeY() != 256
        || !T->Source.GetMipData(Pixels, 0) || Pixels.Num() != 65536) return false;

    for (int32 I = 0; I < 256; ++I)
    {
        if (Pixels[I] || Pixels[255 * 256 + I] || Pixels[I * 256] || Pixels[I * 256 + 255]) return false;
    }
    auto Hit = [&Pixels](double X, double Y)
    {
        return Pixels[FMath::FloorToInt((Y + 4.) * 32.) * 256 + FMath::FloorToInt((X + 4.) * 32.)] >= 128;
    };
    const bool bOk = Hit(0,0) == bCentre && Hit(1.75,1.75) == bCorner && Hit(-2.1,0) == bMinusX
        && Hit(1.7,0) && !Hit(3.6,0) && !Hit(0,-3.6);
    UE_LOG(LogTemp, Display, TEXT("[T02] %s G8 256x256 linear clamp border=0 hits(0,0;1.75,1.75;-2.1,0;1.7,0;3.6,0;0,-3.6)=%d%d%d%d%d%d pass=%d"),
        Shape, Hit(0,0), Hit(1.75,1.75), Hit(-2.1,0), Hit(1.7,0), Hit(3.6,0), Hit(0,-3.6), bOk);
    return bOk;
}

bool SaveView(FViewport* Viewport, const TCHAR* Mode, const TCHAR* Gate = TEXT("G0"))
{
    TArray<FColor> Pixels;
    if (!GetViewportScreenShot(Viewport, Pixels)) return false;
    FIntPoint Size = Viewport->GetSizeXY();
    for (auto& Pixel : Pixels) Pixel.A = 255;
    TArray64<uint8> Png;
    FImageUtils::PNGCompressImageArray(Size.X, Size.Y, Pixels, Png);
    const FString Directory = A0::OutputRoot(Gate) / TEXT("Editor");
    IFileManager::Get().MakeDirectory(*Directory, true);
    const FString File = Directory / (FString(Mode) + TEXT(".png"));
    UE_LOG(LogTemp, Display, TEXT("[T01] viewport=%dx%d %s"), Size.X, Size.Y, *File);
    return FFileHelper::SaveArrayToFile(Png, *File);
}
}

// Test host only. Running the editor normally never executes the test or exits.
class FCloudToolsEditorModule : public IModuleInterface
{
    FTSTicker::FDelegateHandle Handle;
    int32 Frame = 0;
    int32 Wait = 0;

    static bool End(bool bOk)
    {
        UE_LOG(LogTemp, Display, TEXT("[T01] EditorCheck %s"), bOk ? TEXT("PASS") : TEXT("FAIL"));
        FPlatformMisc::RequestExitWithStatus(false, bOk ? 0 : 1);
        return false;
    }

    // Exercise normal reflected property change notification. Never call Apply from the test.
    bool TickG1(UWorld* World, FLevelEditorViewportClient* View)
    {
        TActorIterator<ACloudLayerActor> It(World);
        if (!It || !It->Target) return End(false);
        ACloudLayerActor* Actor = *It;
        auto* Layer = Actor->Target->FindComponentByClass<UVolumetricCloudComponent>();
        if (!Layer) return End(false);
        constexpr int32 Dwell = 80;
        constexpr const TCHAR* Names[] = {TEXT("Default"), TEXT("Thin"), TEXT("NoCloud"), TEXT("Restored")};
        const int32 Step = Frame / Dwell;
        if (Frame == 0)
        {
            View->SetRealtime(true);
            View->SetGameView(true);
            View->SetViewLocation(G1Views::Eye(5).GetLocation());
            View->SetViewRotation(G1Views::Eye(5).Rotator());
            const FIntPoint Size = View->Viewport->GetSizeXY();
            View->ViewFOV = FMath::RadiansToDegrees(2.f * FMath::Atan(
                FMath::Tan(FMath::DegreesToRadians(G1Views::Fov(5) * .5f)) * Size.X/Size.Y * 9.f/16.f));
        }
        if (Frame % Dwell == 0)
        {
            if (Step > 0)
            {
                const FName Member = Step == 1 ? GET_MEMBER_NAME_CHECKED(ACloudLayerActor, ThicknessKm)
                                               : GET_MEMBER_NAME_CHECKED(ACloudLayerActor, Style);
                auto* Prop = Actor->GetClass()->FindPropertyByName(Member);
                if (!Prop) return End(false);
                Actor->PreEditChange(Prop);
                if (Step == 1) Actor->ThicknessKm = 1.2f;
                if (Step == 2) Actor->Style.Density = 0.f;
                if (Step == 3)
                {
                    Actor->ThicknessKm = 2.56f;
                    Actor->Style.Density = 1.f;
                }
                FPropertyChangedEvent Event(Prop, EPropertyChangeType::ValueSet);
                Actor->PostEditChangeProperty(Event);
            }
            FAssetCompilingManager::Get().FinishAllCompilation();
            float Density = -1.f;
            UTexture* Mask = nullptr;
            auto* MI = Layer->GetMaterial();
            if (!MI || !MI->GetScalarParameterValue(FMaterialParameterInfo(TEXT("Density")), Density)
                || !MI->GetTextureParameterValue(FMaterialParameterInfo(TEXT("Footprint")), Mask)) return End(false);
            UE_LOG(LogTemp,Display,TEXT("[G1Editor] %s material=%s mask=%s height=%.2f density=%.2f visible=%d"),
                Names[Step],*GetNameSafe(MI),*GetNameSafe(Mask),Layer->LayerHeight,Density,Layer->IsVisible());
            if (Mask != Actor->Shape.Mask || !FMath::IsNearlyEqual(Actor->ThicknessKm,Layer->LayerHeight)
                || Actor->Style.Density != Density || Layer->IsVisible() != (Step != 2)) return End(false);
        }
        View->Invalidate();
        if (Frame % Dwell == Dwell - 1 && !SaveView(View->Viewport, Names[Step], TEXT("G1"))) return End(false);
        if (++Frame == UE_ARRAY_COUNT(Names) * Dwell) return End(true);
        return true;
    }

    bool Tick(float)
    {
        if (++Wait > 1800) return End(false);
        if (!GEditor) return true;
        UWorld* World = GEditor->GetEditorWorldContext().World();
        const bool bG1 = FParse::Param(FCommandLine::Get(), TEXT("G1EditorCheck"));
        if (!World || World->GetOutermost()->GetName() != (bG1 ? TEXT("/Game/Examples/G1") : TEXT("/Game/Examples/A0"))) return true;
        FLevelEditorViewportClient* View = nullptr;
        for (auto* Candidate : GEditor->GetLevelViewportClients())
        {
            if (Candidate->IsPerspective() && Candidate->Viewport && Candidate->Viewport->GetSizeXY().X >= 320)
            {
                View = Candidate;
                break;
            }
        }
        if (!View) return true;
        if (bG1) return TickG1(World, View);
        if (Frame == 0)
        {
            if (!ProbeMask(TEXT("Circle"), true, false, true)
                || !ProbeMask(TEXT("Square"), true, true, false)
                || !ProbeMask(TEXT("Arc"), false, true, false)) return End(false);
            View->SetRealtime(true);
            View->SetGameView(true);
            View->SetViewLocation(A0::View(3).GetLocation());
            View->SetViewRotation(A0::View(3).Rotator());
            // Keep the vertical framing when the editor docks make the viewport wide.
            const FIntPoint Size = View->Viewport->GetSizeXY();
            const float Ratio = float(Size.X) / FMath::Max(1, Size.Y);
            View->ViewFOV = FMath::RadiansToDegrees(2.f * FMath::Atan(
                FMath::Tan(FMath::DegreesToRadians(A0::Fov * .5f)) * Ratio * 9.f / 16.f));
        }
        constexpr const TCHAR* Modes[] = {TEXT("None"), TEXT("Native"), TEXT("Circle"), TEXT("Square"), TEXT("Arc")};
        constexpr int32 Dwell = 70;
        const TCHAR* Mode = Modes[Frame / Dwell];
        if (Frame % Dwell == 0)
        {
            const FString Command = FString(TEXT("Cloud.G0 ")) + Mode;
            if (!IConsoleManager::Get().ProcessUserConsoleInput(*Command, *GLog, World)) return End(false);
            FAssetCompilingManager::Get().FinishAllCompilation();
            TActorIterator<AVolumetricCloud> It(World);
            if (!It) return End(false);
            auto* Layer = It->FindComponentByClass<UVolumetricCloudComponent>();
            if (!Layer) return End(false);
            const FString Active = GetPathNameSafe(Layer->GetMaterial());
            const FString Case = Mode;
            if (Layer->IsVisible() != (Case != TEXT("None"))) return End(false);
            if (Case == TEXT("Native") && Active != G0Probe::Native) return End(false);
            if (Case != TEXT("Native") && Case != TEXT("None") && !Active.EndsWith(TEXT(".MI_") + Case))
            {
                return End(false);
            }
        }
        View->Invalidate();
        if (Frame % Dwell == Dwell - 1 && !SaveView(View->Viewport, Mode)) return End(false);
        if (++Frame == UE_ARRAY_COUNT(Modes) * Dwell) return End(true);
        return true;
    }

public:
    void StartupModule() override
    {
        if (GIsEditor && !IsRunningCommandlet() && (FParse::Param(FCommandLine::Get(), TEXT("A0EditorCheck"))
            || FParse::Param(FCommandLine::Get(), TEXT("G1EditorCheck"))))
        {
            Handle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this, &FCloudToolsEditorModule::Tick));
        }
    }
    void ShutdownModule() override
    {
        FTSTicker::GetCoreTicker().RemoveTicker(Handle);
    }
};

IMPLEMENT_MODULE(FCloudToolsEditorModule, CloudToolsEditor)
