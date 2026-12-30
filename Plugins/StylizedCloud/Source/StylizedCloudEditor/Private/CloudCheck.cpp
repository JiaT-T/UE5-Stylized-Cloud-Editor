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

namespace
{
class FCloudCheck
{
public:
    TSharedPtr<SCloudStudio> Studio;
    FString Folder;
    int32 Wait=0, Frame=-1;
    FVector2D Previous=FVector2D::ZeroVector;
    bool bHeld=false, bFailed=false;
    bool Check(bool Ok,const TCHAR* What)
    {
        if (!Ok)
        {
            UE_LOG(LogTemp,Error,TEXT("[G2] FAIL frame=%d %s"),Frame,What);
            bFailed=true;
        }
        return Ok;
    }

    bool End()
    {
        UE_LOG(LogTemp,Display,TEXT("[G2] CHECK %s frame=%d"),bFailed ? TEXT("FAIL") : TEXT("PASS"),Frame);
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
        UE_LOG(LogTemp,Display,TEXT("[G2] capture %s %dx%d"),*Name,Size.X,Size.Y);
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
            UE_LOG(LogTemp,Display,TEXT("[G2] press %s frame=%d"),*Name.ToString(),Frame);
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
            const bool bRun=FParse::Param(FCommandLine::Get(),TEXT("G2Check"));
            if (!bRun) { CloudStudio::Open(); return false; }
            auto* World=GEditor->GetEditorWorldContext().World();
            if (!World || World->GetOutermost()->GetName()!=TEXT("/Game/Examples/G2")) return true;
            if (!Check(FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")),TEXT("automation requires offscreen"))) return End();
            FString Id;
            FParse::Value(FCommandLine::Get(),TEXT("G2Run="),Id);
            if (!Check(!Id.IsEmpty() && FPaths::MakeValidFileName(Id)==Id && !Id.Contains(TEXT("..")),TEXT("run id"))) return End();
            Folder=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("G2")/Id/TEXT("UI"));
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


    void Geometry()
    {
        auto& S=*Studio->Model;
        FVector Hit;
        Check(!FCloudViewClient::Intersect({0,0,0},{1,0,0},100,Hit) &&
            !FCloudViewClient::Intersect({0,0,200},{0,0,1},100,Hit) &&
            FCloudViewClient::Intersect({0,0,0},{0,0,1},100,Hit) && Hit.Z==100 &&
            !S.Inside({4000,0}) && !S.Inside({0,-4100}),TEXT("parallel, behind and border"));
        FVector2D P;
        FVector2f M(0,0);
        const auto& Geo=Studio->Pad->GetCachedGeometry();
        Check(Studio->Pad->Screen({-320,1100},P) &&
            Studio->Pad->Camera().Hit(Geo.AbsoluteToLocal(P),Geo.GetLocalSize(),M) &&
            M.Equals({-320,1100},.1f),TEXT("world to screen to metres"));
        FCloudDrawing D;
        auto& Pen=D.Add({0,0}).Strokes.AddDefaulted_GetRef();
        Pen.Radius=250;
        Pen.Seed=15;
        Pen.Knots={{0,-2000},{0,2000}};
        TArray<uint8> A,B;
        CloudMask::Raster(D,8000,A);
        Pen.Knots.Reset();
        for (int I=0;I<=80;I++) Pen.Knots.Add({0,-2000.f+50.f*I});
        CloudMask::Raster(D,8000,B);
        int Diff=0, Gaps=0;
        for (int I=0;I<A.Num();I++) Diff=FMath::Max(Diff,FMath::Abs(int(A[I])-int(B[I])));
        for (int I=256;I<768;I++) if (!B[I*1024+512] || !A[I*1024+512]) ++Gaps;
        Check(Diff<=1 && Gaps==0,TEXT("distance resampling"));
        UE_LOG(LogTemp,Display,TEXT("[G2] 4000m 2 vs 81 points: maxDelta=%d holes=%d ray=%.3f,%.3f"),Diff,Gaps,M.X,M.Y);
        CloudMask::Raster(D,8000,A);
        Check(A==B,TEXT("repeat full mask"));
        Pen.Knots={{0,-2000},{0,2000}};
        Pen.Breaks={1};
        CloudMask::Raster(D,8000,A);
        Check(!A[512*1024+512] && A[256*1024+512] && A[768*1024+512],TEXT("pen lift"));
    }


    struct FState { uint32 Source, Mask; };
    TArray<FState> States;
    int32 BaseCount=0;
    TArray<uint8> IsolatedA;

    void Inspect(int32 Step,const TCHAR* Phase,bool bRecord)
    {
        auto& S=*Studio->Model;
        auto* Layer=S.Layer.Get();
        auto& D=Layer->Drawing;
        FState Now{D.Digest(),Layer->MaskDigest()};
        TArray<uint8> Image;
        bool bHas=CloudMask::Raster(D,Layer->WidthM(),Image);
        Check(bHas==Layer->HasCoverage() && Now.Mask==FCrc::MemCrc32(Image.GetData(),Image.Num()),TEXT("mask rebuild"));
        Check(Layer->Style.Seed==2 && Layer->Style.Density==1.f,TEXT("style stable"));
        if (bRecord) States.Add(Now);
        Check(States.IsValidIndex(Step) && States[Step].Source==Now.Source &&
            States[Step].Mask==Now.Mask,TEXT("source + derived CRC after history"));
        if (Step==1 && bRecord) IsolatedA=Image;
        if (Step>0 && D.Groups.Num())
        {
            auto Solo=D;
            Solo.Groups.SetNum(1);
            TArray<uint8> Left;
            CloudMask::Raster(Solo,Layer->WidthM(),Left);
            Check(Left==IsolatedA,TEXT("independent first group"));
            if (Step!=9) Check(FMemory::Memcmp(Image.GetData(),IsolatedA.GetData(),Image.Num()/2)==0,TEXT("negative Y unchanged"));
        }
        Check(GEditor->Trans->GetQueueLength()-GEditor->Trans->GetUndoCount()==BaseCount+Step,TEXT("one transaction"));
        UE_LOG(LogTemp,Display,TEXT("[G2] %s step=%02d source=%08x mask=%08x groups=%d selection=%d history=%d/%d"),
            Phase,Step,Now.Source,Now.Mask,D.Groups.Num(),S.Selection,
            GEditor->Trans->GetQueueLength()-BaseCount,GEditor->Trans->GetUndoCount());
    }

    void Edit(int I)
    {
        auto& S=*Studio->Model;
        auto& D=S.Layer->Drawing;
        auto Stroke=[&](ECloudTool Tool,FVector2f From,FVector2f To)
        {
            S.Tool=Tool;
            if (!Check(S.Begin(From),TEXT("begin edit"))) return;
            S.Drag((From+To)*.5f);
            S.Drag(To);
            S.End();
        };
        switch (I)
        {
        case 0:
            {
                Check(D.Groups.IsEmpty() && !S.Layer->HasCoverage(),TEXT("empty layer"));
                auto* Sentinel=NewObject<USceneComponent>(GetTransientPackage(),NAME_None,RF_Transactional);
                {
                    const FScopedTransaction Scope(TEXT("G2Other"),FText::FromString(TEXT("Other edit")),Sentinel);
                    Sentinel->Modify();
                    Sentinel->ComponentTags.Add(TEXT("Keep"));
                }
                BaseCount=GEditor->Trans->GetQueueLength();
                Check(!S.CanHistory(false),TEXT("guard unrelated entry"));
            }
            break;
        case 1: Stroke(ECloudTool::Draw,{0,-1700},{100,-1300}); break;
        case 2:
            S.StartGroup();
            Stroke(ECloudTool::Draw,{0,1300},{100,1900});
            Check(CloudMask::Pick(D,8000,{0,-1700})==1 && CloudMask::Pick(D,8000,{100,1900})==2 &&
                !CloudMask::Pick(D,8000,{0,0}),TEXT("two separated footprints"));
            break;
        case 3:
            S.Radius=440;
            S.Strength=1;
            Stroke(ECloudTool::Erase,{-500,1950},{450,1950});
            Check(!CloudMask::Pick(D,8000,{100,1900}) && CloudMask::Pick(D,8000,{0,1300})==2,TEXT("partial erase"));
            break;
        case 4:
            Stroke(ECloudTool::Move,{0,1300},{360,1500});
            Check(D.Find(2) && D.Find(2)->Centre.Equals({360,1500}),TEXT("move B"));
            break;
        case 5:
            Stroke(ECloudTool::Scale,{360,1500},{360,1850});
            Check(D.Find(2) && D.Find(2)->Scale>1.18f,TEXT("scale B"));
            break;
        case 6: case 7:
            S.Toggle();
            Check((S.Layer->MaskDigest()==States[1].Mask)==(I==6),TEXT("disable/enable B"));
            break;
        case 8:
            S.Radius=510;
            Stroke(ECloudTool::Draw,{750,2000},{1000,2450});
            break;
        case 9:
            Stroke(ECloudTool::Move,{360,1500},{0,-1700});
            Check(D.Find(2) && D.Find(2)->Centre.Equals({0,-1700}) &&
                CloudMask::Pick(D,8000,{0,-1700},1)==1 && CloudMask::Pick(D,8000,{0,-1700},2)==2,
                TEXT("overlap and preferred selection"));
            break;
        case 10:
            S.Delete();
            Check(S.Layer->MaskDigest()==States[1].Mask && D.Groups.Num()==1,TEXT("A restored from overlap"));
            break;
        }
        Inspect(I,TEXT("edit"),true);
        if (I) Check(S.Layer->MaskDigest()!=States[I-1].Mask,TEXT("edit had effect"));
        if (I==10)
        {
            UE_LOG(LogTemp,Display,TEXT("[G2] T06 separate, partial erase, transform, toggle, overlap and delete: A mask=%08x restored=%08x"),States[1].Mask,States[10].Mask);
        }
    }


    bool Transactions()
    {
        auto& S=*Studio->Model;
        if (Frame==45)
        {
            auto* Menu=UToolMenus::Get()->FindMenu("LevelEditor.MainMenu.Tools");
            auto* Section=Menu ? Menu->FindSection("CloudTools") : nullptr;
            Check(Section && Section->FindEntry("CloudPainter"),TEXT("menu registration"));
            Geometry();
            UE_LOG(LogTemp,Display,TEXT("[G2] menu=%d width=%.0fm plane=%.0fm mask=%d"),
                int(Section && Section->FindEntry("CloudPainter")),S.Layer->WidthM(),S.Layer->PlaneCm()*.01,CloudMask::Side);
        }
        const int I=(Frame-50)/3;
        if (Frame>=50 && Frame<=140 && Frame%3==2)
        {
            if (I<=10) Edit(I);
            else
            {
                const bool bRedo=I>20;
                Check(S.CanHistory(bRedo),TEXT("expected cloud transaction"));
                S.History(bRedo);
                Inspect(bRedo ? I-20 : 20-I,bRedo ? TEXT("redo") : TEXT("undo"),false);
                if (I==20)
                {
                    S.History(false);
                    Check(!S.CanHistory(false) && GEditor->Trans->GetUndoContext().Context==TEXT("G2Other"),
                        TEXT("unrelated transaction retained"));
                    UE_LOG(LogTemp,Display,TEXT("[G2] undo stops on prior unrelated context %s"),
                        *GEditor->Trans->GetUndoContext().Context);
                }
            }
        }
        if (Frame==145)
        {
            S.StartGroup();
            Point({0,1000},EInput::Down);
        }
        if (Frame==148) Point({700,1600},EInput::Move);
        if (Frame==153)
        {
            Check(S.bDragging && S.Layer->MaskDigest()!=States[10].Mask,TEXT("preview draft"));
            const FKeyEvent Escape(EKeys::Escape,FModifierKeysState(),0,false,0,0);
            FSlateApplication::Get().ProcessKeyDownEvent(Escape);
            FSlateApplication::Get().ProcessKeyUpEvent(Escape);
            Check(!S.bDragging && !Studio->Pad->HasMouseCapture(),TEXT("Esc releases capture"));
        }
        if (Frame==154)
        {
            Point({700,1600},EInput::Up);
            Inspect(10,TEXT("Esc"),false);
            Check(!S.CanHistory(true) && GEditor->Trans->GetQueueLength()==BaseCount+10,TEXT("no history pollution"));
        }
        if (Frame==158)
        {
            auto* Volume=S.Layer->Target->FindComponentByClass<UVolumetricCloudComponent>();
            S.ShowPreview();
            Check(!Volume->IsVisible() && S.Layer->MaskDigest()==States[10].Mask,TEXT("hide preview only"));
            S.ShowPreview();
            Check(Volume->IsVisible(),TEXT("preview restored"));
            S.Selection=1;
            S.Delete();
            Check(S.Layer->Drawing.Groups.IsEmpty() && !S.Layer->HasCoverage() &&
                S.Layer->MaskDigest()==States[0].Mask && !Volume->IsVisible(),TEXT("no residue"));
            UE_LOG(LogTemp,Display,TEXT("[G2] last delete mask=%08x visible=%d"),S.Layer->MaskDigest(),Volume->IsVisible());
        }
        if (Frame==180)
        {
            Shot("Deleted");
            UE_LOG(LogTemp,Display,TEXT("[G2] T07 10 edits, 10 undo, 10 redo, Esc; original history preserved=%d"),
                int(GEditor->Trans->GetQueueLength()==BaseCount+11));
        }
        if (Frame==182 || Frame==187)
        {
            const FKeyEvent Key(Frame==182 ? EKeys::Z : EKeys::Y,
                FModifierKeysState(false,false,true,false,false,false,false,false,false),0,false,0,0);
            FSlateApplication::Get().ProcessKeyDownEvent(Key);
            FSlateApplication::Get().ProcessKeyUpEvent(Key);
            Check(S.Layer->MaskDigest()==States[Frame==182 ? 10 : 0].Mask,TEXT("Ctrl Z/Y"));
        }
        if (Frame==190)
        {
            FVector2D Center;
            if (!Check(Studio->Pad->Screen({0,0},Center),TEXT("navigation"))) return End();
            auto& Cam=Studio->Pad->Camera();
            const FVector Before=Cam.GetViewLocation();
            const auto Rot=Cam.GetViewRotation();
            Send(Studio->Pad,Center,EInput::Wheel,EKeys::MouseScrollUp);
            Check(!Cam.GetViewLocation().Equals(Before),TEXT("wheel zoom"));
            Send(Studio->Pad,Center,EInput::Down,EKeys::RightMouseButton);
            Send(Studio->Pad,Center+FVector2D(120,50),EInput::Move,EKeys::RightMouseButton);
            Send(Studio->Pad,Center+FVector2D(120,50),EInput::Up,EKeys::RightMouseButton);
            Check(!Cam.GetViewRotation().Equals(Rot),TEXT("orbit"));
            UE_LOG(LogTemp,Display,TEXT("[G2] Ctrl Z/Y, orbit yaw=%.2f camera displacement=%.0fcm"),
                Cam.GetViewRotation().Yaw,(Cam.GetViewLocation()-Before).Size());
        }
        if (Frame==202)
        {
            Geometry();
            S.Attach(nullptr);
            Check(!S.Begin({0,0}),TEXT("missing layer"));
            Button("Layer",EInput::Down);
            Button("Layer",EInput::Up);
            Check(S.Ready(),TEXT("reselect layer"));
        }
        if (Frame==222)
        {
            const FString Map=FPackageName::LongPackageNameToFilename(TEXT("/Game/Examples/A0"),FPackageName::GetMapPackageExtension());
            Check(FEditorFileUtils::LoadMap(Map,false,false) && !S.Layer.IsValid(),TEXT("switch to A0 and detach"));
            UE_LOG(LogTemp,Display,TEXT("[G2] switched to %s attached=%d"),
                *GEditor->GetEditorWorldContext().World()->GetName(),int(S.Layer.IsValid()));
            return End();
        }
        return true;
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
            UE_LOG(LogTemp,Display,TEXT("[G2] tick=%d samples=%d drawn=%d completed=%d queued=%d pending=%d poll=%d"),
                Frame,Samples.Num(),Submitted,Complete,Signal ? int(Signal->Queued.Load()) : -1,
                Signal ? Signal->Fence->NumPendingWriteCommands.GetValue() : -1,
                Signal && Signal->Queued.Load() ? int(Signal->Fence->Poll()) : -1);
        }
        if (Frame==80)
        {
            StartTime=FPlatformTime::Seconds();
            auto& Cam=Studio->Pad->Camera();
            UE_LOG(LogTemp,Display,TEXT("[G2] idle realtime=%d override=%s"),int(Cam.IsRealtime()),
                Cam.IsRealtimeOverrideSet() ? *Cam.GetRealtimeOverrideMessage().ToString() : TEXT("none"));
            S.OnPreview=[this](double Input,double Cpu)
            {
                auto& Item=Samples.AddDefaulted_GetRef();
                Item.Tick=Frame;
                Item.Input=Input;
                Item.Cpu=Cpu;
            };
            S.OnDrawn=[this]{AfterDraw();};
            for (auto Name:{TEXT("r.VolumetricRenderTarget.Mode"),TEXT("r.VolumetricRenderTarget.UpsamplingMode"),
                TEXT("r.VolumetricCloud.ViewRaySampleMaxCount"),TEXT("r.VolumetricCloud.Shadow.ViewRaySampleMaxCount"),
                TEXT("r.VolumetricCloud.SampleMinCount"),TEXT("r.ScreenPercentage"),TEXT("sg.EffectsQuality")})
            {
                auto* CVar=IConsoleManager::Get().FindConsoleVariable(Name);
                if (CVar) UE_LOG(LogTemp,Display,TEXT("[G2] %s=%s"),Name,*CVar->GetString());
            }
            const FVector2D Size=Studio->Pad->GetCachedGeometry().GetLocalSize();
            UE_LOG(LogTemp,Display,TEXT("[G2] viewport %.0fx%.0f mask=%d"),Size.X,Size.Y,CloudMask::Side);
        }
        const int32 Stroke=(Frame-80)/72;
        const int32 K=(Frame-80)%72;
        if (Frame>=80 && Stroke<6 && K<=60)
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
            Check(S.Layer->Drawing.Groups.Num()==2 && Complete>40,TEXT("timed interactive previews"));
            FString Csv=TEXT("update,submit_tick,view_tick,input_ms,cpu_raster_bind_ms,input_gpu_observed_ms\n");
            for (int I=0;I<Complete;I++)
            {
                const auto& X=Samples[I];
                Csv+=FString::Printf(TEXT("%d,%d,%d,%.4f,%.4f,%.4f\n"),I,X.Tick,X.Draw,
                    1000.*(X.Input-StartTime),X.Cpu,X.ObservedMs);
            }
            Check(FFileHelper::SaveStringToFile(Csv,*(Folder/TEXT("preview.csv")),
                FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM),TEXT("metrics"));
            UE_LOG(LogTemp,Display,TEXT("[G2] inputs=%d previews=%d GPU completed=%d"),Inputs,Samples.Num(),Complete);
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

    bool Film(bool bRecord)
    {
        auto& S=*Studio->Model;
        auto& D=S.Layer->Drawing;
        const int N=Frame-60;
        if (N<0) return true;
        if (N==0) Check(D.Groups.IsEmpty() && !S.Layer->HasCoverage(),TEXT("blank start"));
        if (N==21) Point({250,-1670},EInput::Move);
        Trace(N,30,36,{250,-1670},{480,-1330},{-130,-1010});
        Click(N,83,"Radius",.36f);
        Click(N,98,"Strength",.58f);
        Click(N,112,"Hardness",.38f);
        Trace(N,127,32,{-320,-1650},{-300,-2070},{-130,-2620});
        if (N==170)
        {
            Check(D.Groups.Num()==1 && D.Groups[0].Strokes.Num()==2 && S.Radius<850 &&
                S.Strength<.70f && S.Hardness<.45f,TEXT("first cloud and sliders"));
            States.Add({D.Digest(),S.Layer->MaskDigest()});
        }
        Click(N,179,"New");
        Click(N,194,"Radius",.54f);
        Click(N,207,"Strength",.84f);
        Trace(N,227,42,{100,1320},{480,1880},{-140,2620});
        if (N==284)
        {
            Check(D.Groups.Num()==2 && S.Selection==2 && S.Strength>.78f && S.Radius>1000 &&
                CloudMask::Pick(D,8000,{0,1320})==2,TEXT("new group"));
            States.Add({D.Digest(),S.Layer->MaskDigest()});
        }
        Click(N,293,"Beauty");
        if (N==327) Check(Studio->Pad->Camera().GetViewRotation().Pitch>0,TEXT("side view"));
        Click(N,342,"Top");
        Click(N,357,"Erase");
        Click(N,371,"Radius",.399f);
        Trace(N,388,35,{-830,2710},{-60,2920},{640,3070});
        if (N==441)
        {
            Check(S.Tool==ECloudTool::Erase && D.Groups.Num()==2 && D.Groups[1].Strokes.Last().bErase &&
                States[1].Mask!=S.Layer->MaskDigest() && !CloudMask::Pick(D,8000,{0,2550}) &&
                CloudMask::Pick(D,8000,{100,1320})==2,TEXT("partial erase B"));
        }
        Click(N,447,"Group1");
        if (N==456) Check(S.Selection==1,TEXT("list selects A"));
        Click(N,460,"Group2");
        Click(N,475,"Move");
        Trace(N,491,40,{100,1320},{-750,1310},{-1150,1610});
        if (N==540) Check(D.Find(2) && D.Find(2)->Centre.Equals({-1150,1610},20.f),TEXT("move B"));
        Click(N,549,"Scale");
        Trace(N,567,32,{-1150,1610},{-1150,1840},{-1150,2180});
        if (N==613)
        {
            Check(D.Find(2) && D.Find(2)->Scale>1.3f,TEXT("scale B"));
            States.Add({D.Digest(),S.Layer->MaskDigest()});
        }
        Click(N,623,"Undo");
        if (N==649) Check(D.Find(2) && D.Find(2)->Scale==1.f,TEXT("undo scale"));
        Click(N,656,"Redo");
        if (N==681) Check(D.Digest()==States[2].Source && S.Layer->MaskDigest()==States[2].Mask,TEXT("redo scale"));
        Click(N,686,"Toggle");
        if (N==705) Check(S.Layer->MaskDigest()==States[0].Mask,TEXT("hide B"));
        Click(N,710,"Toggle");
        if (N==730) Check(S.Layer->MaskDigest()==States[2].Mask,TEXT("enable B"));
        Click(N,738,"Delete");
        if (N==768) Check(D.Groups.Num()==1 && S.Layer->MaskDigest()==States[0].Mask,TEXT("delete B only"));
        Click(N,777,"Undo");
        Click(N,797,"Beauty");
        if (N==845) Check(D.Digest()==States[2].Source && S.Layer->MaskDigest()==States[2].Mask,TEXT("restore both"));
        static const TMap<int32,FString> Markers={{10,TEXT("Blank")},{172,TEXT("First")},{286,TEXT("Pair")},
            {330,TEXT("Profile")},{442,TEXT("Erase")},{543,TEXT("Move")},{616,TEXT("Scale")},
            {650,TEXT("Undo")},{682,TEXT("Redo")},{770,TEXT("Delete")},{848,TEXT("Restored")}};
        if (const FString* Name=Markers.Find(N))
        {
            UE_LOG(LogTemp,Display,TEXT("[G2] frame=%d %s groups=%d source=%08x mask=%08x"),N,
                **Name,D.Groups.Num(),D.Digest(),S.Layer->MaskDigest());
            if (!bRecord) Shot(*Name);
        }
        if (bRecord) Capture(N);
        if (N==863)
        {
            if (Stream)
            {
                Check(Stream->Close() && Written==864,TEXT("close stream"));
                Stream.Reset();
                UE_LOG(LogTemp,Display,TEXT("[G2] BGRA 1920x1080 frames=%d"),Written);
            }
            return End();
        }
        return true;
    }

    bool Run()
    {
        if (FParse::Param(FCommandLine::Get(),TEXT("G2Perf"))) return Performance();
        if (FParse::Param(FCommandLine::Get(),TEXT("G2Movie"))) return Film(true);
        if (FParse::Param(FCommandLine::Get(),TEXT("G2UI"))) return Film(false);
        return Transactions();
    }
};
}

namespace CloudStudio
{
FTSTicker::FDelegateHandle Driver;
void StartDriver()
{
    if (FParse::Param(FCommandLine::Get(),TEXT("CloudPainter")) ||
        FParse::Param(FCommandLine::Get(),TEXT("G2Check")))
    {
        Driver=FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda(
            [CheckRun=MakeShared<FCloudCheck>()](float Delta){return CheckRun->Tick(Delta);}));
    }
}

void StopDriver()
{
    FTSTicker::GetCoreTicker().RemoveTicker(Driver);
}
}
