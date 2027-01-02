#include "ObolonProbeGrip.h"
#include "ObolonCharacter.h"
#include "ObolonMount.h"
#include "ObolonWeapon.h"
#include "ObolonWeaponDisplay.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "MeshDescription.h"
#include "StaticMeshAttributes.h"

namespace
{
    /** Модель, заполненная клетками в миллиметр: внутри то, для чего сошлись хотя бы две оси из трёх. */
    struct FSolid
    {
        static constexpr double H = .1;
        FVector Low = FVector::ZeroVector;
        FIntVector Size = FIntVector::ZeroValue;
        TArray<uint8> Full;

        int32 Cell(int32 X, int32 Y, int32 Z) const { return X + Size.X * (Y + Size.Y * Z); }
        bool IsIn(const FIntVector& C) const { return C.X >= 0 && C.Y >= 0 && C.Z >= 0 && C.X < Size.X && C.Y < Size.Y && C.Z < Size.Z && Full[Cell(C.X, C.Y, C.Z)] > 1; }

        explicit FSolid(const UStaticMesh* Mesh)
        {
#if WITH_EDITOR
            const FMeshDescription* D = Mesh->GetMeshDescription(0);
            if (!D) return;
            FStaticMeshConstAttributes A(*D);
            const TVertexAttributesConstRef<FVector3f> P = A.GetVertexPositions();
            FBox Box(ForceInit);
            for (const FVertexID V : D->Vertices().GetElementIDs()) Box += FVector(P[V]);
            if (!Box.IsValid) return;
            Low = Box.Min - FVector(2.3 * H);
            const FVector Cells = (Box.GetSize() + FVector(4.6 * H)) / H;
            Size = FIntVector(FMath::CeilToInt(Cells.X) + 1, FMath::CeilToInt(Cells.Y) + 1, FMath::CeilToInt(Cells.Z) + 1);
            Full.SetNumZeroed(Size.X * Size.Y * Size.Z);
            for (int32 Axis = 0; Axis < 3; ++Axis)
            {
                // Вдоль оси считает, сколько стенок пройдено: лицом навстречу — вошёл, спиной — вышел.
                const int32 B = (Axis + 1) % 3, C = (Axis + 2) % 3, NB = Size[B], NC = Size[C], NA = Size[Axis];
                TArray<int8> Step;
                Step.SetNumZeroed(NB * NC * (NA + 1));
                for (const FTriangleID T : D->Triangles().GetElementIDs())
                {
                    FVector Q[3];
                    const TArrayView<const FVertexID> V = D->GetTriangleVertices(T);
                    for (int32 K = 0; K < 3; ++K) Q[K] = (FVector(P[V[K]]) - Low) / H + FVector(1.7e-4, 2.3e-4, 3.1e-4);
                    const double Det = (Q[1][B] - Q[0][B]) * (Q[2][C] - Q[0][C]) - (Q[2][B] - Q[0][B]) * (Q[1][C] - Q[0][C]);
                    if (FMath::Abs(Det) < 1e-9) continue;
                    const int32 B0 = FMath::CeilToInt(FMath::Min3(Q[0][B], Q[1][B], Q[2][B])), B1 = FMath::FloorToInt(FMath::Max3(Q[0][B], Q[1][B], Q[2][B]));
                    const int32 C0 = FMath::CeilToInt(FMath::Min3(Q[0][C], Q[1][C], Q[2][C])), C1 = FMath::FloorToInt(FMath::Max3(Q[0][C], Q[1][C], Q[2][C]));
                    for (int32 J = B0; J <= B1; ++J) for (int32 K = C0; K <= C1; ++K)
                    {
                        const double X = J - Q[0][B], Y = K - Q[0][C], U = (X * (Q[2][C] - Q[0][C]) - Y * (Q[2][B] - Q[0][B])) / Det, W = (Y * (Q[1][B] - Q[0][B]) - X * (Q[1][C] - Q[0][C])) / Det;
                        if (U < 0 || W < 0 || U + W >= 1) continue;
                        const int32 Z = FMath::Clamp(FMath::CeilToInt(Q[0][Axis] + U * (Q[1][Axis] - Q[0][Axis]) + W * (Q[2][Axis] - Q[0][Axis])), 0, NA);
                        Step[(J * NC + K) * (NA + 1) + Z] += Det > 0 ? 1 : -1;
                    }
                }
                int64 Plus = 0, Minus = 0;
                for (int32 Line = 0; Line < NB * NC; ++Line) for (int32 Z = 0, Sum = 0; Z < NA; ++Z) { Sum += Step[Line * (NA + 1) + Z]; Plus += Sum > 0; Minus += Sum < 0; }
                const int32 Sign = Plus > Minus ? 1 : -1;
                for (int32 J = 0; J < NB; ++J) for (int32 K = 0; K < NC; ++K) for (int32 Z = 0, Sum = 0; Z < NA; ++Z)
                {
                    Sum += Step[(J * NC + K) * (NA + 1) + Z] * Sign;
                    if (Sum <= 0) continue;
                    FIntVector At;
                    At[Axis] = Z; At[B] = J; At[C] = K;
                    ++Full[Cell(At.X, At.Y, At.Z)];
                }
            }
#endif
        }

        /** Сколько сантиметров до ближайшего места снаружи; 0 — точка и так снаружи. */
        float Deep(const FVector& P) const
        {
            const FVector Q = (P - Low) / H;
            const FIntVector C(FMath::RoundToInt(Q.X), FMath::RoundToInt(Q.Y), FMath::RoundToInt(Q.Z));
            if (!Full.Num() || !IsIn(C)) return 0;
            static const TArray<FIntVector> Near = []
            {
                TArray<FIntVector> All;
                for (int32 X = -25; X <= 25; ++X) for (int32 Y = -25; Y <= 25; ++Y) for (int32 Z = -25; Z <= 25; ++Z) if (X * X + Y * Y + Z * Z <= 625) All.Add(FIntVector(X, Y, Z));
                All.Sort([](const FIntVector& A, const FIntVector& B) { return A.X * A.X + A.Y * A.Y + A.Z * A.Z < B.X * B.X + B.Y * B.Y + B.Z * B.Z; });
                return All;
            }();
            for (const FIntVector& N : Near) if (!IsIn(C + N)) return float(FMath::Max(0., FMath::Sqrt(double(N.X * N.X + N.Y * N.Y + N.Z * N.Z)) - .5) * H);
            return 2.5f;
        }
    };

    const FSolid& SolidOf(const UStaticMesh* Mesh)
    {
        static TMap<FString, TUniquePtr<FSolid>> Known;
        TUniquePtr<FSolid>& S = Known.FindOrAdd(Mesh->GetPathName());
        if (!S) S = MakeUnique<FSolid>(Mesh);
        return *S;
    }
}

void ObolonProbeBody::FPoke::Watch(const AObolonCharacter* Man, FSkin& Skin, float T, float Cycle)
{
    const UObolonWeaponDisplayComponent* Gun = Man->GetGun();
    UPoseableMeshComponent* Body = Man->GetFigure()->GetBody();
    ++N;
    if (!Gun || Gun->IsEmpty() || !Gun->IsVisible() || !Skin.Read(Body)) return;
    const FTransform ToWorld = Body->GetComponentTransform();
    TArray<const UStaticMeshComponent*> Parts;
    for (const UStaticMeshComponent* C : Gun->GetParts())
        if (C && C->IsVisible() && !C->bHiddenInGame && C->GetStaticMesh() && !C->GetStaticMesh()->GetName().Contains(TEXT("Round")) && !C->GetStaticMesh()->GetName().Contains(TEXT("Case"))) Parts.Add(C);
    static const TCHAR* const Names[] = {TEXT("большой"), TEXT("указательный"), TEXT("средний"), TEXT("безымянный"), TEXT("мизинец"), TEXT("ладонь")};
    const bool bChanges = Man->Arsenal->GetEquipLeft() > 0;
    for (int32 S = 0; S < 2; ++S)
    {
        TArray<FVector> Hand;
        for (const int32 V : Skin.Hand[S]) Hand.Add(ToWorld.TransformPosition(FVector(Skin.Now[V])));
        const FBox Around(Hand);
        float Now = 0;
        FString Most_;
        for (const UStaticMeshComponent* C : Parts)
        {
            if (!C->Bounds.GetBox().ExpandBy(30).Intersect(Around)) continue;
            const FSolid& Solid = SolidOf(C->GetStaticMesh());
            const FTransform Here = C->GetComponentTransform().GetRelativeTransform(Gun->GetComponentTransform()) * Man->GetGunPut();
            for (const FVector& P : Hand)
            {
                const float D = Solid.Deep(Here.InverseTransformPosition(P));
                if (D > Now) 
                {
                    Now = D;
                    const FTransform Palm = Man->GetFigure()->GetPalm(S).GetRelativeTransform(Here), Asked = Man->GetFigure()->ToShown(FTransform(Man->GetFigure()->GetPose().HandTurn(S), Man->GetFigure()->GetPose().Hand(S))).GetRelativeTransform(Here);
                    Most_ = FString::Printf(TEXT("%s в %s, ладонь %s %s, просят %s %s"), *C->GetStaticMesh()->GetName(), *Here.InverseTransformPosition(P).ToCompactString(), *Palm.GetLocation().ToCompactString(), *Palm.Rotator().ToCompactString(), *Asked.GetLocation().ToCompactString(), *Asked.Rotator().ToCompactString());
                }
                if (bChanges) { Changes = FMath::Max(Changes, D); continue; }
                if (D <= Deep[S]) continue;
                Deep[S] = D;
                At[S] = T;
                // Чья это кожа: ближайшая фаланга.
                static const TCHAR* const Digits[] = {TEXT("thumb"), TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("pinky"), TEXT("hand")};
                double Least = 1e9;
                int32 Who_ = 5;
                for (int32 K = 0; K < 6; ++K) for (int32 J = 1; J < (K < 5 ? 4 : 2); ++J)
                {
                    const FName Bone(*(K < 5 ? FString::Printf(TEXT("%s_0%d_%s"), Digits[K], J, S ? TEXT("r") : TEXT("l")) : FString::Printf(TEXT("hand_%s"), S ? TEXT("r") : TEXT("l"))));
                    if (const double Q = FVector::Dist(Body->GetBoneLocationByName(Bone, EBoneSpaces::WorldSpace), P); Q < Least) { Least = Q; Who_ = K; }
                }
                Who[S] = FString(Names[Who_]) + TEXT(" → ") + C->GetStaticMesh()->GetName().RightChop(3);
            }
        }
        static const bool bTrace = FParse::Param(FCommandLine::Get(), TEXT("HandsTrace"));
        if (bTrace && Now > .05f) UE_LOG(LogTemp, Display, TEXT("Внутри %d %.2f: %.1f мм, %s, палец %.2f от места, перезарядка %.2f, смена %.2f"), S, T, Now * 10, *Most_, Man->GetFigure()->GetPose().Fingers[S].Weight, Man->Arsenal->IsReloading() ? Man->Arsenal->GetReloadMotion() : -1.f, Man->Arsenal->GetEquipLeft());
        if (Hook < 0 && Cycle > .03f)
        {
            const FVector Knob = Man->GetGunPut().TransformPosition(Gun->GetKnob(Cycle));
            double Least = 1e9;
            for (const FVector& P : Hand) Least = FMath::Min(Least, FVector::Dist(P, Knob));
            if (S == 0) HookLeft = float(Least); else Hook = FMath::Min(HookLeft, float(Least));
        }
    }
}

FString ObolonProbeBody::FPoke::Say() const
{
    auto One = [this](int32 S) { return Deep[S] > 0 ? FString::Printf(TEXT("%.1f мм (%s, %.2f с)"), Deep[S] * 10, *Who[S], At[S]) : FString(TEXT("0")); };
    return FString::Printf(TEXT("внутрь оружия: левая %s, правая %s"), *One(0), *One(1)) + (Changes > 0 ? FString::Printf(TEXT("; при смене %.1f мм"), Changes * 10) : FString()) + (Hook >= 0 ? FString::Printf(TEXT("; рукоять пошла, когда до неё было %.1f см"), Hook) : FString());
}
