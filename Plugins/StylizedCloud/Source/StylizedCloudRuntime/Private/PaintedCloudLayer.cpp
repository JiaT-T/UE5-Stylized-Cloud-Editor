#include "PaintedCloudLayer.h"
#include "Engine/Texture2D.h"
#include "Misc/Crc.h"
#include "RHI.h"

bool APaintedCloudLayer::Apply()
{
    if (IsRunningCommandlet() || IsTemplate()) return false;
    return Present(Drawing,true);
}

bool APaintedCloudLayer::Present(const FCloudDrawing& Source, bool bShow)
{
    constexpr int32 Size = CloudMask::Side;
    TArray<uint8> Mask;
    bCovered = CloudMask::Raster(Source,WidthM(),Mask,&Timing);
    const double Begin=FPlatformTime::Seconds();
    LastDigest = FCrc::MemCrc32(Mask.GetData(),Mask.Num());
    // The same linear channel drives both the material and the diagnostic.
    TArray64<uint8> Pixels;
    Pixels.SetNumUninitialized(Size*Size*4);
    for (int32 I=0; I<Mask.Num(); ++I)
    {
        Pixels[I*4]=Pixels[I*4+1]=Pixels[I*4+2]=Mask[I];
        Pixels[I*4+3]=255;
    }
    if (!CanvasTexture)
    {
        CanvasTexture = UTexture2D::CreateTransient(Size,Size,PF_B8G8R8A8,NAME_None,Pixels);
        CanvasTexture->SRGB = false;
        CanvasTexture->NeverStream = true;
        CanvasTexture->AddressX = CanvasTexture->AddressY = TA_Clamp;
        CanvasTexture->Filter = TF_Bilinear;
        CanvasTexture->UpdateResource();
    }
    else
    {
        static const FUpdateTextureRegion2D Entire(0,0,0,0,Size,Size);
        // UE copies the cleanup callback twice. Copies must own the same backing store.
        auto Upload = MakeShared<TArray64<uint8>,ESPMode::ThreadSafe>(MoveTemp(Pixels));
        uint8* Data = Upload->GetData();
        CanvasTexture->UpdateTextureRegions(0,1,&Entire,Size*4,4,Data,
            [Upload](uint8*,const FUpdateTextureRegion2D*){});
    }
    ++Revision;
    const bool bBound=Bind(CanvasTexture,bShow && bCovered);
    Timing.UploadMs=(FPlatformTime::Seconds()-Begin)*1000.;
    return bBound;
}

#if WITH_EDITOR
bool APaintedCloudLayer::CanEditChange(const FProperty* Property) const
{
    // The painted layer only accepts the generated mask, not an unrelated file.
    if (Property && Property->GetFName()==GET_MEMBER_NAME_CHECKED(FCloudShape,Mask)) return false;
    return Super::CanEditChange(Property);
}

void APaintedCloudLayer::PostEditUndo()
{
    Super::PostEditUndo();
    if (!IsActorBeingDestroyed()) Apply();
}
#endif
