#include "CloudDriver.h"
#include "Engine/DirectionalLight.h"

namespace
{
class FCloudRibbonCheck final : public FCloudDriver
{
public:
    void Place(int N,int At,FVector2f P)
    {
        if (N==At) Point(P,EInput::Down);
        if (N==At+3) Point(P,EInput::Up);
    }

    const TArray<FVector2f> Arc={{-1680,-1410},{-280,-2250},{1330,-1730},{2070,0},
        {1660,1600},{0,2160},{-1460,1740}};

    void Key(FKey K)
    {
        FKeyEvent E(K,FModifierKeysState(),0,false,0,0);
        FSlateApplication::Get().ProcessKeyDownEvent(E);
        FSlateApplication::Get().ProcessKeyUpEvent(E);
    }
    void Slider(int N,int At,int Len,FName Name,float From,float To)
    {
        const int K=N-At;
        if (K<0 || K>Len) return;
        Button(Name,!K ? EInput::Down : K==Len ? EInput::Up : EInput::Move,
            FMath::Lerp(From,To,float(K)/Len));
    }

    void LogView(int N,const TCHAR* Label)
    {
        const auto& Camera=Studio->Pad->Camera();
        const auto* Layer=Studio->Model->Layer.Get();
        const auto R=Camera.GetViewRotation();
        UE_LOG(LogTemp,Display,TEXT("[G3] %s n=%d mask=%08x source=%08x base=%.3f height=%.3f pitch=%.2f yaw=%.2f eye_cm=%s"),
            Label,N,Layer->MaskDigest(),Layer->Drawing.Digest(),Layer->BaseKm,Layer->ThicknessKm,
            R.Pitch,R.Yaw,*Camera.GetViewLocation().ToString());
    }

    bool Views()
    {
        auto* Layer=Studio->Model->Layer.Get();
        auto& Camera=Studio->Pad->Camera();
        Click(Frame,18,"Rear");
        if (Frame==35) Key(EKeys::F);
        if (Frame==80)
        {
            Masks.Add(Layer->MaskDigest());
            Check(Studio->Model->bClean && Layer->HasCoverage(),TEXT("clean baseline"));
        }
        if (Frame>=80 && Frame<=230 && (Frame-80)%50==0)
        {
            static const TCHAR* const Names[]={TEXT("Base"),TEXT("Raised"),TEXT("Thin"),TEXT("Relit")};
            const auto Name=Names[(Frame-80)/50];
            Check(Layer->MaskDigest()==Masks[0],TEXT("same coverage"));
            LogView(Frame,Name);
            Shot(Name);
        }
        if (Frame==230) return End();
        if (Frame==85 || Frame==135 || Frame==185)
        {
            Layer->BaseKm=Frame==85 ? 1.95f : 1.38f;
            Layer->ThicknessKm=Frame==135 ? .95f : 1.65f;
            if (Frame==185)
            {
                int Count=0;
                for (TActorIterator<ADirectionalLight> It(Layer->GetWorld());It;++It)
                {
                    auto From=It->GetActorRotation();
                    It->SetActorRotation(FRotator(-22,-48,0));
                    UE_LOG(LogTemp,Display,TEXT("[G3] sun %s -> %s"),*From.ToString(),*It->GetActorRotation().ToString());
                    Check(!From.Equals(It->GetActorRotation()),TEXT("sun direction"));
                    ++Count;
                }
                Check(Count==1,TEXT("single sun"));
            }
            Check(Layer->Apply(),TEXT("cloud update"));
            Camera.Refresh();
        }
        return true;
    }

    bool Example()
    {
        auto& S=*Studio->Model;
        const auto* G=S.Selected();
        if (!Check(G && G->IsRibbon(),TEXT("loaded example"))) return End();
        auto& D=S.Layer->Drawing;
        Click(Frame,15,"Top");
        if (Frame==52)
        {
            Original=Raster(D);
            Sources.Add(D.Digest());
            Check(S.Layer->HasCoverage(),TEXT("visible example"));
            UE_LOG(LogTemp,Display,TEXT("[G3] map=%s elements=%d knots=%d loop=%d"),
                *S.Layer->GetWorld()->GetName(),D.Groups.Num(),G->Ribbon.Points.Num(),int(G->Ribbon.bClosed));
            LogView(Frame,TEXT("example"));
            Shot("Example");
        }
        if (Frame==58) Point(G->World(G->Ribbon.Points[0].Position),EInput::Down);
        if (Frame==63 || Frame==70)
        {
            const auto& First=D.Groups[0];
            const auto P=First.World(First.Ribbon.Points[0].Position)+FVector2f(380,290);
            Point(P,Frame==63 ? EInput::Move : EInput::Up);
        }
        if (Frame==79)
        {
            Check(S.Knot==0 && D.Digest()!=Sources[0] && Original!=Raster(D),TEXT("move first point"));
            S.History(false);
            Check(Original==Raster(D) && D.Digest()==Sources[0],TEXT("undo example"));
        }
        if (Frame==86) Button("Width",EInput::Down,.54f);
        if (Frame==90) Button("Width",EInput::Move,.71f);
        if (Frame==97)
        {
            Check(S.bParameter && S.Layer->MaskDigest()!=FCrc::MemCrc32(Original.GetData(),Original.Num()),TEXT("slider draft"));
            Key(EKeys::Escape);
        }
        if (Frame==99) Button("Width",EInput::Up,.71f);
        if (Frame==107)
        {
            Check(!S.bDragging && D.Digest()==Sources[0] && Original==Raster(D) &&
                S.Layer->MaskDigest()==FCrc::MemCrc32(Original.GetData(),Original.Num()),TEXT("cancel width"));
            UE_LOG(LogTemp,Display,TEXT("[G3] first point moved and undone, width drag cancelled"));
            return End();
        }
        return true;
    }


    TArray<uint8> Raster(const FCloudDrawing& D)
    {
        TArray<uint8> Mask;
        CloudMask::Raster(D,Studio->Model->Layer->WidthM(),Mask);
        return Mask;
    }

    void Dump(const TCHAR* Name)
    {
        auto& S=*Studio->Model;
        const auto& D=S.Layer->Drawing;
        auto Mask=Raster(D);
        const auto Hash=FCrc::MemCrc32(Mask.GetData(),Mask.Num());
        Check(Hash==S.Layer->MaskDigest() && Mask==Raster(D),TEXT("repeat mask"));
        const auto Stem=Folder/Name;
        Check(FFileHelper::SaveArrayToFile(Mask,*(Stem+TEXT(".g8"))),TEXT("G8 output"));
        FString Csv=TEXT("group,point,x_m,y_m,radius_m,strength,hardness,seed,closed\n");
        for (const auto& G:D.Groups)
        {
            const auto& R=G.Ribbon;
            TArray<FCloudKnot> Path;
            CloudMask::Sample(G,S.Layer->WidthM(),Path);
            for (const auto& P:Path) Check(!P.Position.ContainsNaN() && FMath::IsFinite(P.Radius),TEXT("finite coordinates"));
            if (R.bClosed) Check(Path[0].Position==Path.Last().Position && Path[0].Radius==Path.Last().Radius &&
                Path[0].Strength==Path.Last().Strength,TEXT("closed endpoint"));
            for (int I=0;I<R.Points.Num();I++)
            {
                const auto& P=R.Points[I];
                const auto XY=G.World(P.Position);
                Csv+=FString::Printf(TEXT("%d,%d,%.6f,%.6f,%.6f,%.6f,%.6f,%d,%d\n"),
                    G.Id,I,XY.X,XY.Y,P.Radius*G.Scale,P.Strength,R.Hardness,R.Seed,int(R.bClosed));
            }
        }
        Check(FFileHelper::SaveStringToFile(Csv,*(Stem+TEXT(".csv")),
            FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM),TEXT("control data"));
        UE_LOG(LogTemp,Display,TEXT("[G3] %s groups=%d mask=%08x segments=%d"),Name,D.Groups.Num(),Hash,S.Layer->UpdateTime().Segments);
    }

    void Band(TArray<FVector2f> Points,bool Loop=false)
    {
        auto& S=*Studio->Model;
        S.StartRibbon();
        for (const auto P:Points)
        {
            if (Check(S.Begin(P),TEXT("add point"))) S.End();
        }
        if (Loop) S.CloseLoop();
    }

    void Parameter(EBandField Field,float Value)
    {
        auto& S=*Studio->Model;
        S.BeginParameter();
        S.SetParameter(Field,Value);
        S.End();
    }

    TArray<uint8> Original;
    bool Shapes()
    {
        auto& S=*Studio->Model;
        auto& D=S.Layer->Drawing;
        switch (Frame)
        {
        case 16:
            Check(D.Groups.IsEmpty(),TEXT("blank geometry"));
            Studio->Pad->Preset(2);
            Band({{-1700,-2100},{-1700,2100}});
            Dump(TEXT("Line"));
            break;
        case 48: Shot("Line"); break;
        case 52:
            S.Delete();
            Band(Arc);
            Dump(TEXT("Arc"));
            break;
        case 81: Shot("Arc"); break;
        case 85:
            S.CloseLoop();
            Original=Raster(D);
            Dump(TEXT("Ring"));
            break;
        case 111: Shot("Ring"); break;
        case 114:
            S.CloseLoop();
            S.CloseLoop();
            Check(Raster(D)==Original,TEXT("reopen and close"));
            {
                auto Cycle=D;
                auto& P=Cycle.Groups[0].Ribbon.Points;
                auto First=P[0];
                P.RemoveAt(0);
                P.Add(First);
                Check(Original==Raster(Cycle),TEXT("closed cyclic permutation"));
                UE_LOG(LogTemp,Display,TEXT("[G3] seam rotation equality=%d"),int(Original==Raster(Cycle)));
            }
            S.Knot=2;
            Parameter(EBandField::Width,2280);
            Dump(TEXT("Wider"));
            Parameter(EBandField::Strength,.55f);
            Dump(TEXT("Dim"));
            Parameter(EBandField::Edge,.86f);
            Dump(TEXT("Hard"));
            Parameter(EBandField::Seed,101);
            Dump(TEXT("Detail"));
            S.RemoveKnot();
            Check(S.Selected()->Ribbon.Points.Num()==6,TEXT("remove knot"));
            S.Knot=1;
            Check(S.Begin(Arc[2],INDEX_NONE,true),TEXT("insert after knot"));
            S.End();
            Check(S.Selected()->Ribbon.Points.Num()==7 && S.Selected()->Ribbon.Points[2].Position.Equals(Arc[2]),TEXT("inserted knot"));
            break;
        case 125:
            S.Delete();
            Band({{-2660,-2340},{-1570,0},{-500,2600}});
            Band({{-300,-2470},{-1570,0},{-2760,2360}});
            Dump(TEXT("Cross"));
            {
                auto A=D,B=D;
                A.Groups.RemoveAt(1);
                B.Groups.RemoveAt(0);
                auto M=Raster(A),N=Raster(B);
                for (int I=0;I<N.Num();I++) M[I]=FMath::Max(M[I],N[I]);
                Check(M==Raster(D),TEXT("cross max identity"));
                S.Reorder(-1);
                Check(M==Raster(D),TEXT("order independent"));
                UE_LOG(LogTemp,Display,TEXT("[G3] cross exact max and swap=%d"),int(M==Raster(D)));
            }
            break;
        case 160: Shot("Cross"); break;
        case 163:
            S.Delete(); S.Select(D.Groups[0].Id); S.Delete();
            Band({{-1800,-2050},{1940,2100},{1880,-1970},{-1940,1990}},true);
            Dump(TEXT("Self"));
            break;
        case 192: Shot("Self"); break;
        case 195:
            S.Delete();
            Band({{-3970,-3740},{-3970,-3740},{-3969.97f,-3740},{-930,-3620},
                {-1550,-2860},{-820,-3460},{2140,-3560},{3997,-3000}});
            Dump(TEXT("Edge"));
            {
                auto M=Raster(D);
                for (int I=0;I<1024;I++)
                {
                    if (M[I] || M[1023*1024+I] || M[I*1024] || M[I*1024+1023])
                    {
                        Check(false,TEXT("empty rim"));break;
                    }
                }
            }
            break;
        case 222: Shot("Edge"); break;
        case 226:
            S.Delete();
            Band({{-1710,0},{-1710,0},{-1710,0}},true);
            Dump(TEXT("Coincident"));
            S.RemoveKnot();
            Check(!S.Selected()->Ribbon.bClosed,TEXT("under three opens"));
            S.RemoveKnot(); S.RemoveKnot();
            Check(D.Groups.IsEmpty() && !S.Layer->HasCoverage(),TEXT("remove last knot"));
            UE_LOG(LogTemp,Display,TEXT("[G3] insertion, deletion, short spans, edge and coincident knots tested"));
            return End();
        }
        return true;
    }


    bool Persistence(bool bSave)
    {
        auto& S=*Studio->Model;
        auto* Layer=S.Layer.Get();
        auto& D=Layer->Drawing;
        const int N=Frame;
        if (bSave)
        {
            Click(N,20,"Top");
            Click(N,38,"Band");
            for (int I=0;I<Arc.Num();++I) Place(N,55+I*6,Arc[I]);
            Click(N,101,"Loop");
            Slider(N,115,7,"Width",.42f,.61f);
            Slider(N,129,7,"Gain",.86f,.54f);
            Slider(N,142,6,"Edge",.4f,.22f);
            Slider(N,155,7,"Seed",.03f,.38f);
            if (N==170)
            {
                S.StartGroup();
                S.Radius=480;
                S.Begin({-1500,1300});
                S.Drag({-1140,1490});
                S.End();
                S.Select(1);
                S.Knot=6;
            }
            if (N==193)
            {
                Shot("BeforeSave");
                FString Name=TEXT("/Game/Developers/G3_")+FPaths::GetBaseFilename(FPaths::GetPath(Folder));
                Name.ReplaceInline(TEXT("-"),TEXT("_"));
                const auto Filename=FPackageName::LongPackageNameToFilename(Name,FPackageName::GetMapPackageExtension());
                if (!Check(D.Groups.Num()==2 && !FPackageName::DoesPackageExist(Name) && FPackageName::IsValidLongPackageName(Name),
                    TEXT("fresh save target"))) return End();
                const uint32 Source=D.Digest(), Mask=Layer->MaskDigest();
                UE_LOG(LogTemp,Display,TEXT("[G3] saved-state source=%08x mask=%08x map=%s"),Source,Mask,*Name);
                Check(FEditorFileUtils::SaveMap(Layer->GetWorld(),Filename),TEXT("save map"));
                return End();
            }
        }
        else
        {
            Click(N,20,"Top");
            if (N==48)
            {
                if (!Check(D.Groups.Num()==2 && D.Groups[0].Ribbon.Points.Num()==7 && D.Groups[0].Ribbon.bClosed &&
                    D.Groups[1].Strokes.Num()==1,TEXT("load editable sources"))) return End();
                S.Knot=6;
                const auto& R=D.Groups[0].Ribbon;
                UE_LOG(LogTemp,Display,TEXT("[G3] loaded-state source=%08x mask=%08x width=%.2f strength=%.4f hardness=%.4f seed=%d"),
                    D.Digest(),Layer->MaskDigest(),R.Points[6].Radius*2,R.Points[6].Strength,R.Hardness,R.Seed);
                Check(R.Points[6].Radius>900 && R.Points[6].Strength<.7 && R.Hardness<.3 && R.Seed>300,
                    TEXT("parameter round trip"));
            }
            if (N==65) Shot("Reloaded");
            Trace(N,76,18,Arc[6],{-1710,1800},{-1990,1900});
            if (N==122)
            {
                Shot("Reedited");
                Check(D.Groups[0].Ribbon.Points[6].Position.Equals({-1990,1900},10.f),TEXT("edit after restart"));
                UE_LOG(LogTemp,Display,TEXT("[G3] reedited source=%08x mask=%08x"),D.Digest(),Layer->MaskDigest());
                return End();
            }
        }
        return true;
    }


    TArray<uint32> Sources, Masks;
    int Base=0;
    void Match(int I,const TCHAR* Phase,bool Record=false)
    {
        auto& S=*Studio->Model;
        const auto& D=S.Layer->Drawing;
        const uint32 Data=D.Digest(), Coverage=S.Layer->MaskDigest();
        if (Record) { Sources.Add(Data); Masks.Add(Coverage); }
        Check(Sources.IsValidIndex(I) && Data==Sources[I] && Masks[I]==Coverage,TEXT("mixed state"));
        auto Pixels=Raster(D);
        Check(Coverage==FCrc::MemCrc32(Pixels.GetData(),Pixels.Num()),TEXT("mixed preview"));
        const int Depth=GEditor->Trans->GetQueueLength()-GEditor->Trans->GetUndoCount()-Base;
        Check(Depth==I,TEXT("transaction count"));
        UE_LOG(LogTemp,Display,TEXT("[G3] %s step=%02d source=%08x mask=%08x elements=%d depth=%d"),
            Phase,I,Data,Coverage,D.Groups.Num(),Depth);
    }

    bool Mixed()
    {
        auto& S=*Studio->Model;
        auto& D=S.Layer->Drawing;
        const int N=Frame;
        if (N==20)
        {
            Studio->Pad->Preset(2);
            Base=GEditor->Trans->GetQueueLength()-GEditor->Trans->GetUndoCount();
            Match(0,TEXT("edit"),true);
        }
        Trace(N,32,12,{-1780,-1580},{-1680,-700},{-1880,285});
        if (N==53)
        {
            Match(1,TEXT("edit"),true);
            Original=Raster(D);
            S.StartRibbon();
        }
        Place(N,58,{-1750,-2300});
        Place(N,70,{-1620,-700});
        Place(N,82,{-1770,1940});
        if (N==65 || N==77 || N==89) Match(2+(N-65)/12,TEXT("edit"),true);
        if (N==93)
        {
            Check(CloudMask::Pick(D,8000,{-1620,-700},1)==1 && CloudMask::Pick(D,8000,{-1620,-700},2)==2,
                TEXT("brush and ribbon overlap"));
            Check(Masks[1]!=Masks[4],TEXT("ribbon adds visible area"));
            Shot("Overlap");
        }
        if (N==96) Point({-1620,-700},EInput::Down);
        if (N==98) Point({-1130,-400},EInput::Move);
        if (N==104)
        {
            Check(S.bDragging && S.Layer->MaskDigest()!=Masks[4],TEXT("cancel has draft"));
            Key(EKeys::Escape);
            Check(!S.bDragging && !Studio->Pad->HasMouseCapture(),TEXT("cancel drag"));
        }
        if (N==106)
        {
            Point({-1130,-400},EInput::Up);
            Match(4,TEXT("Esc"));
        }
        Trace(N,111,13,{-1620,-700},{-1300,-790},{-1390,-740});
        if (N==128) Match(5,TEXT("edit"),true);
        Slider(N,135,11,"Width",.422f,.66f);
        if (N==151) Match(6,TEXT("edit"),true);
        Click(N,155,"Up");
        if (N==164)
        {
            Match(7,TEXT("edit"),true);
            Check(D.Groups[0].Id==2 && Masks[6]==Masks[7],TEXT("sort preserves union"));
        }
        Click(N,169,"Toggle");
        if (N==178)
        {
            Match(8,TEXT("edit"),true);
            Check(Original==Raster(D),TEXT("disable band"));
        }
        Click(N,183,"Toggle");
        if (N==192) Match(9,TEXT("edit"),true);
        Click(N,196,"Move");
        Trace(N,210,12,{-1390,-740},{-1320,-400},{-1240,-300});
        if (N==227)
        {
            Match(10,TEXT("edit"),true);
            Check(S.Selection==2 && D.Find(2)->Centre.Equals({150,440},15.f),TEXT("move ribbon"));
        }
        Click(N,232,"Delete");
        if (N==261)
        {
            Match(11,TEXT("edit"),true);
            Check(Original==Raster(D) && D.Find(1),TEXT("brush restored byte-for-byte"));
            Shot("BrushRestored");
        }
        if (N>=267 && N<333 && N%3==0)
        {
            const int I=(N-267)/3;
            const bool Redo=I>=11;
            Check(S.CanHistory(Redo),TEXT("mixed transactions available"));
            S.History(Redo);
            Match(Redo ? I-10 : 10-I,Redo ? TEXT("redo") : TEXT("undo"));
        }
        if (N==360)
        {
            Check(Original==Raster(D),TEXT("mixed redo final brush"));
            Shot("AfterRedo");
            return End();
        }
        return true;
    }


    bool Film(bool bRecord)
    {
        auto& S=*Studio->Model;
        auto& Drawing=S.Layer->Drawing;
        const int N=Frame-55;
        if (N<0) return true;
        auto Mark=[&](const TCHAR* Label)
        {
            LogView(N,Label);
            if (!bRecord) Shot(Label);
        };
        if (N==10) Mark(TEXT("Blank"));
        if (N==0) Check(Drawing.Groups.IsEmpty(),TEXT("empty mountain map"));
        Click(N,20,"Top");
        Click(N,39,"Band");
        for (int I=0;I<Arc.Num();++I)
        {
            const int At=66+I*19;
            const auto P=I==2 ? FVector2f(930,-1220) : Arc[I];
            if (N==At-6) Point(P,EInput::Move);
            Place(N,At,P);
        }
        if (N==205)
        {
            Check(S.Selected() && S.Selected()->Ribbon.Points.Num()==7,TEXT("seven points"));
            Mark(TEXT("Arc"));
        }
        Trace(N,225,36,{930,-1220},{1400,-1540},Arc[2]);
        if (N==279)
        {
            Check(S.Knot==2 && S.Selected()->Ribbon.Points[2].Position.Equals(Arc[2],15.f),TEXT("drag knot 3"));
            Mark(TEXT("Moved"));
        }
        Slider(N,285,37,"Width",.426f,.70f);
        Slider(N,335,23,"Gain",.86f,.68f);
        if (N==373)
        {
            Check(S.BandValue(EBandField::Width)>2200 && S.BandValue(EBandField::Strength)<.75f &&
                  S.Selected()->Ribbon.Points[1].Radius==720,TEXT("local width and gain"));
            Mark(TEXT("Wide"));
        }
        Click(N,385,"Loop");
        if (N==414)
        {
            Check(S.Selected()->Ribbon.bClosed,TEXT("closed"));
            Mark(TEXT("Loop"));
        }
        Click(N,423,"Ground");
        if (N==440) Key(EKeys::F);
        if (N==475) { Check(S.bClean,TEXT("clean")); Mark(TEXT("Ground")); }
        if (N==488) Key(EKeys::F);
        Click(N,500,"Rear");
        if (N==518) Key(EKeys::F);
        if (N==550) Mark(TEXT("Rear"));
        if (N==566) Key(EKeys::F);
        Click(N,580,"High");
        if (N==598) Key(EKeys::F);
        if (N==635) Mark(TEXT("High"));
        if (N>=650 && N<=950)
        {
            const auto& Geo=Studio->Pad->GetCachedGeometry();
            const double T=FMath::Min(1.,(N-650)/299.);
            const auto XY=FVector2D(165.+(360./.23)*T,660.-220.*FMath::Sin(PI*T));
            Send(Studio->Pad,Geo.LocalToAbsolute(XY),N==650 ? EInput::Down : N==950 ? EInput::Up : EInput::Move,
                EKeys::RightMouseButton);
            if ((N-650)%50==0) LogView(N,TEXT("orbit"));
        }
        if (N==800) Mark(TEXT("Opposite"));
        if (N==962)
        {
            Check(Studio->Pad->Camera().GetViewRotation().Equals(FRotator(-65,-23,0),2.),TEXT("full orbit"));
            Key(EKeys::F);
        }
        Click(N,978,"Top");
        Click(N,999,"New");
        Slider(N,1016,10,"Radius",.35f,.29f);
        Trace(N,1038,40,{-1750,-1450},{-2150,-960},{-2850,-370});
        if (N==1094)
        {
            if (!Check(Drawing.Groups.Num()==2 && Drawing.Find(1) && Drawing.Find(2),TEXT("two elements"))) return End();
            auto Brush=Drawing;
            Brush.Groups.RemoveAt(0);
            Original=Raster(Brush);
            auto Ring=Drawing;
            Ring.Groups.RemoveAt(1);
            auto Pixels=Raster(Ring);
            int Count=0;
            for (int I=0;I<Pixels.Num();I++) Count+=(Pixels[I] && Original[I]);
            Check(Count>1000 && Raster(Drawing)!=Pixels,TEXT("visible brush overlaps ring"));
            Sources.Add(Drawing.Digest());
            Masks.Add(S.Layer->MaskDigest());
            UE_LOG(LogTemp,Display,TEXT("[G3] intersection pixels=%d isolated brush=%08x"),
                Count,FCrc::MemCrc32(Original.GetData(),Original.Num()));
            Mark(TEXT("Paint"));
        }
        Click(N,1102,"Group1");
        if (N==1122) Check(S.Selection==1,TEXT("select ribbon"));
        Click(N,1128,"Delete");
        if (N==1160)
        {
            Check(Original==Raster(Drawing) && Drawing.Groups.Num()==1 && Drawing.Find(2),TEXT("isolated paint after delete"));
            Mark(TEXT("Delete"));
        }
        Click(N,1176,"Undo");
        if (N==1204)
        {
            Check(S.Selection==1 && Drawing.Digest()==Sources[0] && S.Layer->MaskDigest()==Masks[0],TEXT("restored by undo"));
            Mark(TEXT("Restored"));
        }
        Click(N,1214,"High");
        if (N==1229) Key(EKeys::F);
        if (N==1259) Mark(TEXT("Final"));
        if (bRecord) Capture(N);
        if (N==1271)
        {
            if (bRecord)
            {
                Check(Stream && Stream->Close() && Written==1272,TEXT("all movie frames"));
                Stream.Reset();
                UE_LOG(LogTemp,Display,TEXT("[G3] movie frames=%d"),Written);
            }
            return End();
        }
        return true;
    }

    bool Run() override
    {
        const auto* Args=FCommandLine::Get();
        if (FParse::Param(Args,TEXT("G3Perf"))) return Performance();
        if (FParse::Param(Args,TEXT("G3Save"))) return Persistence(true);
        if (FParse::Param(Args,TEXT("G3Load"))) return Persistence(false);
        if (FParse::Param(Args,TEXT("G3Shapes"))) return Shapes();
        if (FParse::Param(Args,TEXT("G3Mixed"))) return Mixed();
        if (FParse::Param(Args,TEXT("G3Views"))) return Views();
        if (FParse::Param(Args,TEXT("G3Example"))) return Example();
        return Film(FParse::Param(Args,TEXT("G3Movie")));
    }
};
}
namespace CloudStudio
{
TSharedRef<FCloudDriver> MakeRibbonDriver()
{
    return MakeShared<FCloudRibbonCheck>();
}
}
