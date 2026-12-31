#include "ObolonPreload.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

bool UObolonPreload::IsOld(const TCHAR* What)
{
    static const TArray<FString> Old = []
    {
        FString List;
        TArray<FString> Out;
        if (FParse::Value(FCommandLine::Get(), TEXT("ObolonOld="), List, false)) List.ParseIntoArray(Out, TEXT(","));
        return Out;
    }();
    return Old.Contains(What);
}

void UObolonPreload::OnWorldBeginPlay(UWorld& World)
{
    Super::OnWorldBeginPlay(World);
    if (IsOld(TEXT("preload")) || World.GetNetMode() == NM_DedicatedServer) return;
    IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
    if (Registry.IsLoadingAssets()) Registry.ScanPathsSynchronous(Folders); // редактор: список ассетов ещё читается
    TArray<FSoftObjectPath> Paths = Assets;
    for (const FString& Folder : Folders)
    {
        TArray<FAssetData> Found;
        Registry.GetAssetsByPath(FName(*Folder), Found, true);
        if (Found.IsEmpty()) UE_LOG(LogTemp, Warning, TEXT("Preload: %s is empty"), *Folder);
        for (const FAssetData& A : Found)
        {
            // Блюпринт в сборке — это его класс; уровни и заготовки редактора не нужны.
            const FString Class = A.AssetClassPath.GetAssetName().ToString();
            if (Class == TEXT("World") || A.HasAnyPackageFlags(PKG_EditorOnly)) continue;
            Paths.AddUnique(Class.EndsWith(TEXT("Blueprint")) ? FSoftObjectPath(A.GetObjectPathString() + TEXT("_C")) : A.GetSoftObjectPath());
        }
    }
    Count = Paths.Num();
    if (Count) Handle = UAssetManager::GetStreamableManager().RequestAsyncLoad(MoveTemp(Paths), FStreamableDelegate(), FStreamableManager::DefaultAsyncLoadPriority, true, false, TEXT("ObolonPreload"));
}

void UObolonPreload::Deinitialize()
{
    if (Handle) Handle->ReleaseHandle();
    Handle.Reset();
    Super::Deinitialize();
}

bool UObolonPreload::IsReady() const { return !Handle || Handle->HasLoadCompleted() || Handle->WasCanceled(); }
