#include "ObolonRider.h"

/**
 * Пистолет в руках. Только математика: куда встают кисти, корпус и само оружие. Порядок один: направление → кисти → оружие.
 * Прицеливание, перезарядка по точкам касания, редкие движения и мягкие переходы пришли из ветки WeaponsRework и работают только у пистолетов.
 * Длинное оружие, удары и броски — в ObolonRider.cpp.
 */
namespace ObolonCarry
{
    using namespace ObolonRider;

    static float Ease(float A, float B, float V) { return FMath::SmoothStep(A, B, V); }
    /** Поворот, у которого X смотрит вдоль Forward, а Z — как можно ближе к Up. */
    static FQuat Frame(const FVector& Forward, const FVector& Up) { return FRotationMatrix::MakeFromXZ(Forward, Up).ToQuat(); }
    static FQuat Part(const FQuat& Q, float W) { return FQuat::Slerp(FQuat::Identity, Q, W); }
    static float Bump(float A, float B, float C, float D, float V) { return Ease(A, B, V) * (1 - Ease(C, D, V)); }
    /** Гладкая кривая через ключи: проходит их без остановок, в начале и в конце стоит. */
    template<int32 N> static FVector Curve(const float (&At)[N], const FVector (&V)[N], float T)
    {
        if (T <= At[0]) return V[0];
        for (int32 I = 1; I < N; ++I)
        {
            if (T > At[I]) continue;
            const float H = At[I] - At[I - 1], U = (T - At[I - 1]) / H;
            const FVector A = I > 1 ? (V[I] - V[I - 2]) / (At[I] - At[I - 2]) : FVector::ZeroVector, B = I + 1 < N ? (V[I + 1] - V[I - 1]) / (At[I + 1] - At[I - 1]) : FVector::ZeroVector;
            return FMath::CubicInterp(V[I - 1], A * H, V[I], B * H, U);
        }
        return V[N - 1];
    }

    // ---- Перезарядка на вытянутой руке, как на видео: левая рука идёт от точки к точке. Точка задана от оружия или от тела, поэтому на ходу от них не отстаёт.
    // Shut — закрытый барабан; Back — за левым бедром, где запас; Side — сбоку от тела, путь туда и обратно.
    enum EPlace { Hold, Load, Rack, Shut, Back, Side };
    /** bFlow — рука проходит точку не останавливаясь. */
    struct FKey { float At; EPlace Place; FVector Off; int32 Turn; float Grip; bool bFlow = false; };
    // Повороты кисти: снизу ладонью вверх; сверху ладонью вниз, пальцы вправо; сбоку слева; вниз; вытянутой рукой сверху на кожух, пальцы вперёд; к барабану, лежащему боком: ладонь вниз и вправо.
    enum { Under, Over, Beside, Down, Same, Atop, Feed };
    /** Где щепоть в осях ладони: вдоль пальцев, к ладони, к большому. */
    static const FVector PinchAt(2.35, 2.95, 3.25);

    // Пистолет: магазин выпадает сам, рука широко уходит за спину, приносит новый ладонью вверх, вбивает его и тянет затвор сверху.
    static const FKey PistolKeys[] = {{0, Hold, {}, Same, .5f}, {.17f, Hold, {}, Same, .35f}, {.25f, Side, {20, -31, 14}, Same, .3f, true}, {.325f, Back, {}, Down, .35f}, {.37f, Back, {}, Down, .6f},
        {.435f, Side, {19, -29, 20}, Same, .58f, true}, {.505f, Load, {-2, -2, -11}, Under, .55f, true}, {.535f, Load, {}, Under, .4f}, {.59f, Load, {}, Under, .3f},
        {.685f, Rack, {2, 0, 1}, Atop, .3f}, {.71f, Rack, {2, 0, 0}, Atop, .62f}, {.775f, Rack, {-1, 0, 0}, Atop, .64f}, {.85f, Rack, {-1, 0, 0}, Atop, .6f}, {.885f, Rack, {-4, -4, 2}, Atop, .3f}, {1, Hold, {}, Same, .5f}};
    // ПМ, как в записи: левая рывком ставит затвор на задержку, дальше как выше, в конце срывает затвор с задержки.
    static const FKey SlideKeys[] = {{0, Hold, {}, Same, .5f}, {.05f, Rack, {2, 0, .4}, Atop, .45f}, {.062f, Rack, {2, 0, 0}, Atop, .62f}, {.105f, Rack, {-1, 0, 0}, Atop, .64f}, {.128f, Rack, {-5, -5, 2}, Atop, .35f}, {.24f, Side, {20, -31, 14}, Same, .3f, true},
        {.325f, Back, {}, Down, .35f}, {.37f, Back, {}, Down, .6f}, {.435f, Side, {19, -29, 20}, Same, .58f, true}, {.505f, Load, {-2, -2, -11}, Under, .55f, true}, {.535f, Load, {}, Under, .4f}, {.59f, Load, {}, Under, .3f},
        {.69f, Rack, {-1, 0, 1}, Atop, .3f}, {.71f, Rack, {-1, 0, 0}, Atop, .62f}, {.79f, Rack, {-1.7, 0, 0}, Atop, .64f}, {.85f, Rack, {-1.9, 0, 0}, Atop, .56f}, {.885f, Rack, {-5, -4, 2}, Atop, .3f}, {1, Hold, {}, Same, .5f}};
    // Револьвер: патроны из-за бедра, по одному в барабан (Peck ниже), ладонью закрыть.
    static const FKey CylinderKeys[] = {{0, Hold, {}, Same, .5f}, {.08f, Hold, {}, Same, .45f}, {.19f, Back, {}, Down, .4f}, {.235f, Back, {}, Down, .58f}, {.28f, Side, {22, -26, 25}, Same, .55f, true},
        {.335f, Load, {}, Feed, .56f}, {.722f, Load, {}, Feed, .56f}, {.79f, Shut, {-.5, -.7, 5}, Feed, .25f}, {.85f, Shut, {-.5, -.7, 1}, Feed, .25f}, {.863f, Shut, {-.5, -.9, 1.6}, Feed, .28f},
        {1, Hold, {}, Same, .5f}};
    constexpr float FirstRound = .366f, NextRound = .0703f; // шесть патронов; первый и пятый слышны в записи Colt
    // Маузер: затвор назад, обойма сверху, затвор вперёд.
    static const FKey ClipKeys[] = {{0, Hold, {}, Same, .5f}, {.14f, Rack, {0, 0, 1}, Atop, .4f}, {.16f, Rack, {}, Atop, .6f}, {.21f, Rack, {-4, 0, 0}, Atop, .6f}, {.235f, Rack, {-6, -4, 2}, Atop, .35f}, {.3f, Side, {20, -30, 16}, Same, .35f, true},
        {.355f, Back, {}, Down, .45f}, {.378f, Back, {}, Down, .6f}, {.44f, Side, {20, -28, 24}, Same, .55f, true}, {.522f, Load, {3.6, -2.4, 14}, Over, .5f}, {.545f, Load, {4.2, -2.4, 10.3}, Over, .5f}, {.555f, Load, {4.2, -2.4, 10.3}, Over, .5f}, {.6f, Load, {4.2, -2.4, 3.3}, Over, .45f}, {.635f, Load, {-2, -1, 4}, Over, .35f},
        {.71f, Rack, {-4, 0, .5}, Atop, .55f}, {.735f, Rack, {-4, 0, 0}, Atop, .55f}, {.785f, Rack, {}, Atop, .55f}, {.85f, Rack, {-2, -4, 2}, Atop, .3f}, {1, Hold, {}, Same, .5f}};
    /** Как заряжают это оружие: путь руки, когда новое в ней, когда старое выпало и по какому ключу новое стоит на месте. */
    struct FLoad { TArrayView<const FKey> Keys; float Take, Put; FKey Seat; FLoadCues Cues; FVector Slide = FVector(0, 0, -1); float Deep = 3, Sink = 0; };
    static FLoad LoadOf(EReload S)
    {
        switch (S)
        {
        case EReload::Cylinder: return {CylinderKeys, .22f, FirstRound + 5 * NextRound + .003f, CylinderKeys[5], {.075f, FirstRound - .019f, FirstRound + 4 * NextRound - .002f, .86f, .12f, FirstRound - .019f, NextRound}, FVector(-1, 0, 0), 2.5f};
        case EReload::Clip: return {ClipKeys, .37f, .6f, ClipKeys[10], {.15f, .5f, .545f, .71f}, FVector(0, 0, 1), 2, 7.5f};
        case EReload::Slide: return {SlideKeys, .35f, .54f, SlideKeys[10], {.062f, .165f, .525f, .71f, .165f}, FVector(0, 0, -1), 8};
        default: return {PistolKeys, .35f, .54f, PistolKeys[7], {.12f, .165f, .525f, .71f, .165f}, FVector(0, 0, -1), 8};
        }
    }
    static FQuat HandAt(int32 Turn)
    {
        return Turn == Atop ? Frame(FVector(.77, .64, 0), FVector(-.64, .77, 0)) : Turn == Over ? Frame(FVector(.25, 1, -.12), FVector(-1, .25, .1)) : Turn == Beside ? Frame(FVector(.8, .15, .5), FVector(-.5, 0, .85)) : Frame(FVector(.6, .72, .34), FVector(.7, -.62, .3));
    }
    /** Патроны по одному: рука отходит за каждым вдоль каморы. 1 — отошла, 0 — патрон на месте. */
    static float Peck(float T)
    {
        const float N = (T - FirstRound) / NextRound;
        return N < -.5f ? Ease(.27f, FirstRound - NextRound / 2, T) : N > 5 ? 0 : .5f * (1 - FMath::Cos(N * UE_TWO_PI));
    }

    /** Место левой кисти в этот миг. Held — где она держит оружие вне перезарядки, Trunk — куда повёрнуто туловище. */
    static FTransform LoadHand(const FCarry& C, FHeld& H, const FTransform& Held, const FQuat& Way, const FQuat& Trunk, const FVector& Hips, float HeldGrip, float& Grip)
    {
        const FLoad L = LoadOf(C.Style);
        const FTransform& Gun = H.Gun;
        const float T = C.ReloadAt;
        const bool bRounds = C.Style == EReload::Cylinder;
        // У револьвера точка — донце патрона в открытом барабане.
        const FVector Point = C.Magazine + (bRounds || C.Style == EReload::Clip ? FVector::ZeroVector : FVector(0, 0, -1));
        auto Spot = [&](const FKey& K)
        {
            if (K.Place == Hold) return Held;
            if (K.Place == Back) return FTransform(Trunk * Frame(FVector(.35, .35, -.87), FVector(.74, -.44, .12)), Hips + Trunk.RotateVector(FVector(-13, -19, 7)));
            if (K.Place == Side) return FTransform(Held.GetRotation(), Hips + Way.RotateVector(K.Off));
            const FVector At = K.Place == Load ? Point : K.Place == Shut ? C.Action : C.Rack;
            // К барабану рука идёт от тела: он лежит боком, и от него самого «сверху» было бы вбок.
            if (K.Turn == Feed)
            {
                // Ладонь сверху, пальцы вперёд: патрон приносят в щепоти, а закрывают барабан всей ладонью.
                const FQuat Q = Way * Frame(FVector(.87, .4, -.3), FVector(-.4, .91, .05));
                return FTransform(Q, Gun.TransformPositionNoScale(At) + Way.RotateVector(K.Off) - (K.Place == Load ? Q.RotateVector(PinchAt) : FVector::ZeroVector));
            }
            return FTransform(Gun.GetRotation() * HandAt(K.Turn), Gun.TransformPositionNoScale(At + K.Off));
        };
        H.bItem = T > L.Take && T < L.Put;
        H.bMagazineGone = L.Cues.Spill > 0 && T > L.Cues.Spill && T < L.Take;
        // Патрон остался в каморе, рука отходит за следующим пустой.
        if (bRounds && T > FirstRound && FMath::Frac((T - FirstRound) / NextRound) < .5f) H.bMagazineGone = true;
        H.Grab = Spot(L.Seat).GetRelativeTransform(Gun);
        H.Slide = L.Slide;
        H.Deep = L.Deep;
        H.Sink = T > L.Seat.At ? L.Sink : 0;
        H.Near = L.Sink > 0 ? 2.5f : 6;
        // Рука от тела к оружию и обратно проходит через спокойное положение большим пальцем вверх, а из ладони вверх в ладонь вниз — через бок: так не выворачивается предплечье.
        const FQuat Level = Way * Frame(FVector(.72, .6, -.25), FVector(.2, .1, 1)), Aside = Gun.GetRotation() * HandAt(Beside);
        const FVector Away = bRounds ? Gun.GetRotation().RotateVector(FVector(-3.7, -1.2, .8)) * Peck(T) : FVector::ZeroVector;
        const TArrayView<const FKey> Keys = L.Keys;
        for (int32 I = 1; I < Keys.Num(); ++I)
        {
            if (T > Keys[I].At && I + 1 < Keys.Num()) continue;
            const FKey &A = Keys[I - 1], &B = Keys[I];
            const float Raw = FMath::Clamp((T - A.At) / FMath::Max(.001f, B.At - A.At), 0.f, 1.f), U = Ease(0, 1, Raw);
            const FTransform X = Spot(A), Y = Spot(B);
            Grip = FMath::Lerp(A.Place == Hold ? HeldGrip : A.Grip, B.Place == Hold ? HeldGrip : B.Grip, U);
            if (A.bFlow || B.bFlow)
            {
                // Точка на пути: место — гладкой кривой без остановки, поворот — сразу от прежнего дела к следующему.
                auto Pace = [&](int32 K) { return Keys[K].bFlow ? (Spot(Keys[K + 1]).GetLocation() - Spot(Keys[K - 1]).GetLocation()) / (Keys[K + 1].At - Keys[K - 1].At) * (B.At - A.At) : FVector::ZeroVector; };
                int32 From = I - 1, To = I;
                while (Keys[From].bFlow) --From;
                while (Keys[To].bFlow) ++To;
                const float V = Ease(Keys[From].At, Keys[To].At, T);
                return FTransform(FQuat::Slerp(FQuat::Slerp(Spot(Keys[From]).GetRotation(), Level, V), FQuat::Slerp(Level, Spot(Keys[To]).GetRotation(), V), V), FMath::CubicInterp(X.GetLocation(), Pace(I - 1), Y.GetLocation(), Pace(I), double(Raw)) + Away);
            }
            FVector P = FMath::Lerp(X.GetLocation(), Y.GetLocation(), double(U)) + Away;
            // От одной точки к другой кисть идёт дугой наружу, а не сквозь живот и чужие пальцы.
            if (A.Place != B.Place) P += Way.RotateVector(FVector(3, -7, -2)) * (4 * U * (1 - U)) * FMath::Min(1., FVector::Dist(X.GetLocation(), Y.GetLocation()) / 25);
            // С донца магазина на кожух — мимо рукояти, а не большим пальцем сквозь неё.
            if (A.Place == Load && B.Place == Rack) P += Gun.GetRotation().RotateVector(FVector(0, -3, 0)) * (4 * U * (1 - U));
            const bool bFar = (A.Place >= Back) != (B.Place >= Back) || (C.bOne && (A.Place == Hold) != (B.Place == Hold));
            if (!bFar && (A.Turn == B.Turn || A.Turn == Same || B.Turn == Same)) return FTransform(FQuat::Slerp(X.GetRotation(), Y.GetRotation(), U), P);
            const FQuat& Via = bFar ? Level : Aside;
            return FTransform(FQuat::Slerp(FQuat::Slerp(X.GetRotation(), Via, U), FQuat::Slerp(Via, Y.GetRotation(), U), U), P);
        }
        Grip = HeldGrip;
        return Held;
    }

    /** Ход затвора или барабана за перезарядку. */
    static float OpenAt(const FCarry& C)
    {
        const float T = C.ReloadAt;
        return T <= 0 ? 0 : C.Style == EReload::Cylinder ? Bump(.045f, .105f, .795f, .855f, T) : C.Style == EReload::Clip ? Bump(.16f, .21f, .735f, .785f, T)
            : C.Style == EReload::Slide ? Bump(.062f, .105f, .85f, .866f, T) : Bump(.71f, .775f, .85f, .866f, T);
    }

    /** Правая рука, корпус и голова при перезарядке: сняты с видео. */
    struct FFar { FVector At, Tilt, Body, Head; }; // от плеч: вперёд, вправо, вверх; оружие: тангаж, курс, крен; курс груди; голова: тангаж, курс, крен
    static FFar Far(EReload L, float T)
    {
        if (L != EReload::Cylinder && L != EReload::Clip)
        {
            // Взмах вверх и вниз — магазин выпал. Левое плечо уходит назад, взгляд за рукой. Вбил — оружие подскочило, легло набок, правая толкает его вперёд из-под левой.
            static const float A[] = {0, .06f, .12f, .185f, .31f, .43f, .515f, .555f, .6f, .69f, .72f, .79f, .85f, .9f, 1};
            static const FVector P[] = {{63, 3, 9}, {63, 4, 11}, {62, 4, 13}, {60, 5, 8}, {67, 14, 6}, {66, 13, 6}, {57, 7, 4}, {56, 6, 8}, {57, 6, 6}, {57, 5, 3}, {56, 5, 3}, {61, 5, 3}, {61, 5, 4}, {61, 4, 6}, {63, 3, 9}};
            static const FVector V[] = {{0, 0, 0}, {12, -2, 1}, {22, -5, 3}, {8, -10, 5}, {22, -28, 10}, {26, -32, 11}, {23, -27, 9}, {29, -25, 7}, {24, -24, 0}, {4, -18, -56}, {1, -16, -62}, {0, -14, -62}, {1, -11, -52}, {2, -5, -22}, {0, 0, 0}};
            static const float B[] = {0, .17f, .31f, .39f, .52f, .7f, .85f, 1};
            static const FVector C[] = {{7, 0, 0}, {5, 0, 0}, {-25, 0, 0}, {-24, 0, 0}, {4, 0, 0}, {7, 0, 0}, {6, 0, 0}, {7, 0, 0}};
            static const FVector H[] = {{-5, 0, 3}, {-9, -6, 0}, {-22, -46, 0}, {-22, -46, 0}, {-11, -10, 0}, {-9, -4, 0}, {-7, -2, 0}, {-5, 0, 3}};
            return {Curve(A, P, T), Curve(A, V, T), Curve(B, C, T), Curve(B, H, T)};
        }
        if (L == EReload::Cylinder)
        {
            // Ствол вверх — гильзы высыпались. Рука опускается к груди и поворачивается ладонью вверх, барабан смотрит на левую руку. Зарядил — вскинул.
            static const float A[] = {0, .055f, .12f, .17f, .25f, .36f, .43f, .78f, .855f, .885f, .94f, 1};
            static const FVector P[] = {{78, 8, 9}, {70, 9, 15}, {62, 10, 20}, {64, 13, 9}, {62, 16, -6}, {54, 12, -9}, {52, 10, -9}, {52, 10, -9}, {53, 11, -9}, {55, 11, -7}, {66, 9, 3}, {78, 8, 9}};
            static const FVector V[] = {{0, 0, 0}, {26, -4, 6}, {52, -8, 12}, {26, -16, 28}, {-4, -30, 54}, {-7, -36, 62}, {-8, -38, 64}, {-7, -37, 62}, {-5, -34, 57}, {0, -26, 42}, {5, -8, 10}, {0, 0, 0}};
            static const float B[] = {0, .1f, .2f, .25f, .34f, .43f, .8f, .88f, 1};
            static const FVector C[] = {{-38, 0, 0}, {-34, 0, 0}, {-34, 0, 0}, {-28, 0, 0}, {6, 0, 0}, {13, 0, 0}, {10, 0, 0}, {-6, 0, 0}, {-38, 0, 0}};
            static const FVector H[] = {{-3, 0, 0}, {2, -4, 0}, {-22, -40, 0}, {-24, -42, 0}, {-20, -6, -5}, {-22, 2, -8}, {-21, 2, -7}, {-12, 0, -3}, {-3, 0, 0}};
            return {Curve(A, P, T), Curve(A, V, T), Curve(B, C, T), Curve(B, H, T)};
        }
        static const float A[] = {0, .08f, .14f, .21f, .3f, .42f, .5f, .6f, .7f, .78f, .87f, 1};
        static const FVector P[] = {{78, 8, 9}, {62, 7, 6}, {56, 6, 2}, {60, 6, 2}, {64, 12, 3}, {59, 10, 0}, {50, 6, -5}, {49, 6, -7}, {55, 6, -1}, {56, 6, 1}, {61, 7, 4}, {78, 8, 9}};
        static const FVector V[] = {{0, 0, 0}, {4, -8, -26}, {2, -16, -54}, {2, -16, -54}, {10, -24, -14}, {12, -28, 10}, {4, -25, 10}, {2, -24, 8}, {2, -18, -46}, {2, -16, -50}, {3, -8, -26}, {0, 0, 0}};
        static const float B[] = {0, .13f, .22f, .345f, .4f, .5f, .8f, .88f, 1};
        static const FVector C[] = {{-38, 0, 0}, {-2, 0, 0}, {0, 0, 0}, {-25, 0, 0}, {-22, 0, 0}, {13, 0, 0}, {6, 0, 0}, {-6, 0, 0}, {-38, 0, 0}};
        static const FVector H[] = {{-3, 0, 0}, {-12, -3, 0}, {-13, -6, 0}, {-22, -42, 0}, {-22, -42, 0}, {-20, -3, 0}, {-14, -2, 0}, {-9, 0, 0}, {-3, 0, 0}};
        return {Curve(A, P, T), Curve(A, V, T), Curve(B, C, T), Curve(B, H, T)};
    }

    /** 1 — оружие там, где его заряжают. */
    static float Working(const FCarry& C) { return C.ReloadAt <= 0 ? 0 : Ease(0, .13f, C.ReloadAt) * (1 - Ease(.86f, 1, C.ReloadAt)); }

    // ---------------------------------------------------------------- Редкие движения с опущенным пистолетом: сняты с видео

    /** Повороты через ключи: от одного к другому с остановкой. */
    template<int32 N> static FQuat Turns(const float (&At)[N], const FQuat (&V)[N], float T)
    {
        for (int32 I = 1; I < N; ++I) if (T <= At[I]) return FQuat::Slerp(V[I - 1], V[I], Ease(At[I - 1], At[I], T));
        return V[N - 1];
    }
    /** Разгон, ровный ход, торможение: 0..1. */
    static float Whirl(float A, float B, float T)
    {
        const float U = FMath::Clamp((T - A) / (B - A), 0.f, 1.f), R = .25f, K = 2 * R * (1 - R);
        return U < R ? U * U / K : U > 1 - R ? 1 - (1 - U) * (1 - U) / K : (U - R / 2) / (1 - R);
    }

    struct FTrick
    {
        FVector At = FVector::ZeroVector, Left = FVector::ZeroVector; // кулаки от таза: вперёд, вправо, вверх
        FQuat Turn, LeftTurn;                                         // правая — поворотом оружия в ней
        FTransform Gun;                                               // оружие от таза, когда оно не в кулаке
        FRotator Head = FRotator::ZeroRotator;
        float Weight = 0, LeftWeight = 0, Cup = 0, Grip = .84f, LeftGrip = .3f, Index = 1;
        bool bFree = false;
        float Toss = 0;                                               // насколько оно вышло из кулака
    };
    static FTrick Trick(int32 Kind, float T, const FVector& Ring)
    {
        FTrick K;
        const float End = TrickSeconds(Kind);
        K.Weight = Ease(0, .16f, T) * (1 - Ease(End - .38f, End, T));
        if (Kind == 1)
        {
            // Мах от бедра, бросок с груди, полный оборот над головой, ловит двумя у подбородка и опускает к поясу.
            static const float Go = .34f, Caught = 1.02f, G = 981;
            static const float B[] = {0, .13f, Go, .54f, .84f, Caught, 1.12f, 1.4f, 1.7f, 2.12f};
            static const FVector Pos[] = {{8, 25, -6}, {12, 25, -8}, {33, 17, 37}, {30, 21, 47}, {31, 17, 49}, {33, 5, 49}, {32, 3, 42}, {25, 3, 4}, {25, 3, 3}, {12, 20, -4}};
            static const FQuat Rot[] = {FRotator(-60, 0, 0).Quaternion(), FRotator(-62, 0, 0).Quaternion(), FRotator(62, 0, 0).Quaternion(), FRotator(52, 8, 22).Quaternion(), FRotator(56, 4, 18).Quaternion(),
                FRotator(66, 0, 0).Quaternion(), FRotator(58, 0, 0).Quaternion(), FRotator(-48, -6, 0).Quaternion(), FRotator(-50, -6, 0).Quaternion(), FRotator(-60, 0, 0).Quaternion()};
            K.At = Curve(B, Pos, T);
            K.Turn = Turns(B, Rot, T);
            static const float L[] = {0, .16f, .5f, .86f, Caught, 2.12f};
            static const FVector Two[] = {{8, -25, -6}, {10, -25, -4}, {29, -20, 44}, {31, -13, 48}, {33, 0, 47}, {33, 0, 47}};
            K.Left = Curve(L, Two, T);
            K.LeftTurn = Frame(FVector(.62, .12, .78), FVector(-.78, 0, .62));
            K.LeftWeight = Ease(.12f, .42f, T) * (1 - Ease(1.7f, 2.08f, T));
            K.Cup = Ease(.9f, Caught, T);
            K.LeftGrip = FMath::Lerp(.16f, .62f, K.Cup);
            K.bFree = T > Go && T < Caught;
            K.Toss = Ease(Go - .1f, Go, T) * (1 - Ease(Caught, Caught + .1f, T));
            K.Grip = FMath::Lerp(.84f, .14f, Ease(Go - .03f, Go + .07f, T) * (1 - Ease(Caught - .07f, Caught + .02f, T)));
            if (K.bFree)
            {
                const float U = T - Go, Whole = Caught - Go;
                const FVector &From = Pos[2], &To = Pos[5];
                K.Gun = FTransform(FRotator(FRotator::NormalizeAxis(FMath::Lerp(62.f, 426.f, U / Whole)), 0, 0).Quaternion(), FMath::Lerp(From, To, double(U / Whole)) + FVector(0, 0, G * .5 * U * (Whole - U)));
            }
            const float Up = Ease(.28f, .5f, T) * (1 - Ease(.88f, 1.18f, T)), Down = Ease(1.08f, 1.38f, T) * (1 - Ease(1.58f, 1.88f, T));
            K.Head = FRotator(30 * Up - 14 * Down, 4 * Up, 0);
        }
        else if (Kind == 2)
        {
            // Стволом внутрь, потом вверх, ладонью к себе — левая сторона; обратно и вниз через грудь.
            static const float B[] = {0, .42f, .78f, 1.f, 1.32f, 1.52f, 1.9f};
            static const FVector Pos[] = {{10, 25, -6}, {31, 15, 30}, {29, 17, 37}, {29, 17, 37}, {32, 9, 28}, {28, 8, 14}, {12, 22, -5}};
            static const FQuat Rot[] = {FRotator(-60, 0, 0).Quaternion(), Frame(FVector(.45, -.8, .3), FVector(0, .35, .9)), Frame(FVector(.2, -.12, 1), FVector(.15, 1, .1)), Frame(FVector(.28, .02, 1), FVector(-.05, 1, .05)),
                Frame(FVector(.55, -.8, .1), FVector(-.1, .05, 1)), Frame(FVector(.6, -.5, -.6), FVector(.4, -.2, .8)), FRotator(-60, 0, 0).Quaternion()};
            K.At = Curve(B, Pos, T);
            K.Turn = Turns(B, Rot, T);
            K.Head = FRotator(-15, 12, 0) * (Ease(.12f, .45f, T) * (1 - Ease(1.35f, 1.75f, T)));
        }
        else
        {
            // Палец вверх, пистолет крутится на нём за скобу; ловит стволом вверх и роняет руку через грудь.
            static const float B[] = {0, .34f, .8f, 1.6f, 1.85f, 2.08f, 2.45f};
            static const FVector Pos[] = {{10, 25, -6}, {31, 18, 33}, {32, 15, 35}, {31, 9, 34}, {30, 7, 32}, {28, 5, 14}, {12, 22, -5}};
            static const FQuat Finger = Frame(FVector(.52, -.28, .81), FVector(-.8, -.1, .55)) * GripTurn().Inverse();
            static const FQuat Rot[] = {FRotator(-60, 0, 0).Quaternion(), FRotator(38, -8, 0).Quaternion(), Finger, Finger, FRotator(72, -14, 0).Quaternion(), FRotator(-4, -48, 0).Quaternion(), FRotator(-60, 0, 0).Quaternion()};
            K.At = Curve(B, Pos, T);
            K.Turn = Turns(B, Rot, T);
            const float On = Ease(.3f, .5f, T) * (1 - Ease(1.62f, 1.8f, T));
            K.bFree = On > 0;
            K.Toss = On;
            K.Grip = FMath::Lerp(.84f, .93f, On);
            if (K.bFree) K.Gun = Spun(FTransform(K.Turn, K.At), Ring, On, Whirl(.46f, 1.66f, T) * UE_TWO_PI * 4);
            K.Head = FRotator(-6, 8, 0) * (Ease(.2f, .5f, T) * (1 - Ease(1.8f, 2.1f, T)));
        }
        return K;
    }

}

FTransform ObolonRider::Spun(const FTransform& Hold, const FVector& Ring, float On, double Angle)
{
    // Ось вращения — сам палец: он прямой, и скоба висит на его крайней фаланге, остальные сжаты. Так оружие ничего не задевает: проверено на нагане.
    const FQuat& Turn = Hold.GetRotation();
    const FQuat Palm = Turn * GripTurn(), Own = Turn * FQuat::Slerp(FQuat::Identity, GripTurn() * FRotator(0, 90, 0).Quaternion(), On) * FQuat(FVector::YAxisVector, -Angle);
    const FVector Finger = Hold.GetLocation() + Palm.RotateVector(FVector(7.8, 3.2, 2.2)), Past = Palm.RotateVector(FVector(2, -2, 0)) * FMath::Sin(UE_PI * On);
    return FTransform(Own, FMath::Lerp(Hold.TransformPositionNoScale(Ring), Finger, double(On)) + Past - Own.RotateVector(Ring));
}

ObolonRider::FHeld ObolonRider::Pistol(FObolonRiderPose& P, const FCarry& C)
{
    using namespace ObolonCarry;
    const FObolonRiderPose Free = P; // руки, какими их ведёт шаг
    const float Ready = C.Ready * (1 - C.Low), Up = float(FRotator::NormalizeAxis(C.Aim.Pitch)), Side = float(FMath::FindDeltaAngleDegrees(double(C.Yaw), C.Aim.Yaw));
    const float Work = Working(C), Raised = FMath::Max(Ready, Work), Stood = Ready * (1 - Ease(0, 1, C.Away)); // у кобуры стоит прямо
    const FQuat Way = FRotator(0, C.Yaw, 0).Quaternion(), Shot = C.Aim.Quaternion();

    // ---- Корпус. Выстрел подбрасывает кисть и предплечье, локоть сгибается, корпус почти стоит.
    const float Flip = C.Kick * 16 + (C.bOne ? 15 : 12) * C.Lift;
    P.Body.Pitch += (Up * .3f + (C.bOne ? -3 : -6) + Flip * .06f) * Ready * (1 - .6f * Work) - 3 * Work;
    const FFar Pull = Work > 0 ? Far(C.Style, C.ReloadAt) : FFar{FVector::ZeroVector, FVector::ZeroVector, FVector::ZeroVector, FVector::ZeroVector};
    P.Body = (P.Body.Quaternion() * FRotator(0, FMath::Lerp((C.Blade + Side * .55f) * Stood, float(Pull.Body.X), Work), 0).Quaternion()).Rotator();
    P.Twist -= FMath::Lerp(C.Blade * Stood, float(Pull.Body.X), Work) * .7f;
    P.Wrist = 1;
    FQuat Face = FQuat::Slerp(P.Head.Quaternion(), FRotator(Up * .9f - (C.bOne ? 4 : 9), C.Aim.Yaw, C.bOne ? 0 : 3).Quaternion(), Ready);
    P.Head = FQuat::Slerp(Face, Way * FRotator(Pull.Head.X + Up * .3f, Pull.Head.Y, Pull.Head.Z).Quaternion(), .92f * Work).Rotator(); // смотрит, что заряжает

    const FQuat Chest = P.Body.Quaternion();
    const FVector Pivot = P.Hips + Chest.RotateVector(FVector(-P.Curl * .35, 0, 46));

    // ---- Правая рука: опущена и идёт с шагом → вытянута к цели. И заряжает на вытянутой.
    FQuat Loose = Free.HandTurnRight.Quaternion() * GripTurn().Inverse();
    if (C.Move > 0) Loose = FQuat::Slerp(Loose, Way * FRotator(-34, -6, 0).Quaternion(), .8f * C.Move);
    // С оружием рука машет вполсилы, ствол не поднимается выше пояса.
    const FVector Rest = FMath::Lerp(Free.HandRight, P.Hips + Way.RotateVector(FVector(15, 26, -1) + C.Sway * 1.5), .55 * C.Move) + Way.RotateVector(C.LowOffset);
    // С одной руки: правое плечо вперёд, рука почти прямая. С двух — руки вытянуты, голова к прицелу. Цель сбоку: одно плечо уходит назад, и руки сгибаются, чтобы достать.
    const double Aside = Side * Side * .0024;
    const FVector Out = (C.bOne ? FVector(80 - Aside - Flip * .24, 8, 9 + Flip * .27) : FVector(64 - Aside - Flip * .22, 3, 9 + Flip * .32)) + C.ReadyOffset + FVector(FMath::Max(0., -C.Seat.X), 0, 0); // ладонь на рукояти сзади: руки вытягивает она, а не рукоять
    const FVector Goal = Pivot + Shot.RotateVector(Out) + Way.RotateVector(C.Sway * (C.bOne ? .5 : .3));
    const FQuat GoalTurn = Shot * FRotator(Flip, Flip * .06f, 0).Quaternion();
    // Подъём — дугой через грудь: так пистолет не чертит полукруг стволом вбок.
    const FVector Mid = P.Hips + Chest.RotateVector(FVector(27, 13, 24));
    FVector Grip = FMath::Lerp(FMath::Lerp(Rest, Mid, double(Ready)), FMath::Lerp(Mid, Goal, double(Ready)), double(Ready));
    FQuat Pointed = FQuat::Slerp(Loose, GoalTurn, Ready);
    if (Work > 0)
    {
        Grip = FMath::Lerp(Grip, Pivot + Way.RotateVector(Pull.At + C.Sway * .5), double(Work));
        Pointed = FQuat::Slerp(Pointed, Way * FRotator(Up * .25f, 0, 0).Quaternion() * FRotator(Pull.Tilt.X, Pull.Tilt.Y, Pull.Tilt.Z).Quaternion(), Work);
    }
    // Из рюкзака: рука поднимается из-за спины снизу.
    if (C.Raise > 0) Grip += Way.RotateVector(FVector(-14, 5, -12)) * Ease(0, 1, C.Raise);
    const FTrick Fun = C.Trick ? Trick(C.Trick, C.Time, C.Ring) : FTrick();
    if (Fun.Weight > 0)
    {
        Grip = FMath::Lerp(Grip, P.Hips + Way.RotateVector(Fun.At), double(Fun.Weight));
        Pointed = FQuat::Slerp(Pointed, Way * Fun.Turn, Fun.Weight);
        P.Head = (P.Head.Quaternion() * Fun.Head.Quaternion()).Rotator();
    }
    FHeld H;
    H.bFree = Fun.bFree;
    H.bSpins = Fun.bFree && C.Trick == 3;
    H.Toss = Fun.Toss;
    H.Gun = Fun.bFree ? FTransform(Way * Fun.Gun.GetRotation(), P.Hips + Way.RotateVector(Fun.Gun.GetLocation())) : FTransform(Pointed, Grip);
    H.Open = OpenAt(C);
    P.HandRight = Grip;
    P.HandTurnRight = (Pointed * GripTurn()).Rotator();

    // ---- Левая рука. Поддержка: ладонь слева на рукояти, пальцы поверх пальцев правой, большой вперёд вдоль рамы.
    const FQuat CupTurn = Pointed * FRotator(-24, 27, -6).Quaternion();
    // Свободная рука опущена и чуть согнута, на ходу идёт с шагом; грудь развёрнута, поэтому кисть чуть позади бедра.
    const FTransform Hang(Free.HandTurnLeft.Quaternion(), Free.HandLeft + Way.RotateVector(FVector(-7, 2, 7)) * (C.bOne ? Ready : 0));
    const float Join = C.bOne ? 0 : FMath::Pow(Ready, 1.4f);
    FTransform Left(FQuat::Slerp(Hang.GetRotation(), CupTurn, Join), FMath::Lerp(Hang.GetLocation(), H.Gun.TransformPositionNoScale(PistolCup()), double(Join)));
    float LeftGrip = FMath::Lerp(Free.Grip, .62f, Join);
    if (C.ReloadAt > 0)
    {
        float Grab = LeftGrip;
        Left = LoadHand(C, H, Left, Way, Way * FRotator(0, Pull.Body.X * .6, 0).Quaternion(), P.Hips, LeftGrip, Grab);
        // Захлопнул барабан — револьвер уже уходит вперёд, дальше руки левая за ним не тянется.
        const FVector Shoulder = P.Hips + Chest.RotateVector(FVector(-P.Curl * .35, -17, 45)), Arm = Left.GetLocation() - Shoulder;
        if (C.Style == EReload::Cylinder && Arm.Size() > 66) Left.SetLocation(Shoulder + Arm.GetSafeNormal() * 66);
        LeftGrip = Grab;
    }
    if (Fun.LeftWeight > 0)
    {
        const FTransform Own(FQuat::Slerp(Way * Fun.LeftTurn, CupTurn, Fun.Cup), FMath::Lerp(P.Hips + Way.RotateVector(Fun.Left), FTransform(Pointed, Grip).TransformPositionNoScale(PistolCup()), double(Fun.Cup)));
        Left = FTransform(FQuat::Slerp(Left.GetRotation(), Own.GetRotation(), Fun.LeftWeight), FMath::Lerp(Left.GetLocation(), Own.GetLocation(), double(Fun.LeftWeight)));
        LeftGrip = FMath::Lerp(LeftGrip, Fun.LeftGrip, Fun.LeftWeight);
    }
    P.HandLeft = Left.GetLocation();
    P.HandTurnLeft = Left.Rotator();
    P.GripLeft = LeftGrip;
    P.Pinch = C.Style == EReload::Cylinder && C.ReloadAt > 0 ? Bump(.17f, .22f, .712f, .735f, C.ReloadAt) : 0;
    P.GripRight = Fun.Weight > 0 ? Fun.Grip : .84f;
    P.Index = FMath::Lerp(1.f, .45f, Ready * (1 - Work));
    P.ElbowLeft *= 1 - FMath::Max(Join, Work);
    P.ElbowRight *= (1 - Raised) * (1 - C.Move);
    P.Elbows = FMath::Lerp(Free.Elbows, C.bOne ? .3f : .38f, FMath::Max(Raised, Fun.Weight));
    P.Plumb = FMath::Max(Raised, Fun.Weight);
    if (C.bPlace && C.Away > 0) FromBelt(P, H, C, Way, Free);
    return H;
}

ObolonRider::FLoadCues ObolonRider::CuesOf(EReload Style, EHold Hold)
{
    if (Hold != EHold::Pistol) return LongCues(Style);
    return ObolonCarry::LoadOf(Style).Cues;
}

FTransform ObolonRider::ItemAt(const FHeld& H, const FTransform& Home, const FTransform& Palm)
{
    if (H.bFixed)
    {
        FTransform At;
        At.Blend(H.Item, H.Grab.Inverse() * Palm, H.Loose);
        return At;
    }
    const FTransform Free = Home * H.Grab.Inverse() * Palm;
    const FVector Way = Home.GetRotation().RotateVector(H.Slide), Off = Free.GetLocation() - Home.GetLocation();
    const double Out = FMath::Max(-double(H.Sink), Off | Way);
    // Рука ушла вбок или за оружие — предмет в ней, а не в гнезде: обойму к патроннику несут снизу, от пояса.
    const FVector Rest = Off - Way * Out;
    const float Loose = FMath::Max(ObolonCarry::Ease(H.Deep * .7f, H.Deep * 1.3f, float(Out)), ObolonCarry::Ease(H.Near, H.Near * 1.67f, float(Rest.Size())));
    return FTransform(FQuat::Slerp(Home.GetRotation(), Free.GetRotation(), Loose), Home.GetLocation() + Way * Out + Rest * Loose);
}

// ---------------------------------------------------------------- Мягкий переход

// Trunk — от оси тела до середины кулака у куртки.
void ObolonRider::Clear(FObolonRiderPose& P, float Yaw, double Trunk)
{
    const FVector Top = P.Hips + P.Body.Quaternion().GetUpVector() * 50, Fore = FRotator(0, Yaw, 0).Vector();
    for (int32 S = 0; S < 2; ++S)
    {
        const FVector Axis = FMath::ClosestPointOnSegment(P.Hand(S), P.Hips, Top), To = P.Hand(S) - Axis;
        const double Far = To.Size();
        if (Far < Trunk) P.Hand(S) = Axis + (To + Fore * 20 * (1 - Far / Trunk)).GetSafeNormal() * Trunk;
        // И не дальше, чем пускает рука.
        const FVector Shoulder = P.Hips + P.Body.Quaternion().RotateVector(FVector(-P.Curl * .35, S ? 17 : -17, 45)), Arm = P.Hand(S) - Shoulder;
        const double Long = Trunk > 19 ? S ? 64.5 : 62 : S ? 73 : 71, Near = Trunk > 19 ? 38 : 0, Reach = Arm.Size(); // и не сложив её у самого плеча: предплечье тогда мечется
        if (Reach > Long) P.Hand(S) = Shoulder + Arm / Reach * Long;
        else if (Reach < Near) P.Hand(S) = Shoulder + (Arm + (Fore - FVector(0, 0, .6)) * 30 * (1 - Reach / Near)).GetSafeNormal() * Near;
    }
}

void FObolonSettle::Apply(FObolonRiderPose& P, float Yaw, uint32 Key, float Dt, float Seconds, bool bClear, FTransform* Gun, bool bNew, bool bSwap)
{
    const FQuat Way = FRotator(0, Yaw, 0).Quaternion(), Back = Way.Inverse();
    auto Read = [&](FState& S)
    {
        for (int32 I = 0; I < 2; ++I)
        {
            S.At[I] = Back.RotateVector(P.Hand(I) - P.Hips);
            S.Turn[I] = Back * P.HandTurn(I).Quaternion();
        }
        S.Body = Back * P.Body.Quaternion();
        S.Head = Back * P.Head.Quaternion();
        S.Twist = P.Twist;
        S.Elbows = P.Elbows;
        S.Plumb = P.Plumb;
        S.Wrist = P.Wrist;
        S.Loose = P.Loose;
        S.Grip[0] = P.GripLeft < 0 ? P.Grip : P.GripLeft;
        S.Grip[1] = P.GripRight < 0 ? P.Grip : P.GripRight;
        S.Index = P.Index;
        if (Gun) { S.Gun = Back.RotateVector(Gun->GetLocation() - P.Hips); S.GunTurn = Back * Gun->GetRotation(); }
    };
    FState Now;
    Read(Now);
    if (!bReady || Dt > .25f) { bReady = true; Was = Key; Left = 0; Last = Now; return; }
    if (Key != Was && Seconds <= 0) Was = Key;
    if (Key != Was)
    {
        // Другое действие началось посреди этого: разница поз не пропадает рывком, а тает.
        Was = Key;
        for (int32 I = 0; I < 2; ++I) { Off.At[I] = Last.At[I] - Now.At[I]; Off.From[I] = Last.At[I]; Off.Turn[I] = Last.Turn[I] * Now.Turn[I].Inverse(); Off.Grip[I] = Last.Grip[I] - Now.Grip[I]; }
        Off.Body = Last.Body * Now.Body.Inverse();
        Off.Head = Last.Head * Now.Head.Inverse();
        Off.Twist = Last.Twist - Now.Twist;
        Off.Elbows = Last.Elbows - Now.Elbows;
        Off.Plumb = Last.Plumb - Now.Plumb;
        Off.Wrist = Last.Wrist - Now.Wrist;
        Off.Loose = Last.Loose;
        Off.Index = Last.Index - Now.Index;
        Off.Gun = Gun && !bNew ? Last.Gun - Now.Gun : FVector::ZeroVector;
        Off.GunTurn = Gun && !bNew ? Last.GunTurn * Now.GunTurn.Inverse() : FQuat::Identity;
        Left = Time = FMath::Max(.05f, Seconds);
    }
    if (Left > 0)
    {
        Left = FMath::Max(0.f, Left - Dt);
        const float W = FMath::SmoothStep(0.f, 1.f, Left / Time);
        for (int32 I = 0; I < 2; ++I)
        {
            // Меняет оружие: новое движение само уводит кисть далеко, и разница поз сложилась бы с ним дальше длины руки. Прямая между двумя местами не выходит за них.
            // Правая, пока несёт оружие на место, идёт вместе с ним.
            if (bSwap && (bNew || I == 0)) P.Hand(I) = P.Hips + Way.RotateVector(FMath::Lerp(Now.At[I], Off.From[I], double(W)));
            else P.Hand(I) += Way.RotateVector(Off.At[I] * W);
            P.HandTurn(I) = (Way * ObolonCarry::Part(Off.Turn[I], W) * Now.Turn[I]).Rotator();
        }
        // От бедра за спину и обратно — перед грудью и сбоку, а не напрямик мимо подмышки: там рука сложилась бы вдвое.
        // Прямой путь и так лежит перед грудью — крюка нет, иначе рука выстреливала бы вперёд.
        const double Round = FMath::Max(Off.Loose, Now.Loose) * FMath::SmoothStep(25., 55., Off.At[1].Size()) * FMath::Clamp((40 - Now.At[1].X - .5 * Off.At[1].X) / 32, 0., 1.);
        // Из-за спины к бедру — вокруг бока, а не сквозь него.
        const double Side = bSwap && bNew ? (1 - FMath::SmoothStep(-8., 4., Off.From[1].X)) * (1 - FMath::SmoothStep(16., 30., Now.At[1].Z)) : 0;
        P.HandRight += Way.RotateVector(FMath::Lerp(FVector(32, 10, 0) * Round, FVector(0, 15, -2), Side)) * (4 * W * (1 - W));
        P.Body = (Way * ObolonCarry::Part(Off.Body, W) * Now.Body).Rotator();
        P.Head = (Way * ObolonCarry::Part(Off.Head, W) * Now.Head).Rotator();
        P.Twist += Off.Twist * W;
        P.Elbows += Off.Elbows * W;
        P.Plumb += Off.Plumb * W;
        P.Wrist += Off.Wrist * W;
        // Свободной кисть становится сразу, а хват возвращает под конец: в обоих случаях рукоять и предплечье смотрят почти в одну сторону.
        P.Loose = FMath::Lerp(Now.Loose, Off.Loose, Off.Loose > Now.Loose ? FMath::SmoothStep(0.f, .85f, W) : FMath::SmoothStep(.35f, 1.f, W));
        P.GripLeft = Now.Grip[0] + Off.Grip[0] * W;
        P.GripRight = Now.Grip[1] + Off.Grip[1] * W;
        P.Index += Off.Index * W;
        if (Gun) *Gun = FTransform(Way * ObolonCarry::Part(Off.GunTurn, W) * Now.GunTurn, Gun->GetLocation() + Way.RotateVector(Off.Gun * W));
        if (bClear) ObolonRider::Clear(P, Yaw);
    }
    Read(Last);
}
