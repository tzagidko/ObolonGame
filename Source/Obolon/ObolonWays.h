#pragma once
#include "CoreMinimal.h"

/** Кого ведёт маршрут: от этого зависит, какие дороги годятся. */
enum class EObolonWayMode : uint8 { Foot, Ride, Car };

/** Найденный путь, метры на плоскости города. */
struct FObolonRoute
{
    /** От места игрока до цели. */
    TArray<FVector2D> Line;
    /** С этой точки пути по земле нет или он не для этого транспорта: дальше прямая до цели, на карте пунктир. INDEX_NONE — путь до самой цели. */
    int32 Rest = INDEX_NONE;
    /** До этой точки пути по земле нет (игрок в доме или в глухом дворе): от него прямая до сети, на карте тоже пунктир. */
    int32 Head = 0;
    /** Длина без пунктира. */
    double Length = 0;
    double Millis = 0;
    bool bOk = false;
};

/**
 * Сеть дорог, дорожек, переходов и лестниц: Content/Obolon/Runtime/Ways.bin, собирает Tools/Env/ways.py.
 * По сети ищет A*, а от игрока до сети и от сети до цели — обход по клеткам 0,75 м, где помещается человек: так линия
 * не идёт сквозь стены, воду и заборы. После загрузки не меняется, поэтому искать можно из любого потока.
 */
class OBOLON_API FObolonWays
{
public:
    static TSharedPtr<const FObolonWays> Load(const FString& File);
    static FString DefaultFile();

    FObolonRoute Find(const FVector2D& From, const FVector2D& To, EObolonWayMode Mode) const;
    /** Человек здесь помещается: не дом, не вода, не забор. */
    bool IsFree(const FVector2D& P) const { return !Solid(Cell(P)); }
    /** Метры до ближайшей линии сети, по которой можно двигаться этим способом. */
    double Off(const FVector2D& P, EObolonWayMode Mode) const;
    int32 NumPoints() const { return Points.Num(); }
    int32 NumEdges() const { return Edges.Num(); }
    const TArray<FVector2f>& GetPoints() const { return Points; }

private:
    enum EKind : uint8 { Walk, Steps, Crossing, Quiet, Street, Kinds };
    enum EWho : uint8 { OnFoot = 1, OnMount = 2, Forth = 4, Back = 8 };
    struct FEdge { int32 A = 0, B = 0; uint8 Kind = 0, Who = 0; float Length = 0; };
    /** Место, где путь выходит на сеть: ребро, доля его длины и дорога до него. */
    struct FDoor { int32 Edge = 0; float Share = 0, Cost = 0; FVector2D At = FVector2D::ZeroVector; TArray<FVector2D> Way; bool bAcross = false; };

    static constexpr double Pitch = .75;
    static constexpr double Hash = 24;
    static float Factor(EObolonWayMode Mode, uint8 Kind);
    static bool Allows(EObolonWayMode Mode, uint8 Who) { return Mode == EObolonWayMode::Foot ? (Who & OnFoot) != 0 : Mode == EObolonWayMode::Ride ? (Who & OnMount) != 0 : (Who & (Forth | Back)) != 0; }
    FIntPoint Cell(const FVector2D& P) const { return FIntPoint(FMath::FloorToInt32((P.X - Corner.X) / Pitch), FMath::FloorToInt32((P.Y - Corner.Y) / Pitch)); }
    FVector2D Centre(const FIntPoint& C) const { return Corner + (FVector2D(C) + .5) * Pitch; }
    bool Solid(const FIntPoint& C) const { if (C.X < 0 || C.Y < 0 || C.X >= Side || C.Y >= Side) return true; const int32 K = C.Y * Side + C.X; return (Bits[K >> 3] >> (K & 7)) & 1; }
    bool Clear(const FVector2D& A, const FVector2D& B) const;
    /** Рёбра рядом с точкой, без повторов. */
    void Near(const FVector2D& P, double Radius, TArray<int32>& Out) const;
    void Doors(const FVector2D& P, EObolonWayMode Mode, TArray<FDoor>& Out) const;

    TArray<FVector2f> Points;
    TArray<FEdge> Edges;
    /** Рёбра каждой точки: Links[First[N]] … Links[First[N + 1]]. */
    TArray<int32> First, Links;
    TMap<FIntPoint, TArray<int32>> Buckets;
    TArray<uint8> Bits;
    FVector2D Corner = FVector2D::ZeroVector;
    int32 Side = 0;
};
