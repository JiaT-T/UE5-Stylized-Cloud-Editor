#include "Editor.h"
#include "CloudStudio.h"
#include "EngineUtils.h"
#include "Components/VolumetricCloudComponent.h"
#include "G0Probe.h"
#include "HAL/IConsoleManager.h"
#include "Modules/ModuleManager.h"

class FStylizedCloudEditorModule : public IModuleInterface
{
    IConsoleObject* PreviewCommand = nullptr;

    static void Preview(const TArray<FString>& Args)
    {
        if (!GEditor || GEditor->PlayWorld || Args.Num() != 1)
        {
            UE_LOG(LogTemp, Warning, TEXT("[G0] In the editor, use Cloud.G0 Arc|Circle|Square|Native|None"));
            return;
        }
        UWorld* World = GEditor->GetEditorWorldContext().World();
        for (TActorIterator<AVolumetricCloud> It(World); It; ++It)
        {
            auto* Cloud = It->FindComponentByClass<UVolumetricCloudComponent>();
            if (Cloud && G0Probe::Apply(*Cloud, Args[0]))
            {
                GEditor->RedrawAllViewports();
                UE_LOG(LogTemp, Display, TEXT("[G0] Editor preview %s OK"), *Args[0]);
                return;
            }
        }
        UE_LOG(LogTemp, Warning, TEXT("[G0] Open A0 and specify a valid case-sensitive mode"));
    }

public:
    void StartupModule() override
    {
        if (!IsRunningCommandlet() && GIsEditor) CloudStudio::Install();
        PreviewCommand = IConsoleManager::Get().RegisterConsoleCommand(
            TEXT("Cloud.G0"), TEXT("Preview the tagged A0 layer: Arc|Circle|Square|Native|None"),
            FConsoleCommandWithArgsDelegate::CreateStatic(&Preview));
        UE_LOG(LogTemp, Display, TEXT("[G0] Editor loaded. Cloud.G0 registered"));
    }

    void ShutdownModule() override
    {
        if (!IsRunningCommandlet() && GIsEditor) CloudStudio::Remove();
        IConsoleManager::Get().UnregisterConsoleObject(PreviewCommand);
    }
};

IMPLEMENT_MODULE(FStylizedCloudEditorModule, StylizedCloudEditor)
