#include "ObolonEnvironment.h"
#include "Obolon.h"
#include "Components/DecalComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Data/PCGPointData.h"
#include "Elements/PCGAttributeFilter.h"
#include "Elements/PCGStaticMeshSpawner.h"
#include "Engine/StaticMesh.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpression.h"
#include "Materials/MaterialInterface.h"
#include "MeshSelectors/PCGMeshSelectorWeighted.h"
#include "MeshSelectors/PCGMeshSelectorWeightedByCategory.h"
#include "Metadata/PCGMetadata.h"
#include "Misc/CommandLine.h"
#include "Misc/Compression.h"
#include "Misc/Crc.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "PCGComponent.h"
#include "PCGContext.h"
#include "PCGGraph.h"
#include "PCGNode.h"
#include "PCGSubsystem.h"
#include "Serialization/MemoryReader.h"

DEFINE_LOG_CATEGORY_STATIC(LogObolonEnv, Log, All);

namespace
{
    // -ObolonEnvDir=<папка> подменяет Content/Obolon/Environment (проверка новой расстановки, площадка с моделями).
    FString EnvPath(const TCHAR* Name)
    {
        static const FString Dir = [] { FString D; return FParse::Value(FCommandLine::Get(), TEXT("ObolonEnvDir="), D) ? D : FPaths::ProjectContentDir() / TEXT("Obolon/Environment"); }();
        return Dir / Name;
    }

    /** PCG-графы по ступеням. Файлы строит Tools/Env/UE_Graphs.py, править их можно и руками в редакторе. */
    struct FGraphRow { const TCHAR* Name; const TCHAR* Part; int32 Step; };
    const FGraphRow GraphRows[] = {
        {TEXT("PCG_Trees"), TEXT("trees"), 0},
        {TEXT("PCG_Shrubs"), TEXT("trees"), 1},
        {TEXT("PCG_Grass"), TEXT("plants"), 2},
        {TEXT("PCG_Roadside"), TEXT("plants"), 2},
        {TEXT("PCG_Yards"), TEXT("plants"), 2},
        {TEXT("PCG_Flowerbeds"), TEXT("plants"), 2},
        {TEXT("PCG_Litter"), TEXT("litter"), 2},
    };
    UPCGGraph* LoadGraph(const TCHAR* Name)
    {
        return LoadObject<UPCGGraph>(nullptr, *FString::Printf(TEXT("/Game/Obolon/PCG/%s.%s"), Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
    }
    UStaticMesh* LoadMesh(const FString& Path)
    {
        const FString Full = FString::Printf(TEXT("%s.%s"), *Path, *FPaths::GetBaseFilename(Path));
        if (UStaticMesh* Ready = FindObject<UStaticMesh>(nullptr, *Full)) return Ready; // LoadAssets держит модели слоя в памяти
        return LoadObject<UStaticMesh>(nullptr, *Full, nullptr, LOAD_NoWarn | LOAD_Quiet);
    }
    // Ступени 1 и 2: на каком расстоянии от края ячейки ставить и убирать, см.
    constexpr double ShowAt[] = {0, 30000, 11000};
    constexpr double HideAt[] = {0, 42000, 18000};
}

bool ObolonEnv::IsOn(const TCHAR* Part)
{
    static const bool bOff = FParse::Param(FCommandLine::Get(), TEXT("ObolonNoEnv"));
    static const TArray<FString> Off = []
    {
        FString List;
        TArray<FString> Names;
        FParse::Value(FCommandLine::Get(), TEXT("ObolonEnvSkip="), List, false);
        List.ParseIntoArray(Names, TEXT(","));
        return Names;
    }();
    return !bOff && (!Part || !Off.Contains(Part));
}

TSharedPtr<ObolonEnv::FCell> ObolonEnv::LoadCell(int32 X, int32 Y, const TArray<uint8>& BaseCell)
{
    TArray<uint8> Bytes;
    const FString File = EnvPath(*FString::Printf(TEXT("Cells/e%02d_%02d.bin"), X, Y));
    if (!FPaths::FileExists(File) || !FFileHelper::LoadFileToArray(Bytes, *File)) return nullptr;
    FMemoryReader R(Bytes);
    uint32 Magic = 0, Size = 0, Crc = 0, N = 0;
    int32 I = 0, J = 0;
    R << Magic << I << J << Size << Crc;
    if (Magic != 0x3145424F || I != X || J != Y) { UE_LOG(LogObolonEnv, Error, TEXT("%s: bad header"), *File); return nullptr; }
    if (Size != uint32(BaseCell.Num()) || Crc != FCrc::MemCrc32(BaseCell.GetData(), BaseCell.Num()))
    {
        // Номера заменяемых предметов относятся к другой версии ячейки: лучше город без слоя, чем двойные фонари.
        UE_LOG(LogObolonEnv, Warning, TEXT("%s was baked for another version of the cell. Run Tools/Env/bake.py."), *File);
        return nullptr;
    }
    auto Cell = MakeShared<FCell>();
    auto Fits = [&R](int64 Count, int64 Each) { return Count * Each <= R.TotalSize() - R.Tell(); };
    R << N;
    if (!Fits(N, 4)) return nullptr;
    for (uint32 K = 0; K < N; ++K) { uint32 V = 0; R << V; Cell->Skip.Add(V); }
    R << N;
    if (!Fits(N, 2)) return nullptr;
    for (uint32 K = 0; K < N; ++K)
    {
        uint16 L = 0;
        R << L;
        if (!Fits(L, 1)) return nullptr;
        TArray<ANSICHAR> S;
        S.SetNumZeroed(L + 1);
        R.Serialize(S.GetData(), L);
        Cell->Meshes.Add(UTF8_TO_TCHAR(S.GetData()));
    }
    static_assert(sizeof(FItem) == 40 && sizeof(FLight) == 52 && sizeof(FDecal) == 48, "Layout must match Tools/Env/bake.py");
    auto Block = [&](auto& Array, int64 Each)
    {
        R << N;
        if (R.IsError() || !Fits(N, Each)) return false;
        Array.SetNum(N);
        R.Serialize(Array.GetData(), N * Each);
        return true;
    };
    if (!Block(Cell->Items, 40) || !Block(Cell->Lights, 52) || !Block(Cell->Decals, 48)) return nullptr;
    R << N;
    if (R.IsError() || !Fits(N, 1)) return nullptr;
    Cell->Raster.SetNumZeroed(FCell::Side * FCell::Side * 2);
    if (N && !FCompression::UncompressMemory(NAME_Zlib, Cell->Raster.GetData(), Cell->Raster.Num(), Bytes.GetData() + R.Tell(), N)) return nullptr;
    for (const FItem& It : Cell->Items) if (!Cell->Meshes.IsValidIndex(It.Mesh)) return nullptr;
    return Cell;
}

const TArray<ObolonEnv::FOpening>& ObolonEnv::Openings()
{
    // Строка: имя, низ и верх в метрах, затем x,y вершин по кругу.
    static const TArray<FOpening> List = []
    {
        TArray<FOpening> Out;
        TArray<FString> Rows;
        if (IsOn()) FFileHelper::LoadFileToStringArray(Rows, *EnvPath(TEXT("Openings.txt")));
        for (const FString& Row : Rows)
        {
            TArray<FString> W;
            Row.ParseIntoArrayWS(W);
            if (W.Num() < 9 || W[0].StartsWith(TEXT("#"))) continue;
            FOpening O;
            O.Id = W[0];
            O.bSigns = W[0].StartsWith(TEXT("-"));
            O.Low = FCString::Atod(*W[1]);
            O.High = FCString::Atod(*W[2]);
            for (int32 K = 3; K + 1 < W.Num(); K += 2) O.Ring.Emplace(FCString::Atod(*W[K]), FCString::Atod(*W[K + 1]));
            double Area = 0;
            for (int32 K = 0; K < O.Ring.Num(); ++K) Area += FVector2D::CrossProduct(O.Ring[K], O.Ring[(K + 1) % O.Ring.Num()]);
            if (Area < 0) Algo::Reverse(O.Ring);
            O.Box = FBox2D(O.Ring);
            Out.Add(MoveTemp(O));
        }
        return Out;
    }();
    return List;
}

bool ObolonEnv::InOpening(FVector2D P, double Margin)
{
    for (const FOpening& O : Openings())
    {
        if (O.bSigns || !O.Box.ExpandBy(Margin).IsInside(P)) continue;
        bool bIn = true;
        for (int32 K = 0; K < O.Ring.Num() && bIn; ++K)
        {
            const FVector2D A = O.Ring[K], E = (O.Ring[(K + 1) % O.Ring.Num()] - A).GetSafeNormal();
            bIn = FVector2D::CrossProduct(E, P - A) > -Margin;
        }
        if (bIn) return true;
    }
    return false;
}

int32 ObolonEnv::Cut(const FVector& Origin, TArray<FVector>& P, TArray<FVector2D>& UV, TArray<FColor>& C, TArray<int32>& Tris, bool bSigns)
{
    if (P.IsEmpty() || Openings().IsEmpty()) return 0;
    const FBox Bounds(P);
    TArray<const FOpening*> Near;
    for (const FOpening& O : Openings())
    {
        if (O.bSigns != bSigns) continue;
        const FBox2D Local(O.Box.Min * 100 - FVector2D(Origin), O.Box.Max * 100 - FVector2D(Origin));
        if (Local.Intersect(FBox2D(FVector2D(Bounds.Min), FVector2D(Bounds.Max)))) Near.Add(&O);
    }
    if (Near.IsEmpty()) return 0;

    struct FCorner { FVector P; FVector2D UV; FLinearColor C; };
    using FPoly = TArray<FCorner, TInlineAllocator<8>>;
    int32 Count = 0;
    TArray<int32> Out;
    Out.Reserve(Tris.Num());
    for (int32 T = 0; T + 2 < Tris.Num(); T += 3)
    {
        FBox2D Flat(ForceInit);
        double Low = MAX_dbl, High = -MAX_dbl;
        for (int32 K = 0; K < 3; ++K)
        {
            const FVector& V = P[Tris[T + K]];
            Flat += FVector2D(V);
            Low = FMath::Min(Low, V.Z);
            High = FMath::Max(High, V.Z);
        }
        TArray<FPoly> Pieces;
        bool bCut = false;
        for (const FOpening* O : Near)
        {
            if (High < O->Low * 100 || Low > O->High * 100) continue;
            const FBox2D Local(O->Box.Min * 100 - FVector2D(Origin), O->Box.Max * 100 - FVector2D(Origin));
            if (!Local.Intersect(Flat)) continue;
            if (Pieces.IsEmpty() && !bCut)
            {
                FPoly Whole;
                for (int32 K = 0; K < 3; ++K)
                {
                    const int32 V = Tris[T + K];
                    Whole.Add({P[V], UV[V], FLinearColor(C[V].R, C[V].G, C[V].B, C[V].A)});
                }
                Pieces.Add(MoveTemp(Whole));
            }
            // Режем каждой стороной проёма: то, что снаружи стороны, остаётся; остаток внутри всех сторон пропадает.
            TArray<FPoly> Next;
            for (FPoly& Piece : Pieces)
            {
                FPoly Rest = Piece;
                TArray<FPoly> Kept;
                for (int32 K = 0; K < O->Ring.Num() && Rest.Num() > 2; ++K)
                {
                    const FVector2D A = O->Ring[K] * 100 - FVector2D(Origin);
                    const FVector2D E = (O->Ring[(K + 1) % O->Ring.Num()] - O->Ring[K]).GetSafeNormal();
                    FPoly In, Outside;
                    for (int32 I = 0; I < Rest.Num(); ++I)
                    {
                        const FCorner& U = Rest[I];
                        const FCorner& W = Rest[(I + 1) % Rest.Num()];
                        const double Du = FVector2D::CrossProduct(E, FVector2D(U.P) - A), Dw = FVector2D::CrossProduct(E, FVector2D(W.P) - A);
                        (Du >= 0 ? In : Outside).Add(U);
                        if ((Du >= 0) != (Dw >= 0))
                        {
                            const double S = Du / (Du - Dw);
                            const FCorner M{FMath::Lerp(U.P, W.P, S), FMath::Lerp(U.UV, W.UV, S), FMath::Lerp(U.C, W.C, float(S))};
                            In.Add(M);
                            Outside.Add(M);
                        }
                    }
                    if (Outside.Num() > 2) Kept.Add(MoveTemp(Outside));
                    Rest = MoveTemp(In);
                }
                double Area = 0;
                for (int32 I = 2; I < Rest.Num(); ++I) Area += FVector::CrossProduct(Rest[I - 1].P - Rest[0].P, Rest[I].P - Rest[0].P).Size();
                if (Area > 1) { bCut = true; Next.Append(MoveTemp(Kept)); } // проём задел треугольник
                else Next.Add(MoveTemp(Piece));
            }
            Pieces = MoveTemp(Next);
        }
        if (!bCut) { Out.Add(Tris[T]); Out.Add(Tris[T + 1]); Out.Add(Tris[T + 2]); continue; }
        ++Count;
        for (const FPoly& Piece : Pieces)
        {
            const int32 First = P.Num();
            for (const FCorner& V : Piece)
            {
                P.Add(V.P);
                UV.Add(V.UV);
                auto Byte = [](float F) { return uint8(FMath::Clamp(FMath::RoundToInt32(F), 0, 255)); };
                C.Add(FColor(Byte(V.C.R), Byte(V.C.G), Byte(V.C.B), Byte(V.C.A)));
            }
            for (int32 I = 2; I < Piece.Num(); ++I)
            {
                if (FVector::CrossProduct(Piece[I - 1].P - Piece[0].P, Piece[I].P - Piece[0].P).SizeSquared() < 1) continue;
                Out.Add(First);
                Out.Add(First + I - 1);
                Out.Add(First + I);
            }
        }
    }
    Tris = MoveTemp(Out);
    return Count;
}

TArray<UObject*> ObolonEnv::LoadAssets()
{
    TArray<UObject*> Out;
    if (!IsOn()) return Out;
    TArray<FString> Rows;
    FFileHelper::LoadFileToStringArray(Rows, *EnvPath(TEXT("Meshes.txt")));
    int32 Missing = 0;
    for (const FString& Row : Rows)
    {
        if (Row.IsEmpty()) continue;
        if (UStaticMesh* M = LoadMesh(Row)) Out.Add(M);
        else { ++Missing; UE_LOG(LogObolonEnv, Warning, TEXT("Missing mesh %s"), *Row); }
    }
    int32 Graphs = 0;
    for (const FGraphRow& Row : GraphRows) if (UPCGGraph* G = LoadGraph(Row.Name)) { Out.Add(G); ++Graphs; }
    UE_LOG(LogObolonEnv, Display, TEXT("Environment: %d meshes, %d missing, %d of %d graphs, %d openings"), Out.Num() - Graphs, Missing, Graphs, int32(UE_ARRAY_COUNT(GraphRows)), Openings().Num());
    return Out;
}

void ObolonEnv::DropCache(UWorld* World, TArray<TWeakObjectPtr<UPCGPointData>>& Spent)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(ObEnv_DropCache);
    UPCGSubsystem* S = UPCGSubsystem::GetInstance(World);
    if (!S) return;
    S->FlushCache();
    // Данные, которые хранит сам компонент или ассет, лежат не в TransientPackage, их не трогаем.
    ForEachObjectOfClass(UPCGPointData::StaticClass(), [&](UObject* O)
    {
        if (O->GetOuter() == GetTransientPackage() && !O->IsTemplate()) Spent.Add(CastChecked<UPCGPointData>(O));
    });
}

void ObolonEnv::Release(UPCGPointData& Points)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(ObEnv_Release);
    Points.GetMutablePoints().Empty();
    if (!Points.Metadata) return;
    TArray<FName> Names;
    TArray<EPCGMetadataTypes> Types;
    Points.Metadata->GetAttributes(Names, Types);
    for (FName Name : Names) Points.Metadata->DeleteAttribute(Name);
}

double ObolonEnv::GroundZ(const FObolonGround& City, FVector2D P)
{
    FVector2D Corner;
    double Pitch = 1;
    int32 Side = 0;
    AObolonCity::GetGrid(Corner, Pitch, Side);
    // Узел хранит высоту центра своей клетки.
    const FVector2D G = (P - Corner) / Pitch - FVector2D(.5, .5);
    const FVector2D F(FMath::Floor(G.X), FMath::Floor(G.Y)), T = G - F;
    double Z[4], Low = MAX_dbl, High = -MAX_dbl;
    for (int32 K = 0; K < 4; ++K)
    {
        Z[K] = City.Z(Corner + (F + FVector2D(K & 1, K >> 1) + FVector2D(.5, .5)) * Pitch);
        Low = FMath::Min(Low, Z[K]);
        High = FMath::Max(High, Z[K]);
    }
    if (High - Low > 11) return City.Z(P);
    return FMath::Lerp(FMath::Lerp(Z[0], Z[1], T.X), FMath::Lerp(Z[2], Z[3], T.X), T.Y);
}

const TArray<ObolonEnv::FPlant>& ObolonEnv::Plants(int32 X, int32 Y)
{
    static const TMap<FIntPoint, TArray<FPlant>> All = []
    {
        TMap<FIntPoint, TArray<FPlant>> Out;
        TArray<FString> Rows;
        FFileHelper::LoadFileToStringArray(Rows, *EnvPath(TEXT("Plants.txt")));
        FVector2D Corner;
        double Side = 1;
        int32 Count = 0;
        AObolonCity::GetCells(Corner, Side, Count);
        for (const FString& Row : Rows)
        {
            TArray<FString> W;
            Row.ParseIntoArrayWS(W);
            if (W.Num() < 7) continue;
            FPlant T;
            T.Id = FCString::Atoi(*W[0]);
            T.P = FVector(FCString::Atod(*W[1]), FCString::Atod(*W[2]), FCString::Atod(*W[3]));
            T.Species = FName(*W[4]);
            T.Height = FCString::Atof(*W[5]);
            T.bOsm = W[6] == TEXT("1");
            const FVector2D C = (FVector2D(T.P) / 100 - Corner) / Side;
            Out.FindOrAdd(FIntPoint(FMath::FloorToInt32(C.X), FMath::FloorToInt32(C.Y))).Add(T);
        }
        return Out;
    }();
    static const TArray<FPlant> Nothing;
    const TArray<FPlant>* Found = All.Find(FIntPoint(X, Y));
    return Found ? *Found : Nothing;
}

// ---------------------------------------------------------------- Ячейка

UObolonCellEnvironment::UObolonCellEnvironment()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UObolonCellEnvironment::Begin(TSharedPtr<ObolonEnv::FCell> InData, FIntPoint InTile)
{
    Data = InData;
    Tile = InTile;
    Place(0);
}

bool UObolonCellEnvironment::IsBusy() const
{
    if (NextJob < Jobs.Num() || Seeds.Num()) return true;
    for (const UPCGComponent* G : Graphs) if (G && G->IsGenerating()) return true;
    return false;
}

FString UObolonCellEnvironment::Describe() const
{
    int32 Growing = 0;
    for (const UPCGComponent* G : Graphs) Growing += G && G->IsGenerating();
    return FString::Printf(TEXT("%s: steps %d%d%d, jobs %d of %d, seeds %d, graphs %d of %d"), *Tile.ToString(), bOn[0], bOn[1], bOn[2], NextJob, Jobs.Num(), Seeds.Num(), Growing, Graphs.Num());
}

bool UObolonCellEnvironment::Work(double Deadline)
{
    if (NextJob < Jobs.Num())
    {
        TRACE_CPUPROFILER_EVENT_SCOPE(ObEnv_Work);
        do
        {
            // Дело забирается из очереди до запуска: оно само может добавить новые.
            const TUniqueFunction<void()> Job = MoveTemp(Jobs[NextJob++]);
            Job();
        }
        while (NextJob < Jobs.Num() && FPlatformTime::Seconds() < Deadline);
        if (NextJob < Jobs.Num()) return false;
        Jobs.Reset();
        NextJob = 0;
    }
    for (int32 I = 0; I < Seeds.Num(); ++I)
    {
        if (!Seeds[I].Task.IsCompleted()) continue;
        const FSeed Seed = Seeds[I];
        Seeds.RemoveAt(I);
        Sow(Seed);
        break; // один граф за раз
    }
    return true;
}

bool UObolonCellEnvironment::Leave(double Deadline)
{
    if (!bLeaving)
    {
        bLeaving = true;
        Jobs.Reset(); // недостроенное уже не нужно
        NextJob = 0;
        for (int32 Step : {2, 1, 0}) Remove(Step);
    }
    return Work(Deadline);
}

TSharedPtr<ObolonEnv::FPointSet> UObolonCellEnvironment::FindPoints(const ObolonEnv::FPointQuery& Query) const
{
    for (const auto& Pair : Points) if (Pair.Key == Query) return Pair.Value;
    return nullptr;
}

void UObolonCellEnvironment::DropPoints(const ObolonEnv::FPointQuery& Query)
{
    const int32 I = Points.IndexOfByPredicate([&](const auto& Pair) { return Pair.Key == Query; });
    if (I != INDEX_NONE) Points.RemoveAtSwap(I);
}

bool UObolonCellEnvironment::Refresh(double Distance)
{
    if (!Data || bLeaving) return false;
    if (!bOn[0]) { bOn[0] = true; Grow(0); return true; }
    for (int32 Step = 1; Step < 3; ++Step)
    {
        // Проверка всей карты (-PassMap) смотрит девять ячеек сразу: мелкие предметы ставятся дальше обычного.
        static const double Wider = FParse::Param(FCommandLine::Get(), TEXT("ObolonEnvWide")) ? 2.4 : 1;
        if (!bOn[Step] && Distance < ShowAt[Step] * Wider) { bOn[Step] = true; Place(Step); Grow(Step); return true; }
        if (bOn[Step] && Distance > HideAt[Step] * Wider) { bOn[Step] = false; Remove(Step); return true; }
    }
    return false;
}

void UObolonCellEnvironment::Place(int32 Step)
{
    using namespace ObolonEnv;
    TRACE_CPUPROFILER_EVENT_SCOPE(ObEnv_Place);
    // Каждая группа предметов, лампа и декаль — отдельное дело очереди: Work выполняет их по нескольку за кадр.
    auto Add = [this, Step](USceneComponent* C)
    {
        AActor* Owner = GetOwner();
        Owner->AddInstanceComponent(C);
        C->SetupAttachment(Owner->GetRootComponent());
        C->SetMobility(EComponentMobility::Movable);
        C->SetUsingAbsoluteLocation(true); // координаты файла — мировые
        C->SetUsingAbsoluteRotation(true);
        if (Step) (Step == 1 ? Mid : Small).Add(C);
    };
    if (IsOn(TEXT("props")))
    {
        TMap<uint32, TArray<FTransform>> Batches;
        for (const FItem& It : Data->Items)
        {
            const int32 At = It.Flags & Near ? 2 : It.Flags & Large ? 0 : 1;
            if (At != Step) continue;
            Batches.FindOrAdd(uint32(It.Mesh) | uint32(It.Flags) << 16).Emplace(FRotator(It.R.X, It.R.Y, It.R.Z), FVector(It.P), FVector(It.S));
        }
        for (auto& Pair : Batches) Jobs.Add([this, Add, Key = Pair.Key, At = MoveTemp(Pair.Value)]
        {
            UStaticMesh* Mesh = LoadMesh(Data->Meshes[Key & 0xffff]);
            if (!Mesh) return;
            const uint32 Flags = Key >> 16;
            auto* C = NewObject<UInstancedStaticMeshComponent>(GetOwner());
            C->SetStaticMesh(Mesh);
            Add(C);
            if (Flags & NoCollision) C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            else { C->SetCollisionProfileName(TEXT("BlockAll")); C->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore); }
            C->SetCanEverAffectNavigation(false);
            C->bReceivesDecals = (Flags & Under) != 0; // под землёй грязь и трещины ложатся на стены, на улице предметы чистые
            if (Flags & NoShadow) C->SetCastShadow(false);
            const float Far = FMath::Clamp(float(Mesh->GetBounds().SphereRadius) * 190.f, 6000.f, 85000.f);
            if (!(Flags & Large)) C->SetCullDistances(int32(Far * .85f), int32(Far));
            C->AddInstances(At, false, true);
            C->RegisterComponent();
        });
    }
    if (Step != 2) return;
    if (IsOn(TEXT("lights"))) for (const FLight& Light : Data->Lights) Jobs.Add([this, Add, L = Light]
    {
        UPointLightComponent* C = L.Cone > 0 ? NewObject<USpotLightComponent>(GetOwner()) : NewObject<UPointLightComponent>(GetOwner());
        Add(C);
        C->SetWorldLocationAndRotation(FVector(L.P), FRotator(L.Pitch, L.Yaw, 0));
        C->SetIntensityUnits(ELightUnits::Candelas);
        C->SetIntensity(L.Power);
        C->SetLightColor(L.Color);
        C->SetAttenuationRadius(L.Radius);
        C->SetCastShadows((L.Flags & 1) != 0);
        C->SetSourceRadius(6);
        C->MaxDrawDistance = 2500 + L.Radius * 5; // лампы перехода с радиусом 5-7 м не считаются с другой стороны площади
        C->MaxDistanceFadeRange = 1200;
        if (auto* Spot = Cast<USpotLightComponent>(C)) { Spot->SetOuterConeAngle(L.Cone); Spot->SetInnerConeAngle(L.Cone * .55f); }
        C->RegisterComponent();
        if (L.Flags & 2) { Flicker.Add(C); FlickerPower.Add(L.Power); SetComponentTickEnabled(true); }
    });
    if (IsOn(TEXT("decals")) && Data->Decals.Num())
    {
        UMaterialInterface* Look = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/CityMaterials/M_Decal.M_Decal"), nullptr, LOAD_NoWarn | LOAD_Quiet);
        UMaterialInterface* Water = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Obolon/Materials/M_EnvPuddle.M_EnvPuddle"), nullptr, LOAD_NoWarn | LOAD_Quiet);
        for (const FDecal& Decal : Data->Decals)
        {
            const bool bWater = Decal.Tile >= 100; // лужа: тёмная гладкая вода, отражает лампы
            if (bWater ? !Water : !Look) continue;
            Jobs.Add([this, Add, D = Decal, Paint = TStrongObjectPtr<UMaterialInterface>(bWater ? Water : Look)]
            {
                auto* C = NewObject<UDecalComponent>(GetOwner());
                Add(C);
                C->SetDecalMaterial(Paint.Get());
                C->DecalSize = FVector(D.S);
                C->SetWorldLocationAndRotation(FVector(D.P), FRotator(D.R.X, D.R.Y, D.R.Z));
                C->SetDecalColor(FLinearColor(D.Tile / 15.f, D.Bright, 0, D.Alpha));
                C->SetFadeScreenSize(.006f);
                C->SortOrder = 2;
                C->RegisterComponent();
            });
        }
    }
}

void UObolonCellEnvironment::Grow(int32 Step)
{
    const AObolonCity* City = AObolonCity::Get(this);
    if (!City) return;
    for (int32 Row = 0; Row < int32(UE_ARRAY_COUNT(GraphRows)); ++Row)
    {
        if (GraphRows[Row].Step != Step || !ObolonEnv::IsOn(GraphRows[Row].Part)) continue;
        const UPCGGraph* Graph = LoadGraph(GraphRows[Row].Name);
        if (!Graph) continue;
        TArray<ObolonEnv::FPointQuery> Queries;
        for (const UPCGNode* Node : Graph->GetNodes())
            if (const auto* S = Node ? Cast<UPCGObolonPointsSettings>(Node->GetSettings()) : nullptr) Queries.Emplace(*S);
        FSeed& Seed = Seeds.AddDefaulted_GetRef();
        Seed.Row = Row;
        Seed.Step = Step;
        Seed.Task = UE::Tasks::Launch(TEXT("ObolonPoints"), [Queries = MoveTemp(Queries), Cell = Data, Where = Tile, Ground = City->GetGround()]
        {
            FPoints Out;
            for (const auto& Q : Queries) Out.Emplace(Q, ObolonEnv::MakePoints(Q, *Cell, Where, *Ground));
            return Out;
        }, UE::Tasks::ETaskPriority::BackgroundNormal);
    }
}

void UObolonCellEnvironment::Sow(const FSeed& Seed)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(ObEnv_Sow);
    UPCGGraph* Graph = LoadGraph(GraphRows[Seed.Row].Name);
    if (!Graph) return;
    Points.Append(const_cast<FSeed&>(Seed).Task.GetResult());
    auto* C = NewObject<UPCGComponent>(GetOwner(), GraphRows[Seed.Row].Name);
    GetOwner()->AddInstanceComponent(C);
    C->GenerationTrigger = EPCGComponentGenerationTrigger::GenerateOnDemand;
    // Seed ячейки постоянный: повторная загрузка даёт те же растения.
    C->Seed = 20251222 + 1009 * Tile.X + 9176 * Tile.Y;
    C->RegisterComponent();
    C->SetGraphLocal(Graph);
    C->GenerateLocal(true);
    Graphs.Add(C);
}

void UObolonCellEnvironment::Remove(int32 Step)
{
    Seeds.RemoveAll([&](const FSeed& S) { return S.Step == Step; });
    for (auto It = Graphs.CreateIterator(); It; ++It)
    {
        const FGraphRow* Row = Algo::FindByPredicate(GraphRows, [&](const FGraphRow& R) { return *It && (*It)->GetFName().GetPlainNameString() == R.Name; });
        if (!*It || !Row || Row->Step != Step) continue;
        Jobs.Add([G = TWeakObjectPtr<UPCGComponent>(*It)]
        {
            if (!G.IsValid()) return;
            TRACE_CPUPROFILER_EVENT_SCOPE(ObEnv_Remove);
            if (G->IsGenerating()) G->CancelGeneration();
            G->CleanupLocalImmediate(true, true);
            G->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_NonTransactional);
            G->DestroyComponent();
        });
        It.RemoveCurrent();
    }
    if (!Step) return; // крупное уходит вместе с ячейкой
    auto& Parts = Step == 1 ? Mid : Small;
    for (USceneComponent* Part : Parts) Jobs.Add([C = TWeakObjectPtr<USceneComponent>(Part)] { if (C.IsValid()) C->DestroyComponent(); });
    Parts.Reset();
    if (Step == 2) { Flicker.Reset(); FlickerPower.Reset(); SetComponentTickEnabled(false); }
}

void UObolonCellEnvironment::EndPlay(const EEndPlayReason::Type Reason)
{
    for (const FSeed& Seed : Seeds) Seed.Task.Wait(); // карта закрывается: фоновый расчёт не должен пережить игру
    Seeds.Reset();
    Super::EndPlay(Reason);
}

void UObolonCellEnvironment::TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Function)
{
    Super::TickComponent(Dt, Type, Function);
    // Неисправная лампа: почти всё время горит, иногда проседает короткими сериями. Без стробоскопа.
    const float T = GetWorld()->GetTimeSeconds();
    for (int32 I = 0; I < Flicker.Num(); ++I)
    {
        if (!Flicker[I]) continue;
        const float Slow = FMath::PerlinNoise1D(T * .35f + I * 17.3f), Fast = FMath::PerlinNoise1D(T * 6.f + I * 5.1f);
        const float K = Slow > .12f ? FMath::Clamp(.62f + Fast * .75f, .25f, 1.f) : 1.f;
        Flicker[I]->SetIntensity(FlickerPower[I] * K);
    }
}

// ---------------------------------------------------------------- Узел PCG

TArray<FPCGPinProperties> UPCGObolonPointsSettings::OutputPinProperties() const
{
    TArray<FPCGPinProperties> Pins;
    Pins.Emplace(PCGPinConstants::DefaultOutputLabel, EPCGDataType::Point);
    Pins.Emplace(TEXT("Excluded"), EPCGDataType::Point);
    return Pins;
}

FPCGElementPtr UPCGObolonPointsSettings::CreateElement() const { return MakeShared<FPCGObolonPointsElement>(); }

ObolonEnv::FPointQuery::FPointQuery(const UPCGObolonPointsSettings& S)
    : Source(S.Source), Spacing(S.Spacing), Lift(S.Lift), NominalHeight(S.NominalHeight), Salt(S.Salt), Surfaces(S.Surfaces),
      bOffRoad(!S.bAllowRoadPlacement && !S.bIntentionalRoadObstacle && !S.bIgnoreRoadExclusion) {}

TSharedPtr<ObolonEnv::FPointSet> ObolonEnv::MakePoints(const FPointQuery& Query, const FCell& Data, FIntPoint Tile, const FObolonGround& City)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(ObEnv_Points);
    auto Out = MakeShared<FPointSet>();
    auto Reject = [&](const FTransform& At, int32 Id, FName Reason)
    {
        Out->Bad.Emplace(At, 1.f, Id);
        Out->BadId.Add(Id);
        Out->Why.Add(Reason);
    };
    FVector2D Corner;
    double Side = 0;
    int32 Num = 0;
    AObolonCity::GetCells(Corner, Side, Num);
    Corner += FVector2D(Tile) * Side;
    const double Pitch = Side / FCell::Side;
    auto Sample = [&](FVector2D P)
    {
        const int32 I = FMath::Clamp(FMath::FloorToInt32((P.X - Corner.X) / Pitch), 0, FCell::Side - 1), J = FMath::Clamp(FMath::FloorToInt32((P.Y - Corner.Y) / Pitch), 0, FCell::Side - 1);
        return Data.At(I, J);
    };

    if (Query.Source == EObolonPointSource::Vegetation)
    {
        for (const FPlant& T : Plants(Tile.X, Tile.Y))
        {
            const FVector2D P = FVector2D(T.P) / 100;
            const uint32 H = HashCombineFast(GetTypeHash(T.Id), uint32(Query.Salt) * 2654435761u);
            FRandomStream Rng(int32(H & 0x7fffffff));
            FTransform At(FRotator(0, Rng.FRandRange(0.f, 360.f), 0), FVector(T.P.X, T.P.Y, GroundZ(City, P) + Query.Lift), FVector(T.Height / Query.NominalHeight));
            const uint16 Grid = City.Read(P);
            const uint8 Surface = Sample(P) & 15;
            const FName Reason = Grid & 0x8000 ? TEXT("outside") : Grid & 0x2000 ? TEXT("building") : Grid & 0x4000 ? TEXT("water") : Grid & 0x1000 && Query.bOffRoad ? TEXT("road")
                : InOpening(P, 1.5) ? TEXT("opening") : Surface == Blocked ? TEXT("reserved") : TEXT("");
            if (!Reason.IsNone()) { Reject(At, T.Id, Reason); continue; }
            Out->Good.Emplace(At, Rng.FRandRange(.001f, 1.f), int32(H & 0x7fffffff));
            Out->Id.Add(T.Id);
            Out->Species.Add(T.Species.ToString());
            Out->Height.Add(T.Height);
            Out->Osm.Add(T.bOsm ? 1 : 0);
        }
        return Out;
    }

    uint32 Mask = 0;
    for (int32 S : Query.Surfaces) Mask |= 1u << S;
    if (!Mask) Mask = ~(1u << None | 1u << Road | 1u << Building | 1u << Water | 1u << Blocked);
    if (Query.bOffRoad) Mask &= ~(1u << Road);
    const double Gap = FMath::Max(.4f, Query.Spacing);
    // Решётка общая для всего города, поэтому на стыке ячеек точки не двоятся и не пропадают.
    const int32 I0 = FMath::FloorToInt32(Corner.X / Gap) - 1, I1 = FMath::CeilToInt32((Corner.X + Side) / Gap) + 1;
    const int32 J0 = FMath::FloorToInt32(Corner.Y / Gap) - 1, J1 = FMath::CeilToInt32((Corner.Y + Side) / Gap) + 1;
    for (int32 J = J0; J <= J1; ++J) for (int32 I = I0; I <= I1; ++I)
    {
        const uint32 H = HashCombineFast(HashCombineFast(uint32(I) * 73856093u, uint32(J) * 19349663u), uint32(Query.Salt) * 83492791u);
        FRandomStream Rng(int32(H & 0x7fffffff));
        const FVector2D P((I + .5 + Rng.FRandRange(-.46f, .46f)) * Gap, (J + .5 + Rng.FRandRange(-.46f, .46f)) * Gap);
        if (P.X < Corner.X || P.Y < Corner.Y || P.X >= Corner.X + Side || P.Y >= Corner.Y + Side) continue;
        const uint16 V = Sample(P);
        if (!(Mask & 1u << (V & 15))) continue;
        const uint16 Grid = City.Read(P);
        const int32 PointId = int32(H & 0x7fffffff);
        const FTransform At(FRotator(0, Rng.FRandRange(0.f, 360.f), 0), FVector(P * 100, GroundZ(City, P) + Query.Lift));
        // Карта шагом 0,75 м грубее настоящих границ: проверяем ещё раз по сетке города.
        const FName Reason = Grid & 0x8000 ? TEXT("outside") : Grid & 0x2000 ? TEXT("building") : Grid & 0x4000 ? TEXT("water")
            : Grid & 0x1000 && Query.bOffRoad ? TEXT("road") : InOpening(P, .6) ? TEXT("opening") : TEXT("");
        if (!Reason.IsNone()) { Reject(At, PointId, Reason); continue; }
        // Плотность — пятна из шума: граф отсекает её порогом, трава растёт островами.
        const float Noise = .5f + .5f * FMath::PerlinNoise2D(P * .11 + FVector2D(Query.Salt * 13.7)) + .22f * FMath::PerlinNoise2D(P * .41);
        Out->Good.Emplace(At, FMath::Clamp(Noise, 0.f, 1.f), PointId);
        Out->Id.Add(PointId);
        Out->Surface.Add(V & 15);
        Out->Zone.Add((V >> 4) & 15);
        Out->Wall.Add(((V >> 8) & 15) * .5f);
        Out->Road.Add((V >> 12) * .5f);
        Out->Pick.Add(Rng.FRand());
    }
    return Out;
}

bool FPCGObolonPointsElement::ExecuteInternal(FPCGContext* Context) const
{
    using namespace ObolonEnv;
    TRACE_CPUPROFILER_EVENT_SCOPE(ObEnv_PointsToPCG);
    const auto* Settings = Context->GetInputSettings<UPCGObolonPointsSettings>();
    const UPCGComponent* Source = Context->SourceComponent.Get();
    const AObolonCell* Cell = Source ? Cast<AObolonCell>(Source->GetOwner()) : nullptr;
    UObolonCellEnvironment* Env = Cell ? Cell->Environment.Get() : nullptr;
    const AObolonCity* City = Cell ? AObolonCity::Get(Cell) : nullptr;
    const FPointQuery Query(*Settings);
    TSharedPtr<FPointSet> Set = Env ? Env->FindPoints(Query) : nullptr;
    const bool bKept = Set.IsValid();
    if (!bKept)
    {
        // Так бывает, только если граф запустили не из UObolonCellEnvironment.
        Set = Env && Env->GetData() && City ? MakePoints(Query, *Env->GetData(), Env->GetTile(), *City->GetGround()) : MakeShared<FPointSet>();
    }
    auto NewSet = [&](FName Pin)
    {
        UPCGPointData* D = FPCGContext::NewObject_AnyThread<UPCGPointData>(Context);
        FPCGTaggedData& T = Context->OutputData.TaggedData.Emplace_GetRef();
        T.Data = D;
        T.Pin = Pin;
        return D;
    };
    auto Enter = [](UPCGPointData* D, TArray<FPCGPoint>& From, TArray<int64>& Keys)
    {
        TArray<int64> None;
        None.Init(PCGInvalidEntryKey, From.Num());
        Keys = D->Metadata->AddEntries(None);
        for (int32 I = 0; I < From.Num(); ++I) From[I].MetadataEntry = Keys[I];
        D->GetMutablePoints() = MoveTemp(From);
    };
    if (Set->Stage == 0)
    {
        UPCGPointData* Good = NewSet(PCGPinConstants::DefaultOutputLabel);
        UPCGPointData* Bad = NewSet(TEXT("Excluded"));
        if (Env) for (FName Reason : Set->Why) ++Env->Rejected.FindOrAdd(Reason);
        Enter(Good, Set->Good, Set->Keys);
        // Отброшенные точки графам города не нужны: они заполняются, только если к выводу Excluded что-то подключено.
        const UPCGPin* Pin = Context->Node ? Context->Node->GetOutputPin(TEXT("Excluded")) : nullptr;
        if (Pin && Pin->IsConnected())
        {
            TArray<int64> Keys;
            Enter(Bad, Set->Bad, Keys);
            Bad->Metadata->CreateAttribute<int32>(TEXT("PointId"), 0, false, false)->SetValues(Keys, Set->BadId);
            Bad->Metadata->CreateAttribute<FName>(TEXT("Reason"), NAME_None, false, false)->SetValues(Keys, Set->Why);
        }
        ++Set->Stage;
    }
    UPCGMetadata* Meta = CastChecked<const UPCGPointData>(Context->OutputData.TaggedData[0].Data)->Metadata;
    // Имя столбца и его значения; порядок и типы те же, что видны в редакторе графа.
    auto Column = [&]<typename T>(const TCHAR* Name, const TArray<T>& Values) { Meta->CreateAttribute<T>(Name, T(), false, false)->SetValues(TArrayView<const int64>(Set->Keys), TArrayView<const T>(Values)); };
    const bool bPlants = Settings->Source == EObolonPointSource::Vegetation;
    const TFunction<void()> Columns[] = {
        [&] { Column(TEXT("PointId"), Set->Id); },
        [&] { bPlants ? Column(TEXT("Species"), Set->Species) : Column(TEXT("Surface"), Set->Surface); },
        [&] { bPlants ? Column(TEXT("Height"), Set->Height) : Column(TEXT("Zone"), Set->Zone); },
        [&] { bPlants ? Column(TEXT("Osm"), Set->Osm) : Column(TEXT("WallDist"), Set->Wall); },
        [&] { if (!bPlants) Column(TEXT("RoadDist"), Set->Road); },
        [&] { if (!bPlants) Column(TEXT("Pick"), Set->Pick); },
    };
    while (Set->Stage <= int32(UE_ARRAY_COUNT(Columns)))
    {
        if (bKept && Context->ShouldStop()) return false; // продолжение в следующем кадре
        Columns[Set->Stage++ - 1]();
    }
    if (bKept) Env->DropPoints(Query);
    return true;
}

bool UObolonEnvTools::ConnectOffset(UMaterial* Material, UMaterialExpression* From)
{
#if WITH_EDITOR
    if (FExpressionInput* Input = Material && From ? Material->GetExpressionInputForProperty(MP_WorldPositionOffset) : nullptr)
    {
        Input->Connect(0, From);
        return true;
    }
#endif
    return false;
}

bool UObolonEnvTools::SetRange(UPCGSettings* Filter, FName Attribute, float Min, float Max, bool bInteger)
{
    auto* F = Cast<UPCGAttributeFilteringRangeSettings>(Filter);
    if (!F) return false;
    F->TargetAttribute.SetAttributeName(Attribute);
    auto Set = [&](FPCGAttributeFilterThresholdSettings& T, float V)
    {
        T.bInclusive = true;
        T.bUseConstantThreshold = true;
        T.AttributeTypes.Type = bInteger ? EPCGMetadataTypes::Integer32 : EPCGMetadataTypes::Float;
        T.AttributeTypes.FloatValue = V;
        T.AttributeTypes.Int32Value = FMath::RoundToInt32(V);
    };
    Set(F->MinThreshold, Min);
    Set(F->MaxThreshold, Max);
    return true;
}

bool UObolonEnvTools::AddMesh(UPCGSettings* Spawner, FName CategoryAttribute, const FString& Category, UStaticMesh* Mesh, int32 Weight, float CullEnd, bool bShadow, bool bCollision, UMaterialInterface* Material)
{
    auto* S = Cast<UPCGStaticMeshSpawnerSettings>(Spawner);
    if (!S || !Mesh) return false;
    // В 5.5 выбор по категории с этим флагом падает, если у части точек категории нет в списке (кусты в графе деревьев).
    S->bApplyMeshBoundsToPoints = false;
    FPCGMeshSelectorWeightedEntry E(Mesh, Weight);
    E.Descriptor.InstanceStartCullDistance = int32(CullEnd * 80);
    E.Descriptor.InstanceEndCullDistance = int32(CullEnd * 100);
    E.Descriptor.bCastShadow = bShadow;
    E.Descriptor.bReceivesDecals = false;
    E.Descriptor.bUseDefaultCollision = false;
    E.Descriptor.BodyInstance.SetCollisionProfileName(bCollision ? TEXT("BlockAll") : TEXT("NoCollision"));
    if (bCollision) E.Descriptor.BodyInstance.SetResponseToChannel(ECC_Camera, ECR_Ignore); // ствол не дёргает камеру машины
    E.Descriptor.WorldPositionOffsetDisableDistance = 9000; // дальше ветра не видно
    if (Material) for (const FStaticMaterial& M : Mesh->GetStaticMaterials())
        E.Descriptor.OverrideMaterials.Add(M.MaterialSlotName.ToString().Contains(TEXT("Foliage")) || !M.MaterialInterface ? Material : M.MaterialInterface.Get());
    if (Category.IsEmpty())
    {
        if (!Cast<UPCGMeshSelectorWeighted>(S->MeshSelectorParameters)) S->SetMeshSelectorType(UPCGMeshSelectorWeighted::StaticClass());
        CastChecked<UPCGMeshSelectorWeighted>(S->MeshSelectorParameters)->MeshEntries.Add(E);
        return true;
    }
    if (!Cast<UPCGMeshSelectorWeightedByCategory>(S->MeshSelectorParameters)) S->SetMeshSelectorType(UPCGMeshSelectorWeightedByCategory::StaticClass());
    auto* By = CastChecked<UPCGMeshSelectorWeightedByCategory>(S->MeshSelectorParameters);
    By->CategoryAttribute = CategoryAttribute;
    FPCGWeightedByCategoryEntryList* List = By->Entries.FindByPredicate([&](const FPCGWeightedByCategoryEntryList& L) { return L.CategoryEntry == Category; });
    if (!List) { List = &By->Entries.AddDefaulted_GetRef(); List->CategoryEntry = Category; }
    List->WeightedMeshEntries.Add(E);
    return true;
}

void UObolonEnvTools::MoveNode(UPCGNode* Node, int32 X, int32 Y, FName Title)
{
#if WITH_EDITOR
    if (!Node) return;
    Node->SetNodePosition(X, Y);
    if (!Title.IsNone()) Node->NodeTitle = Title;
#endif
}
