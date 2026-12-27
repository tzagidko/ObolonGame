#include "ObolonWeaponIcon.h"
#include "ObolonWeapon.h"
#include "ObolonWeaponDisplay.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

UObolonWeaponIcons* UObolonWeaponIcons::Get(const UObject* Context)
{
    const UWorld* World = Context ? Context->GetWorld() : nullptr;
    return World ? World->GetSubsystem<UObolonWeaponIcons>() : nullptr;
}

void UObolonWeaponIcons::Deinitialize()
{
    Icons.Reset();
    Keep.Reset();
    if (IsValid(Studio)) Studio->Destroy();
    Super::Deinitialize();
}

bool UObolonWeaponIcons::Prepare()
{
    if (IsValid(Studio)) return true;
    UWorld* World = GetWorld();
    if (!World || !World->IsGameWorld() || !FApp::CanEverRender()) return false;
    // Съёмочное место глубоко под картой: в кадр игры не попадает, солнце и туман города на снимок не влияют.
    const FVector At(0, 0, -600000);
    FActorSpawnParameters P;
    P.ObjectFlags = RF_Transient;
    Studio = World->SpawnActor<AActor>(P);
    if (!Studio) return false;
    USceneComponent* Root = NewObject<USceneComponent>(Studio);
    Studio->SetRootComponent(Root);
    Root->RegisterComponent();
    Studio->SetActorLocation(At);
    Model = NewObject<UObolonWeaponDisplayComponent>(Studio);
    Model->SetupAttachment(Root);
    Model->RegisterComponent();
    auto Light = [&](FVector From, FLinearColor Color, float Power)
    {
        UPointLightComponent* L = NewObject<UPointLightComponent>(Studio);
        L->SetupAttachment(Root);
        L->SetRelativeLocation(From);
        L->bUseInverseSquaredFalloff = false;
        L->LightFalloffExponent = 1;
        L->SetAttenuationRadius(900);
        L->SetIntensity(Power);
        L->SetLightColor(Color);
        L->SetCastShadows(false);
        L->RegisterComponent();
    };
    // Камера смотрит на левый борт: ствол вправо по кадру — как в меню.
    Light(FVector(60, 220, 260), FLinearColor(1, .94f, .84f), 5);
    Light(FVector(-160, 240, 30), FLinearColor(.72f, .82f, 1), 2.4f);
    Light(FVector(0, 200, -200), FLinearColor(.9f, .75f, .6f), 1.2f);
    Eye = NewObject<USceneCaptureComponent2D>(Studio);
    Eye->SetupAttachment(Root);
    Eye->bCaptureEveryFrame = false;
    Eye->bCaptureOnMovement = false;
    Eye->ProjectionType = ECameraProjectionMode::Orthographic;
    Eye->CaptureSource = ESceneCaptureSource::SCS_SceneColorHDR;
    Eye->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
    Eye->ShowOnlyActors.Add(Studio);
    for (auto Off : {&FEngineShowFlags::SetFog, &FEngineShowFlags::SetAtmosphere, &FEngineShowFlags::SetVolumetricFog, &FEngineShowFlags::SetSkyLighting, &FEngineShowFlags::SetDirectionalLights, &FEngineShowFlags::SetPostProcessing, &FEngineShowFlags::SetDecals, &FEngineShowFlags::SetLumenGlobalIllumination, &FEngineShowFlags::SetLumenReflections, &FEngineShowFlags::SetCloud, &FEngineShowFlags::SetDynamicShadows})
        (Eye->ShowFlags.*Off)(false);
    Eye->RegisterComponent();
    return true;
}

UTextureRenderTarget2D* UObolonWeaponIcons::Shoot(const FObolonWeaponInstance& Item)
{
    if (!Prepare()) return nullptr;
    Studio->SetActorHiddenInGame(false);
    Model->SetRelativeTransform(FTransform::Identity);
    Model->Show(Item);
    const FBox Box = Model->GetBox();
    if (!Box.IsValid) return nullptr;
    // Мелкие части и подробные текстуры нужны сейчас, а не когда подгрузятся.
    for (UStaticMeshComponent* C : Model->GetParts()) if (C) { C->bForceMipStreaming = true; C->SetForcedLodModel(1); C->SetCullDistance(0); }
    return Capture(Box, FRotator(-9, -78, 0), Width, Height);
}

UTextureRenderTarget2D* UObolonWeaponIcons::Capture(const FBox& Box, const FRotator& Look, int32 W, int32 H)
{
    // Модель занимает кадр целиком: длинная — по ширине, высокая — по высоте. Чуть повёрнута, чтобы читался объём.
    double Wide = 0, Tall = 0;
    const FRotationMatrix Axes(Look);
    if (Look.Pitch > -10) { Wide = Box.GetSize().X; Tall = Box.GetSize().Z; }
    else
    {
        const FVector E = Box.GetExtent(), Y = Axes.GetUnitAxis(EAxis::Y).GetAbs(), Z = Axes.GetUnitAxis(EAxis::Z).GetAbs();
        Wide = 2 * (E | Y);
        Tall = 2 * (E | Z);
    }
    Eye->OrthoWidth = float(FMath::Max(Wide, Tall * double(W) / double(H)) * 1.14);
    Eye->SetRelativeLocationAndRotation(Box.GetCenter() - Look.Vector() * 300, Look);
    UTextureRenderTarget2D* Out = NewObject<UTextureRenderTarget2D>(this);
    Out->ClearColor = FLinearColor(0, 0, 0, 1);
    Out->bAutoGenerateMips = false;
    Out->InitCustomFormat(W, H, PF_FloatRGBA, true);
    Out->UpdateResourceImmediate(true);
    Eye->TextureTarget = Out;
    Eye->CaptureScene();
    ++Shots;
    Studio->SetActorHiddenInGame(true);
    return Out;
}

UObject* UObolonWeaponIcons::Ink(UTextureRenderTarget2D* Shot)
{
    static const TSoftObjectPtr<UMaterialInterface> Paper(FSoftObjectPath(TEXT("/Game/Weapons/UI/M_UI_WeaponIcon.M_UI_WeaponIcon")));
    UMaterialInterface* Base = Shot ? Paper.LoadSynchronous() : nullptr;
    if (!Base) return nullptr;
    UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Base, this);
    M->SetTextureParameterValue(TEXT("Shot"), Shot);
    Keep.Add(Shot);
    return M;
}

const FSlateBrush* UObolonWeaponIcons::FindModel(const TSoftObjectPtr<UStaticMesh>& Soft, bool bWide, bool bMake)
{
    const FString Key = (bWide ? TEXT("W:") : TEXT("M:")) + Soft.ToString();
    if (FIcon* Have = Icons.Find(Key)) { Have->Used = FApp::GetCurrentTime(); return Have->Brush.Get(); }
    if (!bMake || !Prepare()) return nullptr;
    UStaticMesh* Mesh = Soft.LoadSynchronous();
    if (!Mesh) { Icons.Add(Key); return nullptr; } // снимать нечего и второй раз пробовать незачем
    if (!Thing)
    {
        Thing = NewObject<UStaticMeshComponent>(Studio);
        Thing->SetupAttachment(Studio->GetRootComponent());
        Thing->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Thing->bForceMipStreaming = true;
        Thing->RegisterComponent();
    }
    // Только что загруженная модель появляется на сцене не сразу: движок сперва готовит её шейдеры. Снимок раньше времени — пустой.
    if (Waiting != Key)
    {
        Studio->SetActorHiddenInGame(false);
        Model->SetVisibility(false, true);
        Thing->SetStaticMesh(Mesh);
        Thing->SetForcedLodModel(1);
        Thing->SetVisibility(true);
        Waiting = Key;
        WaitFrom = GFrameCounter;
        return nullptr;
    }
    const uint64 Passed = GFrameCounter - WaitFrom;
    if (Passed < 3 || (!Thing->SceneProxy && Passed < 120)) return nullptr;
    Waiting.Reset();
    const FVector Size = Mesh->GetBoundingBox().GetSize();
    // Широкая сторона — поперёк взгляда.
    UTextureRenderTarget2D* Shot = Capture(Mesh->GetBoundingBox(), FRotator(-24, Size.X > Size.Y ? -66 : 156, 0), bWide ? Width : Height, Height);
    Thing->SetVisibility(false);
    Model->SetVisibility(true, true);
    return Store(Key, Ink(Shot), FVector2D(bWide ? Width : Height, Height));
}

const FSlateBrush* UObolonWeaponIcons::Find(const FObolonWeaponInstance& Item)
{
    const UObolonWeapon* W = Item.GetWeapon();
    if (!W) return nullptr;
    const FString Key = Item.GetLookKey();
    if (FIcon* Have = Icons.Find(Key)) { Have->Used = FApp::GetCurrentTime(); return Have->Brush.Get(); }

    UObject* Picture = nullptr;
    const bool bPlain = Item.InstalledAttachments.IsEmpty() && Item.SkinID.IsNone() && Item.GetWear() == EObolonWearLevel::Fine;
    if (bPlain) Picture = W->WeaponIcon.LoadSynchronous();
    if (!Picture)
    {
        Picture = Ink(Shoot(Item));
        if (!Picture) Picture = W->WeaponIcon.LoadSynchronous(); // снять нечем: лучше картинка без модификаций, чем пустое место
    }
    return Store(Key, Picture, FVector2D(Width, Height));
}

const FSlateBrush* UObolonWeaponIcons::Store(const FString& Key, UObject* Picture, FVector2D Size)
{
    if (Icons.Num() >= Limit)
    {
        FString Oldest;
        double Time = MAX_dbl;
        for (const auto& I : Icons) if (I.Value.Used < Time) { Time = I.Value.Used; Oldest = I.Key; }
        if (const FSlateBrush* B = Icons[Oldest].Brush.Get())
        {
            UObject* Was = B->GetResourceObject();
            if (const auto* M = Cast<UMaterialInstanceDynamic>(Was)) { UTexture* T = nullptr; M->GetTextureParameterValue(FMaterialParameterInfo(TEXT("Shot")), T); Keep.Remove(T); }
            Keep.Remove(Was);
        }
        Icons.Remove(Oldest);
    }
    FIcon& New = Icons.Add(Key);
    New.Used = FApp::GetCurrentTime();
    if (!Picture) return nullptr;
    Keep.Add(Picture);
    New.Brush = MakeShared<FSlateBrush>();
    New.Brush->SetResourceObject(Picture);
    New.Brush->ImageSize = Size;
    New.Brush->DrawAs = ESlateBrushDrawType::Image;
    return New.Brush.Get();
}
