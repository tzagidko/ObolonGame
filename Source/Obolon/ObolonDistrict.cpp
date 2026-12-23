#include "ObolonDistrict.h"

#include "EngineUtils.h"
#include "Landscape.h"
#include "LandscapeInfo.h"
#include "LandscapeProxy.h"
#include "NavMesh/RecastNavMesh.h"
#if WITH_EDITOR
#include "LandscapeDataAccess.h"
#include "LandscapeEdit.h"
#include "WorldPartition/WorldPartition.h"
#endif

UObolonNavigation::UObolonNavigation()
{
    bGenerateNavigationOnlyAroundNavigationInvokers = false;
}

void UObolonNavigation::PostInitProperties()
{
    Super::PostInitProperties();
    bGenerateNavigationOnlyAroundNavigationInvokers = false; // поверх значения из DefaultEngine.ini
}

bool UObolonDistrictTools::SetStreaming(UObject* WorldContext, bool bEnable)
{
#if WITH_EDITOR
    UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
    UWorldPartition* Partition = World ? World->GetWorldPartition() : nullptr;
    if (!Partition) return false;
    Partition->SetEnableStreaming(bEnable);
    World->GetWorldSettings()->MarkPackageDirty();
    return Partition->IsStreamingEnabled() == bEnable;
#else
    return false;
#endif
}

int32 UObolonDistrictTools::SetLandscapeHeights(ALandscapeProxy* Proxy, const TArray<float>& Heights, int32 Size, FVector2D Origin, float Step)
{
#if WITH_EDITOR
    if (!Proxy || Size < 2 || Heights.Num() != Size * Size || Step <= 0.f) return 0;
    ALandscape* Landscape = Proxy->GetLandscapeActor();
    ULandscapeInfo* Info = Proxy->GetLandscapeInfo();
    if (!Landscape || !Info) return 0;
    if (Landscape->CanHaveLayersContent()) Landscape->ToggleCanHaveLayersContent();

    int32 MinX = 0, MinY = 0, MaxX = 0, MaxY = 0;
    if (!Info->GetLandscapeExtent(MinX, MinY, MaxX, MaxY)) return 0;
    const FTransform ToWorld = Landscape->LandscapeActorToWorld();
    const double BaseZ = ToWorld.GetLocation().Z, ScaleZ = ToWorld.GetScale3D().Z;
    const int32 W = MaxX - MinX + 1, H = MaxY - MinY + 1;

    auto Sample = [&](double X, double Y)
    {
        const double U = FMath::Clamp((X - Origin.X) / Step, 0.0, Size - 1.0001);
        const double V = FMath::Clamp((Y - Origin.Y) / Step, 0.0, Size - 1.0001);
        const int32 I = FMath::FloorToInt(U), J = FMath::FloorToInt(V);
        const double A = U - I, B = V - J;
        auto At = [&](int32 II, int32 JJ) { return double(Heights[II * Size + JJ]); };
        return FMath::Lerp(FMath::Lerp(At(I, J), At(I + 1, J), A), FMath::Lerp(At(I, J + 1), At(I + 1, J + 1), A), B);
    };
    TArray<uint16> Data;
    Data.SetNumUninitialized(W * H);
    for (int32 Y = 0; Y < H; ++Y)
    {
        for (int32 X = 0; X < W; ++X)
        {
            const FVector P = ToWorld.TransformPosition(FVector(MinX + X, MinY + Y, 0));
            Data[Y * W + X] = LandscapeDataAccess::GetTexHeight(float((Sample(P.X, P.Y) - BaseZ) / ScaleZ));
        }
    }
    FLandscapeEditDataInterface Edit(Info);
    Edit.SetHeightData(MinX, MinY, MaxX, MaxY, Data.GetData(), 0, true);
    Edit.Flush();
    Info->ForEachLandscapeProxy([](ALandscapeProxy* Each) { Each->MarkPackageDirty(); return true; });
    return W * H;
#else
    return 0;
#endif
}

int32 UObolonDistrictTools::BuildNavigation(UObject* WorldContext)
{
    UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
    UNavigationSystemV1* Nav = World ? FNavigationSystem::GetCurrent<UNavigationSystemV1>(World) : nullptr;
    if (!Nav) return -1;
    Nav->Build();
    int32 Tiles = 0;
    for (TActorIterator<ARecastNavMesh> It(World); It; ++It) Tiles += It->GetNavMeshTilesCount();
    return Tiles;
}
