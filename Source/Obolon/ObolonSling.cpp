#include "ObolonSling.h"
#include "ObolonMount.h"
#include "ObolonWeapon.h"
#include "ObolonWeaponDisplay.h"
#include "Obolon.h"
#include "Engine/World.h"

namespace ObolonSling
{
    static double Ease(double A, double B, double V) { return FMath::SmoothStep(A, B, V); }
    /** Круглое тело, сквозь которое ремню нельзя, и куда от него отходить. */
    struct FRound { FVector A, B; double R; FVector To; };
    static void Avoid(TArray<FVector>& L, TConstArrayView<FRound> Rounds, double Given = .8)
    {
        for (int32 I = 1; I + 1 < L.Num(); ++I)
            for (const FRound& R : Rounds)
            {
                const FVector Near = FMath::ClosestPointOnSegment(L[I], R.A, R.B), Off = L[I] - Near;
                const double D = Off.Size();
                if (D >= R.R) continue;
                // Сторона задана, а не ближайшая: иначе ремень перескакивал бы через руку.
                const FVector Way = (Off + R.To * (R.R * Given)).GetSafeNormal(UE_SMALL_NUMBER, R.To);
                // До поверхности вдоль Way: простой сдвиг на R − D с дальней стороны оставлял бы ремень внутри руки.
                const double O = Off | Way;
                L[I] += Way * (FMath::Sqrt(FMath::Max(0., O * O + R.R * R.R - D * D)) - O);
            }
    }
}

UObolonSling::UObolonSling(const FObjectInitializer& Init) : Super(Init)
{
    PrimaryComponentTick.bCanEverTick = false;
    bUseComplexAsSimpleCollision = false;
    SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SetCanEverAffectNavigation(false);
    bReceivesDecals = false;
}

void UObolonSling::Lay(const UObolonWeaponDisplayComponent& Gun, const UObolonRiderFigure* Man, TConstArrayView<FVector> Worn, float On, float Dt)
{
    using namespace ObolonSling;
    FTransform EndF, EndR;
    if (Look == EObolonSlingLook::None || !Gun.FindSling(EndF, EndR)) { SetVisibility(false); return; }
    const FTransform G = Gun.GetComponentTransform();
    const FVector F = EndF.GetLocation(), R = EndR.GetLocation(), Front = G.TransformPosition(F), Rear = G.TransformPosition(R);
    // Рывок оружия отводит ремень назад по ходу, вес возвращает.
    if (Dt > 0)
    {
        const FVector Rate = (G.GetLocation() - GunWas) / Dt;
        const FVector Push = bWas && Rate.SizeSquared() < 2000 * 2000 ? ((Rate - GunRate) / Dt).GetClampedToMaxSize(1500) : FVector::ZeroVector;
        Down = FMath::Lerp(Down, (FVector(0, 0, -980) - Push * .5).GetSafeNormal(), double(FMath::Min(1.f, Dt * 9))).GetSafeNormal(UE_SMALL_NUMBER, FVector::DownVector);
        GunRate = Rate;
        GunWas = G.GetLocation();
        bWas = true;
    }
    // Без пути на теле — у рюкзака и на поясе — ремень натянут вдоль оружия.
    const float Taut = Worn.Num() == Count ? 0 : FMath::Clamp(On, 0.f, 1.f);
    On = Worn.Num() == Count ? FMath::Clamp(On, 0.f, 1.f) : 0;
    Line.SetNum(Count);
    Wide.SetNum(Count);
    const FVector Side = G.GetUnitAxis(EAxis::Y);

    // ---- В руках: дуга между антабками. Мимо левой кисти — справа от неё, мимо правой — слева, как на настоящем оружии.
    TArray<FVector> Hang;
    Hang.SetNum(Count);
    {
        const FVector Chord = F - R, C = Chord.GetSafeNormal();
        const double D = Chord.Size(), Slack = Man ? FMath::Lerp(1.2, 1.02, double(Taut)) : FMath::Lerp(1.12, 1.02, double(Taut)), Sag0 = FMath::Sqrt(3 * D * D * (Slack - 1) / 8);
        const FVector Pull = G.InverseTransformVectorNoScale(Down), Across = Pull - C * (Pull | C);
        const FVector Way = (Across + FVector(0, 0, -.25)).GetSafeNormal();
        const double Sag = Sag0 * (.45 + .55 * Across.Size()), Peak = .5 + .2 * (Pull | C), Skew = FMath::Loge(.5) / FMath::Loge(Peak);
        double Fore = 30, HasLeft = 0;
        if (Man)
        {
            const FVector Left = G.InverseTransformPosition(Man->GetPalm(0).GetLocation());
            HasLeft = 1 - Ease(9, 17, FVector(FMath::Max(0., FMath::Max(8 - Left.X, Left.X - F.X - 6)), Left.Y, Left.Z).Size());
            Fore = FMath::Lerp(FMath::Min(30., F.X - 6), Left.X, HasLeft);
        }
        for (int32 I = 0; I < Count; ++I)
        {
            const double U = double(I) / (Count - 1), V = FMath::Pow(U, Skew);
            FVector P = FMath::Lerp(R, F, U) + Way * (Sag * 4 * V * (1 - V));
            if (Man)
            {
                const double Ends = Ease(0, .12, U) * (1 - Ease(.9, 1, U));
                P.Y += Ends * (-5 * Ease(-20, -9, P.X) * (1 - Ease(-2, 8, P.X)) + 5.5 * HasLeft * Ease(0, 9, P.X) * (1 - Ease(Fore + 9, Fore + 15, P.X)));
            }
            Hang[I] = G.TransformPosition(P);
        }
    }

    FVector Hips = G.GetLocation() - FVector(0, 0, 40), Neck = G.GetLocation(), Head = Neck;
    TArray<FRound, TInlineAllocator<8>> Rounds;
    if (Man)
    {
        FTransform A, B, H;
        if (Man->FindBone(TEXT("pelvis"), A) && Man->FindBone(TEXT("neck_01"), B) && Man->FindBone(TEXT("head"), H)) { Hips = A.GetLocation(); Neck = B.GetLocation(); Head = H.GetLocation(); }
        const FVector Out = (Neck - Hips).GetSafeNormal();
        const FVector Ahead = A.GetUnitAxis(EAxis::X);
        const double Free = 1 - On;
        Rounds.Add({Hips, Neck - Out * 12, 15.5 * FMath::Min(1., Free * 4), Ahead});
        Rounds.Add({Neck - Out * 2, Head + Out * 6, 9.5, Ahead});
        // Рука, снимающая оружие со спины, тоже проходит снаружи ремня.
            for (int32 S = 0; S < 2; ++S)
                if (FTransform E; Man->FindBone(S ? TEXT("lowerarm_r") : TEXT("lowerarm_l"), E))
                {
                    const FVector Palm = Man->GetPalm(S).GetLocation(), Way = Side * (S ? -1. : 1.);
                    Rounds.Add({E.GetLocation(), Palm, 6, Way});
                }
    }

    // ---- На теле и между.
    if (On > 0)
    {
        const double E = Ease(0, 1, On);
        const FVector D0 = Rear - Worn[0], D1 = Front - Worn[Count - 1];
        for (int32 I = 0; I < Count; ++I)
        {
            // Концы ведёт оружие: оно качается и отходит, а на груди ремень лежит на месте.
            const double S0 = FMath::Square(FMath::Max(0., 1 - I / 6.)), S1 = FMath::Square(FMath::Max(0., 1 - (Count - 1 - I) / 6.));
            const FVector W = Worn[I] + D0 * S0 + D1 * S1;
            FVector P = FMath::Lerp(Hang[I], W, E);
            const FVector Mid = FMath::ClosestPointOnSegment(P, Hips, Neck);
            // То, что лежало на плече и груди, снимается через голову.
            const double Top = Ease(-14, 4, (Worn[I] - Neck).Z);
            P += ((P - Mid).GetSafeNormal() * (12 * (1 - Top)) + FVector(0, 0, 36 * Top)) * (4 * E * (1 - E));
            Line[I] = P;
        }
    }
    else Line = Hang;
    Line[0] = Rear;
    Line[Count - 1] = Front;
    if (Rounds.Num())
    {
        for (int32 Try = 0; Try < 3; ++Try)
        {
            Avoid(Line, Rounds);
            FVector Was = Line[0];
            for (int32 I = 1; I + 1 < Count; ++I) { const FVector Now = Line[I]; Line[I] = Now * .6 + (Was + Line[I + 1]) * .2; Was = Now; }
        }
        // Между двумя руками места может не быть: тогда ремень выходит наружу от обеих.
        for (int32 Try = 0; Try < 7; ++Try) Avoid(Line, Rounds, Try ? 0 : .8);
    }
    // Плоская сторона: в руках — вбок от оружия, на теле — к телу.
    for (int32 I = 0; I < Count; ++I)
    {
        const FVector T = (Line[FMath::Min(I + 1, Count - 1)] - Line[FMath::Max(I - 1, 0)]).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
        const FVector Out = Line[I] - FMath::ClosestPointOnSegment(Line[I], Hips, Neck);
        const FVector OnBody = FVector::CrossProduct(T, Out).GetSafeNormal(UE_SMALL_NUMBER, Side);
        FVector W = FMath::Lerp(Side, (OnBody | Side) < 0 && On < .5f ? -OnBody : OnBody, double(On));
        Wide[I] = (W - T * (W | T)).GetSafeNormal(UE_SMALL_NUMBER, FVector::RightVector);
        if (I && (Wide[I] | Wide[I - 1]) < 0) Wide[I] = -Wide[I]; // не перекручивается
    }
    Draw(G, Side);
    if (!IsVisible()) SetVisibility(true);
}

void UObolonSling::Draw(const FTransform& Gun, const FVector& Axis)
{
    const double Width = Look == EObolonSlingLook::Leather ? 3 : Look == EObolonSlingLook::Fabric ? 2.8 : 2.5, Thick = Look == EObolonSlingLook::Leather ? .4 : .3;
    const FTransform Own = GetComponentTransform();
    Points.Reset();
    Normals.Reset();
    Tangents.Reset();
    // Сечение: четыре угла, у каждой грани свои вершины.
    auto Ring = [&](const FVector& P, const FVector& T, const FVector& W, double Wd, double Th)
    {
        const FVector N = FVector::CrossProduct(W, T);
        const FVector Corner[] = {P + W * Wd / 2 + N * Th / 2, P - W * Wd / 2 + N * Th / 2, P - W * Wd / 2 - N * Th / 2, P + W * Wd / 2 - N * Th / 2}, Face[] = {N, -W, -N, W};
        const FProcMeshTangent Tangent(Own.InverseTransformVectorNoScale(T), false);
        for (int32 K = 0; K < 4; ++K)
            for (const FVector& V : {Corner[K], Corner[(K + 1) % 4]}) { Points.Add(Own.InverseTransformPosition(V)); Normals.Add(Own.InverseTransformVectorNoScale(Face[K])); Tangents.Add(Tangent); }
    };
    auto Along = [this](int32 I) { return (Line[FMath::Min(I + 1, Count - 1)] - Line[FMath::Max(I - 1, 0)]).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector); };
    // Крупные шаги сглаживаются: по четыре кольца на отрезок.
    constexpr int32 Fine = 3, Rings = (Count - 1) * Fine + 1;
    for (int32 K = 0; K < Rings; ++K)
    {
        const int32 I = FMath::Min(K / Fine, Count - 2);
        const double T = double(K - I * Fine) / Fine;
        const FVector &A = Line[FMath::Max(0, I - 1)], &B = Line[I], &C = Line[I + 1], &D = Line[FMath::Min(Count - 1, I + 2)];
        const FVector P = (B * 2 + (C - A) * T + (A * 2 - B * 5 + C * 4 - D) * T * T + (B * 3 - A - C * 3 + D) * T * T * T) / 2;
        const FVector Dir = FMath::Lerp(Along(I), Along(I + 1), T).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
        FVector W = FMath::Lerp(Wide[I], Wide[I + 1], T);
        W = (W - Dir * (W | Dir)).GetSafeNormal(UE_SMALL_NUMBER, Axis);
        // К антабке ремень сужается: он сложен петлёй.
        const double End = FMath::Min(K, Rings - 1 - K);
        Ring(P, Dir, W, End < 2 ? Width * .75 : Width, End < 5 ? Thick * 2 : Thick);
    }
    const int32 Belt = Points.Num();
    // Пряжки у обоих концов и регулятор на полпути к стволу.
    for (const int32 I : {1, 6, Count - 2})
    {
        const FVector T = Along(I), W = Wide[I];
        for (const double S : {-.55, .55}) Ring(Line[I] + T * S, T, W, Width + .7, Thick + .5);
    }
    if (bBuilt)
    {
        const TArray<FVector2D> None;
        UpdateMeshSection(0, TArray<FVector>(Points.GetData(), Belt), TArray<FVector>(Normals.GetData(), Belt), TArray<FVector2D>(Uvs.GetData(), Belt), TArray<FColor>(), TArray<FProcMeshTangent>(Tangents.GetData(), Belt));
        const int32 Rest = Points.Num() - Belt;
        UpdateMeshSection(1, TArray<FVector>(Points.GetData() + Belt, Rest), TArray<FVector>(Normals.GetData() + Belt, Rest), TArray<FVector2D>(Uvs.GetData() + Belt, Rest), TArray<FColor>(), TArray<FProcMeshTangent>(Tangents.GetData() + Belt, Rest));
        return;
    }
    bBuilt = true;
    Uvs.Init(FVector2D(.5, .5), Points.Num());
    TArray<int32> Faces;
    auto Skin = [&Faces](int32 At) { for (int32 K = 0; K < 4; ++K) { const int32 A = At + K * 2, B = A + 1, C = A + 8, D = A + 9; Faces.Append({A, B, C, B, D, C}); } };
    for (int32 K = 0; K + 1 < Rings; ++K) Skin(K * 8);
    CreateMeshSection(0, TArray<FVector>(Points.GetData(), Belt), Faces, TArray<FVector>(Normals.GetData(), Belt), TArray<FVector2D>(Uvs.GetData(), Belt), TArray<FColor>(), TArray<FProcMeshTangent>(Tangents.GetData(), Belt), false);
    Faces.Reset();
    const int32 Rest = Points.Num() - Belt;
    for (int32 K = 0; K < 3; ++K)
    {
        Skin(K * 16);
        for (const int32 S : {0, 8}) { const int32 A = K * 16 + S; if (S) Faces.Append({A, A + 2, A + 4, A, A + 4, A + 6}); else Faces.Append({A, A + 4, A + 2, A, A + 6, A + 4}); } // торцы
    }
    CreateMeshSection(1, TArray<FVector>(Points.GetData() + Belt, Rest), Faces, TArray<FVector>(Normals.GetData() + Belt, Rest), TArray<FVector2D>(Uvs.GetData() + Belt, Rest), TArray<FColor>(), TArray<FProcMeshTangent>(Tangents.GetData() + Belt, Rest), false);
    if (AObolonCity* City = AObolonCity::Get(this))
    {
        SetMaterial(0, City->Tint(Look == EObolonSlingLook::Leather ? 0x6a4226 : Look == EObolonSlingLook::Fabric ? 0x6b6a48 : 0x34373a));
        SetMaterial(1, City->Tint(Look == EObolonSlingLook::Tactical ? 0x24262a : 0x8a8478));
    }
}
