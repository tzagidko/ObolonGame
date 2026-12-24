#include "ObolonInterior.h"
#include "Obolon.h"
#include "ObolonCharacter.h"
#include "ObolonExplore.h"
#include "ObolonInteract.h"
#include "ObolonWorldRegistrySubsystem.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/DecalComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/StaticMesh.h"
#include "Engine/StreamableManager.h"
#include "GameFramework/PlayerController.h"
#include "JsonObjectConverter.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "PhysicsEngine/BodySetup.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Serialization/MemoryReader.h"
#include "Sound/ReverbEffect.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"

DEFINE_LOG_CATEGORY_STATIC(LogObolonInterior, Log, All);

// ---------------------------------------------------------------- Данные

FString ObolonInt::DataPath(const FString& Name)
{
    static const FString Dir = [] { FString D; return FParse::Value(FCommandLine::Get(), TEXT("ObolonIntDir="), D) ? D : FPaths::ProjectContentDir() / TEXT("Obolon/Interiors/Data/Runtime"); }();
    return Dir / Name;
}

bool ObolonInt::IsOn()
{
    static const bool bOn = !FParse::Param(FCommandLine::Get(), TEXT("ObolonNoInt"));
    return bOn;
}

TSharedPtr<ObolonInt::FData> ObolonInt::Load(const FString& File)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(ObInt_Read);
    TArray<uint8> Bytes;
    if (!FFileHelper::LoadFileToArray(Bytes, *File)) return nullptr;
    FMemoryReader R(Bytes);
    uint32 Magic = 0;
    R << Magic;
    if (Magic != 0x314E494F) return nullptr;
    auto Fits = [&R](int64 Count, int64 Each) { return !R.IsError() && Count * Each <= R.TotalSize() - R.Tell(); };
    auto Out = MakeShared<FData>();
    auto Strings = [&](TArray<FString>& To)
    {
        uint32 N = 0;
        R << N;
        if (!Fits(N, 2)) return false;
        for (uint32 K = 0; K < N; ++K)
        {
            uint16 L = 0;
            R << L;
            if (!Fits(L, 1)) return false;
            TArray<ANSICHAR> S;
            S.SetNumZeroed(L + 1);
            R.Serialize(S.GetData(), L);
            To.Add(UTF8_TO_TCHAR(S.GetData()));
        }
        return true;
    };
    static_assert(sizeof(FItem) == 64 && sizeof(FLight) == 52 && sizeof(FDecal) == 48 && sizeof(FSound) == 24, "Layout must match Tools/Interiors/bake.py");
    auto Block = [&](auto& Array, int64 Each)
    {
        uint32 N = 0;
        R << N;
        if (!Fits(N, Each)) return false;
        Array.SetNum(N);
        R.Serialize(Array.GetData(), N * Each);
        return true;
    };
    if (!Strings(Out->Names) || !Strings(Out->Power) || !Block(Out->Items, 64) || !Block(Out->Lights, 52) || !Block(Out->Decals, 48) || !Block(Out->Sounds, 24)) return nullptr;
    for (const FItem& It : Out->Items) if (!Out->Names.IsValidIndex(It.Mesh)) return nullptr;
    for (const FSound& S : Out->Sounds) if (!Out->Names.IsValidIndex(S.Name)) return nullptr;
    return Out;
}

UPhysicalMaterial* ObolonInt::Surface(int32 Code)
{
    static const TCHAR* Names[] = {TEXT(""), TEXT("Concrete"), TEXT("Wood"), TEXT("Metal"), TEXT("Tile"), TEXT("Glass"), TEXT("Linoleum"), TEXT("Carpet"), TEXT("Debris")};
    if (Code <= 0 || Code >= int32(UE_ARRAY_COUNT(Names))) return nullptr;
    return LoadObject<UPhysicalMaterial>(nullptr, *FString::Printf(TEXT("/Game/Obolon/Interiors/Audio/PM_%s.PM_%s"), Names[Code], Names[Code]), nullptr, LOAD_NoWarn | LOAD_Quiet);
}

bool FObolonZoneBox::Contains(const FVector& P, double Margin) const
{
    const FVector L = (P - Center).RotateAngleAxis(-Yaw, FVector::UpVector).GetAbs();
    return L.X <= Half.X + Margin && L.Y <= Half.Y + Margin && L.Z <= Half.Z + Margin;
}
double FObolonZoneBox::Distance(const FVector& P) const
{
    const FVector L = (P - Center).RotateAngleAxis(-Yaw, FVector::UpVector).GetAbs() - Half;
    return FVector(FMath::Max(L.X, 0.), FMath::Max(L.Y, 0.), FMath::Max(L.Z, 0.)).Size();
}

static FString FullName(const FString& Path) { return FString::Printf(TEXT("%s.%s"), *Path, *FPaths::GetBaseFilename(Path)); }

// ---------------------------------------------------------------- Помещение

AObolonInterior::AObolonInterior()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false; // только ради мерцающих ламп
    PrimaryActorTick.TickInterval = 1.f / 30;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void AObolonInterior::Plan(TSharedPtr<ObolonInt::FData> InData, FName InInterior)
{
    Data = InData;
    Interior = InInterior;
    const auto* Registry = UObolonWorldRegistrySubsystem::Get(this);
    for (const FString& Id : Data->Power)
    {
        const FObolonCellObjectState* S = Registry ? Registry->PeekState(FName(*Id)) : nullptr;
        const FObolonCellObject* O = Registry ? Registry->FindObject(FName(*Id)) : nullptr;
        const FString* On = S ? S->Values.Find(TEXT("On")) : nullptr;
        if (On ? *On != TEXT("1") : O && O->Param(TEXT("On")) != TEXT("1")) Dark.Add(Id);
    }
    Queue(false);
}

void AObolonInterior::Queue(bool bDetailPart)
{
    using namespace ObolonInt;
    auto Add = [this, bDetailPart](USceneComponent* C)
    {
        AddInstanceComponent(C);
        C->SetupAttachment(GetRootComponent());
        C->SetMobility(EComponentMobility::Movable);
        C->SetUsingAbsoluteLocation(true);
        C->SetUsingAbsoluteRotation(true);
        (bDetailPart ? Small : Shell).Add(C);
    };
    struct FBatch { TArray<FTransform> At; TArray<float> Custom; bool bCustom = false; };
    TMap<uint32, FBatch> Batches;
    for (const FItem& It : Data->Items)
    {
        if (((It.Flags & Detail) != 0) != bDetailPart) continue;
        FBatch& B = Batches.FindOrAdd(uint32(It.Mesh) | uint32(It.Flags) << 16);
        B.At.Emplace(FRotator(It.R.X, It.R.Y, It.R.Z), FVector(It.P), FVector(It.S));
        B.Custom.Append(It.Custom, 6);
        for (float V : It.Custom) B.bCustom |= V != 0;
    }
    for (auto& Pair : Batches) Jobs.Add([this, Add, Key = Pair.Key, B = MoveTemp(Pair.Value)]
    {
        TRACE_CPUPROFILER_EVENT_SCOPE(ObInt_Batch);
        UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *FullName(Data->Names[Key & 0xffff]), nullptr, LOAD_NoWarn | LOAD_Quiet); // уже в памяти: подсистема загрузила её асинхронно
        if (!Mesh) return;
        const uint32 Flags = Key >> 16;
        auto* C = NewObject<UInstancedStaticMeshComponent>(this);
        C->SetStaticMesh(Mesh);
        Add(C);
        if (Flags & NoCollision) C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        else
        {
            C->SetCollisionProfileName(TEXT("BlockAll"));
            C->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
            if (UPhysicalMaterial* PM = Surface(Flags >> 8 & 15)) C->SetPhysMaterialOverride(PM);
        }
        C->SetCanEverAffectNavigation(false);
        if (Flags & NoShadow) C->SetCastShadow(false);
        if (Flags & Detail) { const float Far = FMath::Clamp(float(Mesh->GetBounds().SphereRadius) * 60.f, 1500.f, 4500.f); C->SetCullDistances(int32(Far * .85f), int32(Far)); }
        if (B.bCustom) C->SetNumCustomDataFloats(6);
        C->AddInstances(B.At, false, true);
        if (B.bCustom) for (int32 I = 0; I < B.At.Num(); ++I) C->SetCustomData(I, MakeArrayView(B.Custom.GetData() + 6 * I, 6));
        C->RegisterComponent();
    });
    if (!bDetailPart) return;
    for (const FLight& Light : Data->Lights) Jobs.Add([this, Add, L = Light]
    {
        UPointLightComponent* C = L.Cone > 0 ? NewObject<USpotLightComponent>(this) : NewObject<UPointLightComponent>(this);
        Add(C);
        const int32 Group = L.Flags >> 8 & 255;
        const bool bOff = Group && Data->Power.IsValidIndex(Group - 1) && Dark.Contains(Data->Power[Group - 1]);
        C->SetWorldLocationAndRotation(FVector(L.P), FRotator(L.Pitch, L.Yaw, 0));
        C->SetIntensityUnits(ELightUnits::Candelas);
        C->SetIntensity(L.Power);
        C->SetLightColor(L.Color);
        C->SetAttenuationRadius(L.Radius);
        C->SetCastShadows((L.Flags & 1) != 0);
        C->SetSourceRadius(5);
        C->SetVisibility(!bOff);
        C->MaxDrawDistance = 1500 + L.Radius * 3;
        C->MaxDistanceFadeRange = 500;
        if (auto* Spot = Cast<USpotLightComponent>(C)) { Spot->SetOuterConeAngle(L.Cone); Spot->SetInnerConeAngle(L.Cone * .5f); }
        C->RegisterComponent();
        Lamps.Add(C);
        LampInfo.Add({L.Power, Group, (L.Flags & 2) != 0});
        if (L.Flags & 2) SetActorTickEnabled(true);
    });
    for (const FDecal& Decal : Data->Decals) Jobs.Add([this, Add, D = Decal]
    {
        const bool bWater = D.Tile >= 100;
        UMaterialInterface* Look = LoadObject<UMaterialInterface>(nullptr, bWater ? TEXT("/Game/Obolon/Materials/M_EnvPuddle.M_EnvPuddle") : TEXT("/Game/CityMaterials/M_Decal.M_Decal"), nullptr, LOAD_NoWarn | LOAD_Quiet);
        if (!Look) return;
        auto* C = NewObject<UDecalComponent>(this);
        Add(C);
        C->SetDecalMaterial(Look);
        C->DecalSize = FVector(D.S);
        C->SetWorldLocationAndRotation(FVector(D.P), FRotator(D.R.X, D.R.Y, D.R.Z));
        C->SetDecalColor(FLinearColor(D.Tile / 15.f, D.Bright, 0, D.Alpha));
        C->SetFadeScreenSize(.01f);
        C->SortOrder = 3;
        C->RegisterComponent();
    });
    for (const FSound& Sound : Data->Sounds) Jobs.Add([this, Add, S = Sound]
    {
        USoundBase* Wave = LoadObject<USoundBase>(nullptr, *FullName(Data->Names[S.Name]), nullptr, LOAD_NoWarn | LOAD_Quiet);
        if (!Wave) return;
        auto* C = NewObject<UAudioComponent>(this);
        Add(C);
        C->SetWorldLocation(FVector(S.P));
        C->SetSound(Wave);
        C->bOverrideAttenuation = true;
        C->AttenuationOverrides.bAttenuate = C->AttenuationOverrides.bSpatialize = true;
        C->AttenuationOverrides.AttenuationShapeExtents = FVector(S.Radius * .15f);
        C->AttenuationOverrides.FalloffDistance = S.Radius;
        C->SetVolumeMultiplier(S.Volume);
        C->RegisterComponent();
        C->Play(FMath::FRandRange(0.f, 1.5f));
    });
}

void AObolonInterior::ShowDetail(bool bOn)
{
    if (bOn == bDetail) return;
    bDetail = bOn;
    if (bOn) { Queue(true); return; }
    TArray<TWeakObjectPtr<USceneComponent>> Old;
    for (USceneComponent* C : Small) Old.Add(C);
    Small.Reset();
    Lamps.Reset();
    LampInfo.Reset();
    SetActorTickEnabled(false);
    for (const auto& C : Old) Jobs.Add([C] { if (C.IsValid()) C->DestroyComponent(); });
}

bool AObolonInterior::Work(double Deadline)
{
    if (!IsBusy()) return true;
    do
    {
        const TUniqueFunction<void()> Job = MoveTemp(Jobs[Next++]); // дело может добавить новые
        Job();
    }
    while (Next < Jobs.Num() && FPlatformTime::Seconds() < Deadline);
    if (Next < Jobs.Num()) return false;
    Jobs.Reset();
    Next = 0;
    return true;
}

void AObolonInterior::Strip()
{
    Jobs.Reset();
    Next = 0;
    SetActorTickEnabled(false);
    Lamps.Reset();
    LampInfo.Reset();
    TInlineComponentArray<USceneComponent*> Parts(this);
    for (USceneComponent* C : Parts) if (C != GetRootComponent()) Jobs.Add([C = TWeakObjectPtr<USceneComponent>(C)] { if (C.IsValid()) C->DestroyComponent(); });
    Shell.Reset();
    Small.Reset();
}

void AObolonInterior::SetPower(const FString& Switch, bool bOn)
{
    if (bOn) Dark.Remove(Switch); else Dark.Add(Switch);
    const int32 Group = Data ? Data->Power.IndexOfByKey(Switch) + 1 : 0;
    for (int32 I = 0; Group && I < Lamps.Num(); ++I) if (LampInfo[I].Group == Group && Lamps[I]) Lamps[I]->SetVisibility(bOn);
}

bool AObolonInterior::HasCollision() const
{
    for (const USceneComponent* C : Shell)
        if (const auto* M = Cast<UInstancedStaticMeshComponent>(C); M && M->GetCollisionEnabled() != ECollisionEnabled::NoCollision && M->GetStaticMesh() && M->GetStaticMesh()->GetBodySetup() && M->GetStaticMesh()->GetBodySetup()->AggGeom.GetElementCount() && !M->IsPhysicsStateCreated()) return false;
    return true; // у крыши рынка нет ни своих стен, ни вещей: только то, на что действует кнопка
}

int32 AObolonInterior::CountInstances() const
{
    int32 N = 0;
    for (const auto* List : {&Shell, &Small}) for (const USceneComponent* C : *List) if (const auto* M = Cast<UInstancedStaticMeshComponent>(C)) N += M->GetInstanceCount();
    return N;
}

void AObolonInterior::Tick(float Dt)
{
    Super::Tick(Dt);
    const float T = GetWorld()->GetTimeSeconds();
    for (int32 I = 0; I < Lamps.Num(); ++I)
    {
        if (!LampInfo[I].bFlicker || !Lamps[I] || !Lamps[I]->IsVisible()) continue;
        const float Slow = FMath::PerlinNoise1D(T * .35f + I * 17.3f), Fast = FMath::PerlinNoise1D(T * 6.f + I * 5.1f);
        Lamps[I]->SetIntensity(LampInfo[I].Power * (Slow > .12f ? FMath::Clamp(.62f + Fast * .75f, .25f, 1.f) : 1.f));
    }
}

// ---------------------------------------------------------------- Подсистема

UObolonInteriorSubsystem* UObolonInteriorSubsystem::Get(const UObject* Context)
{
    const UWorld* World = Context ? Context->GetWorld() : nullptr;
    return World ? World->GetSubsystem<UObolonInteriorSubsystem>() : nullptr;
}

bool UObolonInteriorSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UObolonInteriorSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
    Super::OnWorldBeginPlay(InWorld);
    if (AObolonCity::Get(this) && !InWorld.GetWorldPartition() && ObolonInt::IsOn()) ReadDefinitions();
}

void UObolonInteriorSubsystem::Deinitialize()
{
    for (FEntry& E : Entries) if (E.Task.IsValid()) E.Task.Wait();
    Entries.Reset();
    Super::Deinitialize();
}

template<class T> static void ReadJson(const TCHAR* Name, TArray<T>& Out)
{
    FString Text;
    if (!FFileHelper::LoadFileToString(Text, *ObolonInt::DataPath(Name)) || !FJsonObjectConverter::JsonArrayStringToUStruct(Text, &Out))
        UE_LOG(LogObolonInterior, Warning, TEXT("%s: не прочитан"), *ObolonInt::DataPath(Name));
}

void UObolonInteriorSubsystem::ReadDefinitions()
{
    ReadJson(TEXT("Buildings.json"), Buildings);
    ReadJson(TEXT("Interiors.json"), Interiors);
    for (int32 I = 0; I < Buildings.Num(); ++I) BuildingById.Add(Buildings[I].BuildingID, I);
    for (int32 I = 0; I < Interiors.Num(); ++I)
    {
        if (ById.Contains(Interiors[I].InteriorID)) UE_LOG(LogObolonInterior, Error, TEXT("%s: повторный ID помещения"), *Interiors[I].InteriorID.ToString());
        ById.Add(Interiors[I].InteriorID, I);
    }
    Entries.SetNum(Interiors.Num());
    TArray<FObolonCellObject> Objects;
    ReadJson(TEXT("Objects.json"), Objects);
    int32 Good = 0;
    if (auto* Registry = UObolonWorldRegistrySubsystem::Get(this)) for (const FObolonCellObject& O : Objects) Good += Registry->RegisterCellObject(O);
    UE_LOG(LogObolonInterior, Display, TEXT("Interiors: %d buildings, %d interiors, %d of %d objects"), Buildings.Num(), Interiors.Num(), Good, Objects.Num());
}

const FObolonInteriorDefinition* UObolonInteriorSubsystem::Find(FName Id) const { const int32* I = ById.Find(Id); return I ? &Interiors[*I] : nullptr; }
const FObolonBuildingDefinition* UObolonInteriorSubsystem::FindBuilding(FName Id) const { const int32* I = BuildingById.Find(Id); return I ? &Buildings[*I] : nullptr; }
EObolonInteriorState UObolonInteriorSubsystem::GetState(FName Id) const { const int32* I = ById.Find(Id); return I ? Entries[*I].State : EObolonInteriorState::Failed; }
bool UObolonInteriorSubsystem::IsReady(FName Id) const { const EObolonInteriorState S = GetState(Id); return S == EObolonInteriorState::Ready || S == EObolonInteriorState::Occupied; }
AObolonInterior* UObolonInteriorSubsystem::GetActor(FName Id) const { const int32* I = ById.Find(Id); return I ? Entries[*I].Actor.Get() : nullptr; }

bool UObolonInteriorSubsystem::Request(FName Id)
{
    const int32* I = ById.Find(Id);
    if (!I) return false;
    FEntry& E = Entries[*I];
    E.WantedUntil = GetWorld()->GetTimeSeconds() + LoadTimeout;
    if (E.State == EObolonInteriorState::Failed && E.Tries < 3) { E.State = EObolonInteriorState::Unloaded; } // ошибка не навсегда: повторное E пробует ещё раз
    return true;
}

FName UObolonInteriorSubsystem::InteriorAt(FVector P) const
{
    // Помещения одного дома могут вкладываться друг в друга (лестница и этаж): берётся меньшее.
    FName Best;
    double Size = MAX_dbl;
    for (const FObolonInteriorDefinition& D : Interiors)
        for (const FObolonZoneBox& B : D.Bounds)
            if (const double V = B.Half.X * B.Half.Y * B.Half.Z; V < Size && B.Contains(P)) { Best = D.InteriorID; Size = V; }
    return Best;
}

void UObolonInteriorSubsystem::Tick(float Dt)
{
    Super::Tick(Dt);
    if (Entries.IsEmpty()) return;
    TRACE_CPUPROFILER_EVENT_SCOPE(ObInt_Tick);
    const APlayerController* PC = GetWorld()->GetFirstPlayerController();
    const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
    if (!Pawn) return;
    const FVector Eye = Pawn->GetActorLocation();
    if ((SurveyLeft -= Dt) <= 0) { SurveyLeft = .1f; Survey(Eye); }

    // Ближние первыми. Пока игрок ждёт у двери, на сборку отводится больше.
    TArray<int32, TInlineAllocator<16>> Busy;
    bool bRush = false;
    const double Now = GetWorld()->GetTimeSeconds();
    for (int32 I = 0; I < Entries.Num(); ++I)
    {
        const FEntry& E = Entries[I];
        if (E.State == EObolonInteriorState::Preloading || E.State == EObolonInteriorState::Loading || E.State == EObolonInteriorState::Unloading || (E.Actor.IsValid() && E.Actor->IsBusy()))
        {
            Busy.Add(I);
            bRush |= E.WantedUntil > Now && E.State != EObolonInteriorState::Unloading;
        }
    }
    const AObolonCity* City = AObolonCity::Get(this);
    bRush |= City && City->IsHolding();
    Busy.Sort([this](int32 A, int32 B) { return Entries[A].Distance < Entries[B].Distance; });
    const double Deadline = FPlatformTime::Seconds() + (bRush ? RushMs : BuildMs) / 1000;
    for (int32 I : Busy) { Step(I, Deadline); if (FPlatformTime::Seconds() >= Deadline) break; }
    Listen(Eye, Dt);
}

bool UObolonInteriorSubsystem::IsQuiet() const
{
    for (const FEntry& E : Entries)
        if (E.State == EObolonInteriorState::Preloading || E.State == EObolonInteriorState::Loading || E.State == EObolonInteriorState::Unloading || (E.Actor.IsValid() && E.Actor->IsBusy())) return false;
    return true;
}

void UObolonInteriorSubsystem::Survey(const FVector& Eye)
{
    auto* Registry = UObolonWorldRegistrySubsystem::Get(this);
    const double Now = GetWorld()->GetTimeSeconds();
    const FName Inside = InteriorAt(Eye);
    AObolonPlayer* Player = AObolonPlayer::Get(this);
    TSet<FIntPoint> Hold;
    for (int32 I = 0; I < Entries.Num(); ++I)
    {
        FEntry& E = Entries[I];
        const FObolonInteriorDefinition& D = Interiors[I];
        E.Distance = MAX_dbl;
        for (const FObolonZoneBox& B : D.Bounds) E.Distance = FMath::Min(E.Distance, B.Distance(Eye) / 100);
        const bool bCell = Registry && Registry->IsCellLoaded(D.CellID);
        ShowCover(I, bCell && E.State != EObolonInteriorState::Ready && E.State != EObolonInteriorState::Occupied);
        const float Reach = PreloadOf(D);
        const bool bWanted = bCell && (E.Distance < Reach || E.WantedUntil > Now);
        const bool bKeep = bCell && (bWanted || E.Distance < Reach + KeepExtra);
        switch (E.State)
        {
        case EObolonInteriorState::Unloaded:
            if (!bWanted) break;
            E.State = EObolonInteriorState::Preloading;
            E.Since = Now;
            E.Task = UE::Tasks::Launch(TEXT("ObolonReadInterior"), [File = ObolonInt::DataPath(D.InteriorID.ToString() + TEXT(".bin"))] { return ObolonInt::Load(File); }, UE::Tasks::ETaskPriority::BackgroundNormal);
            break;
        case EObolonInteriorState::Preloading:
        case EObolonInteriorState::Loading:
            if (!bKeep) Drop(I); // игрок ушёл, не дождавшись
            break;
        case EObolonInteriorState::Ready:
        case EObolonInteriorState::Occupied:
        {
            const bool bIn = Inside == D.InteriorID;
            if (bIn && E.State == EObolonInteriorState::Ready) Enter(I);
            else if (!bIn && E.State == EObolonInteriorState::Occupied) { E.State = EObolonInteriorState::Ready; if (Occupied == D.InteriorID) Occupied = NAME_None; }
            if (E.State == EObolonInteriorState::Occupied) Hold.Add(D.CellID);
            if (bKeep) E.LeftAt = Now;
            if (!bCell || Now - E.LeftAt > UnloadDelay) { Drop(I); break; }
            if (AObolonInterior* A = E.Actor.Get())
            {
                const float Near = D.DetailDistance > 0 ? D.DetailDistance : DetailDistance;
                if (E.Distance < Near) A->ShowDetail(true);
                else if (E.Distance > Near + 8) A->ShowDetail(false);
            }
            if (Player && Player->GetPawn() && E.Distance < 3) for (const FObolonDiscoveryZone& Z : D.Discoveries)
                if (Z.Box.Contains(Eye)) Player->Discovery->Discover(Z.DiscoveryID, Z.Type, Z.Title);
            break;
        }
        case EObolonInteriorState::Failed:
            if (!bKeep) { E.State = EObolonInteriorState::Unloaded; E.Tries = 0; }
            break;
        default:
            break;
        }
    }
    Held = MoveTemp(Hold);
    if (Player && Player->GetPawn()) for (const FObolonBuildingDefinition& B : Buildings)
        if (B.DiscoveryRadius > 0 && !B.DiscoveryID.IsNone() && FVector::DistSquared2D(B.Location, Eye) < FMath::Square(B.DiscoveryRadius * 100))
            Player->Discovery->Discover(B.DiscoveryID, B.AccessType == EObolonBuildingAccess::Special ? EObolonDiscoveryType::SpecialLocation : EObolonDiscoveryType::Landmark, B.DisplayName);
}

void UObolonInteriorSubsystem::Step(int32 I, double Deadline)
{
    FEntry& E = Entries[I];
    const FObolonInteriorDefinition& D = Interiors[I];
    auto Fail = [&](const TCHAR* Why)
    {
        UE_LOG(LogObolonInterior, Error, TEXT("%s: %s"), *D.InteriorID.ToString(), Why);
        ++E.Tries;
        Drop(I);
        E.State = EObolonInteriorState::Failed; // дверь остаётся закрытой, игрок — где стоял
    };
    if (E.State == EObolonInteriorState::Preloading)
    {
        if (E.Task.IsValid())
        {
            if (!E.Task.IsCompleted()) return;
            E.Data = E.Task.GetResult();
            E.Task = {};
            if (!E.Data) { Fail(TEXT("файл помещения отсутствует или повреждён")); return; }
            TArray<FSoftObjectPath> Paths;
            for (const FString& N : E.Data->Names) Paths.Emplace(FullName(N));
            E.Assets = UAssetManager::GetStreamableManager().RequestAsyncLoad(Paths, FStreamableDelegate(), FStreamableManager::AsyncLoadHighPriority);
        }
        if (E.Assets && !E.Assets->HasLoadCompleted() && !E.Assets->WasCanceled()) return;
        int32 Lost = 0;
        for (const FString& N : E.Data->Names) if (!FindObject<UObject>(nullptr, *FullName(N))) { ++Lost; UE_LOG(LogObolonInterior, Warning, TEXT("%s: нет ассета %s"), *D.InteriorID.ToString(), *N); }
        if (Lost && Lost * 4 > E.Data->Names.Num()) { Fail(TEXT("нет большей части моделей")); return; }
        E.State = EObolonInteriorState::Loading;
        AObolonInterior* A = GetWorld()->SpawnActor<AObolonInterior>();
        A->Plan(E.Data, D.InteriorID);
        E.Actor = A;
        Actors.Add(A);
        if (auto* Registry = UObolonWorldRegistrySubsystem::Get(this))
        {
            Registry->OpenInterior(D.InteriorID);
            // Двери и ящики встают после пола и стен, по одному за дело.
            for (const FName Id : Registry->GetInteriorObjects(D.InteriorID)) A->AddJob([Registry = TWeakObjectPtr<UObolonWorldRegistrySubsystem>(Registry), Id] { if (Registry.IsValid()) Registry->SpawnObject(Id); });
        }
        ++Loads;
    }
    AObolonInterior* A = E.Actor.Get();
    if (E.State == EObolonInteriorState::Loading)
    {
        if (!A) { Fail(TEXT("актор помещения пропал")); return; }
        if (!A->Work(Deadline)) return;
        if (!A->HasCollision()) { if (GetWorld()->GetTimeSeconds() - E.Since > LoadTimeout) Fail(TEXT("нет коллизии")); return; }
        E.State = EObolonInteriorState::Ready;
        E.LeftAt = GetWorld()->GetTimeSeconds();
        E.Tries = 0;
        ShowCover(I, false);
        return;
    }
    if (E.State == EObolonInteriorState::Unloading)
    {
        if (A && !A->Work(Deadline)) return;
        if (A) { Actors.Remove(A); A->Destroy(); }
        E.Actor = nullptr;
        E.Data.Reset();
        E.Assets.Reset();
        E.State = EObolonInteriorState::Unloaded;
        return;
    }
    if (A) A->Work(Deadline);
}

void UObolonInteriorSubsystem::Enter(int32 I)
{
    FEntry& E = Entries[I];
    const FName Id = Interiors[I].InteriorID;
    E.State = EObolonInteriorState::Occupied;
    if (Occupied != Id) RecordVisit(Id);
    Occupied = Id;
}

void UObolonInteriorSubsystem::Drop(int32 I)
{
    FEntry& E = Entries[I];
    const FName Id = Interiors[I].InteriorID;
    if (Occupied == Id) Occupied = NAME_None;
    if (auto* Registry = UObolonWorldRegistrySubsystem::Get(this)) Registry->CloseInterior(Id);
    if (E.Assets && !E.Assets->HasLoadCompleted()) E.Assets->CancelHandle();
    if (AObolonInterior* A = E.Actor.Get()) { A->Strip(); E.State = EObolonInteriorState::Unloading; return; }
    E.Task = {};
    E.Data.Reset();
    E.Assets.Reset();
    E.State = EObolonInteriorState::Unloaded;
}

void UObolonInteriorSubsystem::ShowCover(int32 I, bool bOn)
{
    const FObolonInteriorDefinition& D = Interiors[I];
    if (D.Covers.IsEmpty()) return;
    FEntry& E = Entries[I];
    // Именно убираем: SetActorEnableCollision не доходит до тел отдельных экземпляров, и невидимая крышка держала бы дверь.
    if (AActor* Old = E.Cover.Get()) { if (!bOn) { Old->Destroy(); E.Cover = nullptr; } return; }
    if (!bOn) return;
    UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Obolon/Interiors/Architecture/Windows/SM_Int_Cover.SM_Int_Cover"), nullptr, LOAD_NoWarn | LOAD_Quiet);
    if (!Mesh) return;
    AActor* A = GetWorld()->SpawnActor<AActor>();
    auto* C = NewObject<UInstancedStaticMeshComponent>(A);
    A->SetRootComponent(C);
    C->SetStaticMesh(Mesh);
    C->SetCollisionProfileName(TEXT("BlockAll")); // в несобранное помещение нельзя ни войти, ни упасть
    C->SetCastShadow(false);
    TArray<FTransform> At;
    for (const FObolonZoneBox& B : D.Covers) At.Emplace(FRotator(0, B.Yaw, 0), B.Center, FVector(1, B.Half.Y / 50, B.Half.Z / 50));
    C->AddInstances(At, false, true);
    C->RegisterComponent();
    E.Cover = A;
}

// ---------------------------------------------------------------- Входы и безопасное место

void UObolonInteriorSubsystem::AddEntrance(AObolonInteriorEntrance* E) { Entrances.Add(E->EntranceID, E); }
void UObolonInteriorSubsystem::RemoveEntrance(AObolonInteriorEntrance* E) { if (FindEntrance(E->EntranceID) == E) Entrances.Remove(E->EntranceID); }
AObolonInteriorEntrance* UObolonInteriorSubsystem::FindEntrance(FName Id) const { const auto* E = Entrances.Find(Id); return E ? E->Get() : nullptr; }

bool UObolonInteriorSubsystem::IsPlaceReady(const FVector& Feet) const
{
    const AObolonCity* City = AObolonCity::Get(this);
    if (City && City->NearestUnbuilt(FVector2D(Feet) / 100) < 100) return false;
    const FName Id = InteriorAt(Feet + FVector(0, 0, 90));
    if (Id.IsNone()) return true;
    const EObolonInteriorState S = GetState(Id);
    return S == EObolonInteriorState::Ready || S == EObolonInteriorState::Occupied || S == EObolonInteriorState::Failed;
}

bool UObolonInteriorSubsystem::FindStand(const FVector& Feet, const AObolonCharacter* Who, FVector& Out) const
{
    const float Radius = Who->GetCapsuleComponent()->GetUnscaledCapsuleRadius(), Half = Who->GetClass()->GetDefaultObject<AObolonCharacter>()->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
    FCollisionQueryParams Q(TEXT("ObolonStand"), false, Who);
    const FCollisionShape Body = FCollisionShape::MakeCapsule(Radius, Half);
    UWorld* World = GetWorld();
    // Сначала сама точка, затем круги вокруг неё: рядом может стоять мебель.
    for (int32 Ring = 0; Ring < 5; ++Ring) for (int32 K = 0; K < (Ring ? 8 : 1); ++K)
    {
        const FVector P = Feet + FVector(FMath::Cos(K * PI / 4), FMath::Sin(K * PI / 4), 0) * Ring * 35;
        FHitResult Floor;
        if (!World->LineTraceSingleByChannel(Floor, P + FVector(0, 0, 60), P - FVector(0, 0, 90), ECC_Pawn, Q) || Floor.bStartPenetrating || Floor.ImpactNormal.Z < .7) continue;
        if (Ring && World->LineTraceTestByChannel(Feet + FVector(0, 0, 70), Floor.ImpactPoint + FVector(0, 0, 70), ECC_Pawn, Q)) continue; // за стеной
        const FVector Centre = Floor.ImpactPoint + FVector(0, 0, Half + 2.5);
        FHitResult Hit;
        // Капсула опускается к полу: проверяет и потолок, и всё, что стоит на месте.
        if (World->OverlapBlockingTestByChannel(Centre, FQuat::Identity, ECC_Pawn, Body, Q)) continue;
        if (World->SweepSingleByChannel(Hit, Centre + FVector(0, 0, 8), Centre, FQuat::Identity, ECC_Pawn, Body, Q) && Hit.bStartPenetrating) continue;
        Out = Centre;
        return true;
    }
    return false;
}

// ---------------------------------------------------------------- Питание и звук

bool UObolonInteriorSubsystem::HasPower(FName Id) const
{
    const auto* Registry = UObolonWorldRegistrySubsystem::Get(this);
    for (int32 Depth = 0; Registry && Depth < 8; ++Depth)
    {
        const FObolonCellObject* O = Registry->FindObject(Id);
        const FObolonCellObjectState* S = Registry->PeekState(Id);
        const FString* On = S ? S->Values.Find(TEXT("On")) : nullptr;
        if (On ? *On != TEXT("1") : O && O->Param(TEXT("On")) != TEXT("1") && O->Param(TEXT("State")) != TEXT("Running")) return false;
        const FString* Source = O ? O->Params.Find(TEXT("Power")) : nullptr;
        if (!Source) return true;
        Id = FName(**Source);
    }
    return true;
}

void UObolonInteriorSubsystem::RefreshPower()
{
    TArray<FName> Sources;
    if (const auto* Registry = UObolonWorldRegistrySubsystem::Get(this)) Registry->GetPowerSources(Sources);
    for (const FName Id : Sources) NotifyPower(Id);
    for (AObolonInterior* A : Actors) if (A) for (const FString& Id : A->GetPowerGroups()) A->SetPower(Id, HasPower(FName(*Id)));
}

void UObolonInteriorSubsystem::NotifyPower(FName Id)
{
    const auto* Registry = UObolonWorldRegistrySubsystem::Get(this);
    TArray<FName> Queue = {Id};
    for (int32 I = 0; I < Queue.Num(); ++I)
    {
        const bool bOn = HasPower(Queue[I]);
        for (AObolonInterior* A : Actors) if (A) A->SetPower(Queue[I].ToString(), bOn);
        if (!Registry) continue;
        for (const FName Next : Registry->GetPowered(Queue[I]))
        {
            if (Queue.Contains(Next)) continue;
            Queue.Add(Next);
            if (IObolonMechanism* M = Cast<IObolonMechanism>(Registry->GetCellObjectActor(Next))) M->PowerChanged();
        }
    }
}

void UObolonInteriorSubsystem::Listen(const FVector& Eye, float Dt)
{
    if (!GetWorld()->GetAudioDeviceRaw()) return;
    if (!Wind)
    {
        USoundBase* Loop = LoadObject<USoundBase>(nullptr, TEXT("/Game/Obolon/Interiors/Audio/S_CityWind.S_CityWind"), nullptr, LOAD_NoWarn | LOAD_Quiet);
        if (Loop) Wind = UGameplayStatics::SpawnSound2D(this, Loop, .01f, 1, 0, nullptr, false, false);
    }
    const FObolonInteriorDefinition* D = Find(Occupied);
    const FName Now = D ? D->Acoustics : NAME_None;
    const bool bInside = D && Now != TEXT("Open");
    if (Wind)
    {
        // В помещении ветер и город слышны глухо, на крыше — сильнее, чем на улице.
        const float Want = bInside ? .12f : Eye.Z > 2500 ? 1.f : .45f;
        Wind->SetVolumeMultiplier(FMath::FInterpTo(Wind->VolumeMultiplier, Want, Dt, 2));
        Wind->SetLowPassFilterEnabled(bInside);
        Wind->SetLowPassFilterFrequency(700);
    }
    if (Now == Acoustics) return;
    if (!Acoustics.IsNone()) UGameplayStatics::DeactivateReverbEffect(this, TEXT("ObolonRoom"));
    Acoustics = Now;
    if (!bInside) return;
    if (UReverbEffect* Reverb = LoadObject<UReverbEffect>(nullptr, *FString::Printf(TEXT("/Game/Obolon/Interiors/Audio/RV_%s.RV_%s"), *Now.ToString(), *Now.ToString()), nullptr, LOAD_NoWarn | LOAD_Quiet))
        UGameplayStatics::ActivateReverbEffect(this, Reverb, TEXT("ObolonRoom"), 1, .8f, .6f);
}

FString UObolonInteriorSubsystem::Describe() const
{
    TMap<FString, int32> N;
    int32 Instances = 0;
    for (const FEntry& E : Entries) { ++N.FindOrAdd(StaticEnum<EObolonInteriorState>()->GetNameStringByValue(int64(E.State))); if (E.Actor.IsValid()) Instances += E.Actor->CountInstances(); }
    FString Out;
    for (const auto& P : N) Out += FString::Printf(TEXT("%s %d, "), *P.Key, P.Value);
    return Out + FString::Printf(TEXT("экземпляров %d, загрузок %d, внутри: %s"), Instances, Loads, *Occupied.ToString());
}
