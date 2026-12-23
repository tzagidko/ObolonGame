#include "ObolonRegionDataAsset.h"
#include "Engine/World.h"

const FPrimaryAssetType UObolonRegionDataAsset::AssetType(TEXT("ObolonRegion"));

FPrimaryAssetId UObolonRegionDataAsset::GetPrimaryAssetId() const
{
    return FPrimaryAssetId(AssetType, GetFName());
}

bool UObolonRegionDataAsset::AppliesTo(const UWorld* World) const
{
    if (Level.IsNull()) return true;
    if (!World) return false;
    // В PIE пакет карты называется UEDPIE_0_<имя>: префикс снимаем.
    const FString Open = UWorld::RemovePIEPrefix(World->GetOutermost()->GetName());
    return Open == Level.ToSoftObjectPath().GetLongPackageName();
}

TArray<FObolonRegionPoint> UObolonRegionDataAsset::GetAllPoints() const
{
    TArray<FObolonRegionPoint> All = PointsOfInterest;
    All.Append(NPCSpawnPoints);
    All.Append(EnemyPosts);
    All.Append(Shops);
    All.Append(Safehouses);
    for (const FObolonInteriorRef& Interior : Interiors) All.Add(Interior.Entrance);
    return All;
}

// ---------------------------------------------------------------- Граница

FBox2D FObolonRegionBounds::GetBox() const
{
    if (Polygon.Num() < 3) return Box;
    FBox2D Out(ForceInit);
    for (const FVector2D& P : Polygon) Out += P;
    return Out;
}

bool FObolonRegionBounds::Contains(const FVector2D& P) const
{
    if (Polygon.Num() < 3) return Box.bIsValid && Box.IsInside(P);
    bool bInside = false;
    for (int32 I = 0, J = Polygon.Num() - 1; I < Polygon.Num(); J = I++)
    {
        const FVector2D& A = Polygon[I];
        const FVector2D& B = Polygon[J];
        if ((A.Y > P.Y) != (B.Y > P.Y) && P.X < (B.X - A.X) * (P.Y - A.Y) / (B.Y - A.Y) + A.X) bInside = !bInside;
    }
    return bInside;
}

namespace
{
    double Cross(const FVector2D& O, const FVector2D& A, const FVector2D& B) { return (A.X - O.X) * (B.Y - O.Y) - (A.Y - O.Y) * (B.X - O.X); }

    bool SegmentsCross(const FVector2D& A, const FVector2D& B, const FVector2D& C, const FVector2D& D)
    {
        const double D1 = Cross(C, D, A), D2 = Cross(C, D, B), D3 = Cross(A, B, C), D4 = Cross(A, B, D);
        return ((D1 > 0) != (D2 > 0)) && ((D3 > 0) != (D4 > 0));
    }
}

bool FObolonRegionBounds::Intersects(const FBox2D& Rect) const
{
    if (!IsSet() || !Rect.bIsValid) return false;
    if (Polygon.Num() < 3) return Box.Intersect(Rect);
    if (!GetBox().Intersect(Rect)) return false;
    const FVector2D Corners[4] = {Rect.Min, FVector2D(Rect.Max.X, Rect.Min.Y), Rect.Max, FVector2D(Rect.Min.X, Rect.Max.Y)};
    for (const FVector2D& C : Corners) if (Contains(C)) return true;
    for (const FVector2D& P : Polygon) if (Rect.IsInside(P)) return true;
    for (int32 I = 0, J = Polygon.Num() - 1; I < Polygon.Num(); J = I++)
        for (int32 K = 0; K < 4; ++K)
            if (SegmentsCross(Polygon[J], Polygon[I], Corners[K], Corners[(K + 1) % 4])) return true;
    return false;
}
