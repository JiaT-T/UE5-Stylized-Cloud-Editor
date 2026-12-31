#pragma once
#include "CloudStudio.h"
#include "Editor.h"
#include "Editor/Transactor.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/CommandLine.h"
#include "AssetCompilingManager.h"
#include "Components/VolumetricCloudComponent.h"
#include "ScopedTransaction.h"
#include "Misc/Crc.h"
#include "RHICommandList.h"
#include "FileHelpers.h"
#include "ToolMenus.h"

class FCloudDriver
{
public:
    virtual ~FCloudDriver()=default;
    virtual bool Run()=0;
    const bool bG3=FParse::Param(FCommandLine::Get(),TEXT("G3Check"));
    const TCHAR* Gate=bG3 ? TEXT("G3") : TEXT("G2");
    TSharedPtr<SCloudStudio> Studio;
    FString Folder;
    int32 Wait=0, Frame=-1;
    FVector2D Previous=FVector2D::ZeroVector;
    bool bHeld=false, bFailed=false;
    bool Check(bool Ok,const TCHAR* What)
    {
        if (!Ok)
        {
            UE_LOG(LogTemp,Error,TEXT("[%s] FAIL frame=%d %s"),Gate,Frame,What);
            bFailed=true;
        }
        return Ok;
    }

    bool End()
    {
        UE_LOG(LogTemp,Display,TEXT("[%s] CHECK %s frame=%d"),Gate,bFailed ? TEXT("FAIL") : TEXT("PASS"),Frame);
        if (Studio)
        {
            Studio->Model->OnPreview=nullptr;
            Studio->Model->OnDrawn=nullptr;
            Studio->Close();
            Studio.Reset();
        }
        FPlatformMisc::RequestExit(false);
        return false;
    }

    bool ReadWindow(TArray<FColor>& Pixels,FIntVector& Size)
    {
        if (!Check(FSlateApplication::Get().TakeScreenshot(Studio.ToSharedRef(),Pixels,Size),TEXT("Slate screenshot"))) return false;
        for (auto& P:Pixels) P.A=255;
        return true;
    }

    void Shot(FString Name)
    {
        TArray<FColor> Pixels;
        FIntVector Size;
        if (!ReadWindow(Pixels,Size)) return;
        TArray64<uint8> Png;
        FImageUtils::PNGCompressImageArray(Size.X,Size.Y,Pixels,Png);
        Check(FFileHelper::SaveArrayToFile(Png,*(Folder/(Name+TEXT(".png")))),TEXT("save shot"));
        UE_LOG(LogTemp,Display,TEXT("[%s] capture %s %dx%d"),Gate,*Name,Size.X,Size.Y);
    }

    enum class EInput { Down,Move,Up,Wheel };
    void Send(TSharedPtr<SWidget> Widget,FVector2D Screen,EInput Input,FKey Key=EKeys::LeftMouseButton)
    {
        auto& App=FSlateApplication::Get();
        // -RenderOffscreen uses FNullCursor. Keep its synthetic hover events aligned.
        App.SetCursorPos(Screen);
        const auto Window=App.FindWidgetWindow(Studio.ToSharedRef());
        if (!Check(Widget && Window,TEXT("widget window"))) return;
        auto Path=App.LocateWindowUnderMouse(Screen,{Window.ToSharedRef()},false,0);
        if (!Check(Path.IsValid() && Path.ContainsWidget(Widget.Get()),TEXT("pointer hit test"))) return;
        if (Input==EInput::Down) bHeld=true;
        if (Input==EInput::Up) bHeld=false;
        TSet<FKey> Buttons;
        if (bHeld) Buttons.Add(Key);
        FPointerEvent Event(FSlateApplication::CursorPointerIndex,Screen,Previous,Buttons,
            Input==EInput::Move ? EKeys::Invalid : Key,Input==EInput::Wheel ? 1.f : 0.f,FModifierKeysState());
        if (Input==EInput::Down) App.RoutePointerDownEvent(Path,Event);
        else if (Input==EInput::Move) App.RoutePointerMoveEvent(Path,Event,false);
        else if (Input==EInput::Wheel) App.RouteMouseWheelOrGestureEvent(Path,Event);
        else App.RoutePointerUpEvent(Path,Event);
        Previous=Screen;
    }

    void Point(FVector2f World,EInput Input)
    {
        FVector2D Pixel;
        if (Check(Studio->Pad->Screen(World,Pixel),TEXT("workplane projection")))
            Send(Studio->Pad,Pixel,Input);
    }

    void Button(FName Name,EInput Input,float Fraction=.5f)
    {
        auto W=Studio->Control(Name);
        if (!Check(W.IsValid() && W->IsEnabled(),TEXT("control disabled or missing"))) return;
        const auto& Geo=W->GetCachedGeometry();
        const auto P=Geo.LocalToAbsolute(Geo.GetLocalSize()*FVector2D(Fraction,.5));
        if (Input==EInput::Down)
        {
            UE_LOG(LogTemp,Display,TEXT("[%s] press %s frame=%d"),Gate,*Name.ToString(),Frame);
            Send(W,P,EInput::Move);
        }
        if (Input==EInput::Up) Send(W,P,EInput::Move);
        Send(W,P,Input);
    }

    bool Tick(float)
    {
        if (++Wait>6000) {Check(false,TEXT("timeout")); return End();}
        if (!Studio)
        {
            if (!GEditor || Wait<45) return true;
            const bool bRun=bG3 || FParse::Param(FCommandLine::Get(),TEXT("G2Check"));
            if (!bRun) { CloudStudio::Open(); return false; }
            auto* World=GEditor->GetEditorWorldContext().World();
            if (!World) return true;
            auto Map=World->GetOutermost()->GetName();
            if (!(bG3 ? (Map.StartsWith(TEXT("/Game/Examples/G3_")) || Map.StartsWith(TEXT("/Game/Developers/G3_"))) : Map==TEXT("/Game/Examples/G2"))) return true;
            if (!Check(FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")),TEXT("automation requires offscreen"))) return End();
            FString Id;
            FParse::Value(FCommandLine::Get(),bG3 ? TEXT("G3Run=") : TEXT("G2Run="),Id);
            if (!Check(!Id.IsEmpty() && FPaths::MakeValidFileName(Id)==Id && !Id.Contains(TEXT("..")),TEXT("run id"))) return End();
            Folder=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/Gate/Id/TEXT("UI"));
            IFileManager::Get().MakeDirectory(*Folder,true);
            FAssetCompilingManager::Get().FinishAllCompilation();
            Studio=CloudStudio::Open(true);
            if (!Check(Studio && Studio->Model->Ready(),TEXT("open canvas"))) return End();
            return true;
        }
        ++Frame;
        if (bFailed || !Check(Studio->Model->Ready(),TEXT("layer"))) return End();
        return Run();
    }


    // Never capture pixels during this pass. The test polls one GPU fence
    // behind each editor view render that consumes a new preview.
    struct FCompletion
    {
        FGPUFenceRHIRef Fence=RHICreateGPUFence(TEXT("G2EditorPreview"));
        TAtomic<bool> Queued{false};
    };
    struct FSample
    {
        FCloudUpdateTime Geometry;
        int32 Tick, Draw=-1;
        double Input, Cpu, ObservedMs=0;
        TSharedPtr<FCompletion,ESPMode::ThreadSafe> Completion;
    };
    TArray<FSample> Samples;
    int32 Submitted=0, Complete=0, Inputs=0;
    double StartTime=0;

    void AfterDraw()
    {
        if (Submitted>=Samples.Num()) return;
        auto Signal=MakeShared<FCompletion,ESPMode::ThreadSafe>();
        while (Submitted<Samples.Num())
        {
            auto& Item=Samples[Submitted++];
            Item.Completion=Signal;
            Item.Draw=Frame;
        }
        ENQUEUE_RENDER_COMMAND(G2AfterVolume)([Signal](FRHICommandListImmediate& RHICmdList)
        {
            RHICmdList.WriteGPUFence(Signal->Fence);
            Signal->Queued.Store(true);
        });
    }

    bool Performance()
    {
        auto& S=*Studio->Model;
        while (Complete<Submitted)
        {
            auto& Item=Samples[Complete];
            auto& Signal=*Item.Completion;
            if (!Signal.Queued.Load() || Signal.Fence->NumPendingWriteCommands.GetValue() ||
                !Signal.Fence->Poll()) break;
            Item.ObservedMs=1000.*(FPlatformTime::Seconds()-Item.Input);
            Item.Completion.Reset();
            ++Complete;
        }
        if (Frame>80 && Frame%140==0)
        {
            const auto* Signal=Complete<Submitted ? Samples[Complete].Completion.Get() : nullptr;
            UE_LOG(LogTemp,Display,TEXT("[%s] tick=%d samples=%d drawn=%d completed=%d queued=%d pending=%d poll=%d"),Gate,
                Frame,Samples.Num(),Submitted,Complete,Signal ? int(Signal->Queued.Load()) : -1,
                Signal ? Signal->Fence->NumPendingWriteCommands.GetValue() : -1,
                Signal && Signal->Queued.Load() ? int(Signal->Fence->Poll()) : -1);
        }
        if (Frame==80)
        {
            StartTime=FPlatformTime::Seconds();
            auto& Cam=Studio->Pad->Camera();
            UE_LOG(LogTemp,Display,TEXT("[%s] idle realtime=%d override=%s"),Gate,int(Cam.IsRealtime()),
                Cam.IsRealtimeOverrideSet() ? *Cam.GetRealtimeOverrideMessage().ToString() : TEXT("none"));
            S.OnPreview=[this](double Input,double Cpu)
            {
                auto& Item=Samples.AddDefaulted_GetRef();
                Item.Tick=Frame;
                Item.Input=Input;
                Item.Cpu=Cpu;
                Item.Geometry=Studio->Model->Layer->UpdateTime();
            };
            S.OnDrawn=[this]{AfterDraw();};
            for (auto Name:{TEXT("r.VolumetricRenderTarget.Mode"),TEXT("r.VolumetricRenderTarget.UpsamplingMode"),
                TEXT("r.VolumetricCloud.ViewRaySampleMaxCount"),TEXT("r.VolumetricCloud.Shadow.ViewRaySampleMaxCount"),
                TEXT("r.VolumetricCloud.SampleMinCount"),TEXT("r.ScreenPercentage"),TEXT("sg.EffectsQuality")})
            {
                auto* CVar=IConsoleManager::Get().FindConsoleVariable(Name);
                if (CVar) UE_LOG(LogTemp,Display,TEXT("[%s] %s=%s"),Gate,Name,*CVar->GetString());
            }
            const FVector2D Size=Studio->Pad->GetCachedGeometry().GetLocalSize();
            UE_LOG(LogTemp,Display,TEXT("[%s] viewport %.0fx%.0f mask=%d"),Gate,Size.X,Size.Y,CloudMask::Side);
        }
        const int32 Stroke=(Frame-80)/72;
        const int32 K=(Frame-80)%72;
        if (bG3 && Frame>=80 && Stroke<6 && K<=60)
        {
            // Drag the same knot of the saved ring in alternating directions.
            const FVector2f A(1330,-1730), B(1930,-2090);
            const float T=K/60.f;
            const auto P=FMath::Lerp(A,B,(Stroke%2) ? 1.f-T : T)+FVector2f(120,210)*FMath::Sin(T*PI);
            Point(P,K==0 ? EInput::Down : K==60 ? EInput::Up : EInput::Move);
            Check(S.Knot==2 && S.Selected() && S.Selected()->Ribbon.Points.Num()==7,TEXT("timed knot"));
            Inputs++;
        }
        else if (Frame>=80 && Stroke<6 && K<=60)
        {
            if (!K)
            {
                if (Stroke<2) S.StartGroup();
                S.Tool=(Stroke==3 || Stroke==5) ? ECloudTool::Erase : ECloudTool::Draw;
                S.Radius=Stroke<2 ? 1190 : (S.Tool==ECloudTool::Erase ? 420 : 770);
            }
            const float T=K/60.f;
            const FVector2f Pos(-880.f+T*1760.f, (Stroke ? 1450.f : -1450.f)
                + 430.f*FMath::Sin(6.28f*T+Stroke)+80.f*Stroke);
            Point(Pos,K==0 ? EInput::Down : K==60 ? EInput::Up : EInput::Move);
            Inputs++;
        }
        if (Frame>520 && Complete==Samples.Num())
        {
            Check(S.Layer->Drawing.Groups.Num()==(bG3 ? 1 : 2) && Complete>40,TEXT("timed interactive previews"));
            FString Csv=TEXT("update,submit_tick,view_tick,input_ms,cpu_raster_bind_ms,input_gpu_observed_ms,segments,sample_ms,raster_ms,combine_ms,pack_upload_bind_ms\n");
            for (int I=0;I<Complete;I++)
            {
                const auto& X=Samples[I];
                Csv+=FString::Printf(TEXT("%d,%d,%d,%.4f,%.4f,%.4f,%d,%.4f,%.4f,%.4f,%.4f\n"),I,X.Tick,X.Draw,
                    1000.*(X.Input-StartTime),X.Cpu,X.ObservedMs,X.Geometry.Segments,
                    X.Geometry.SampleMs,X.Geometry.RasterMs,X.Geometry.UnionMs,X.Geometry.UploadMs);
            }
            Check(FFileHelper::SaveStringToFile(Csv,*(Folder/TEXT("preview.csv")),
                FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM),TEXT("metrics"));
            UE_LOG(LogTemp,Display,TEXT("[%s] inputs=%d previews=%d GPU completed=%d"),Gate,Inputs,Samples.Num(),Complete);
            return End();
        }
        if (Frame>750) {Check(false,TEXT("GPU timeout"));return End();}
        return true;
    }


    TUniquePtr<FArchive> Stream;
    int32 Written=0;
    void Capture(int32 N)
    {
        if (!Stream) Stream.Reset(IFileManager::Get().CreateFileWriter(*(Folder/TEXT("window.bgra"))));
        TArray<FColor> Pixels;
        FIntVector Size;
        if (!Check(Stream.IsValid(),TEXT("window stream")) || !ReadWindow(Pixels,Size)) return;
        if (!Check(Size.X==1920 && Size.Y==1080 && Pixels.Num()==1920*1080,TEXT("native size"))) return;
        Stream->Serialize(Pixels.GetData(),Pixels.Num()*sizeof(FColor));
        Check(!Stream->IsError() && Written++==N,TEXT("continuous capture"));
    }

    void Click(int N,int Start,FName Name,float Fraction=.5f)
    {
        if (N==Start) Button(Name,EInput::Down,Fraction);
        if (N==Start+6) Button(Name,EInput::Up,Fraction);
    }

    void Trace(int N,int Start,int Length,FVector2f A,FVector2f B,FVector2f C)
    {
        const int K=N-Start;
        if (K<0 || K>Length) return;
        const float T=float(K)/Length;
        const auto P=FMath::Lerp(FMath::Lerp(A,B,T),FMath::Lerp(B,C,T),T);
        Point(P,!K ? EInput::Down : K==Length ? EInput::Up : EInput::Move);
    }

};
