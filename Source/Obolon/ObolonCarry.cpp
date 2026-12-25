#include "ObolonRider.h"

/** Оружие в руках: стойки, перезарядка по точкам контакта, удары и броски. Только математика. Длинное оружие у плеча — ObolonRider::Carry ниже. */
namespace ObolonCarry
{
    using namespace ObolonRider;

    /** Левая под цевьём: ладонь вверх, большой палец по левой стороне вперёд и вверх. */
    static FQuat ForeTurn() { return FRotationMatrix::MakeFromXZ(FVector(.66, .68, .3), FVector(.55, -.72, .42)).ToQuat(); }
    static float Ease(float A, float B, float V) { return FMath::SmoothStep(A, B, V); }
    static FQuat Frame(const FVector& Forward, const FVector& Up) { return FRotationMatrix::MakeFromXZ(Forward, Up).ToQuat(); }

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

    // ---- Перезарядка: левая рука идёт от точки к точке. Точка задана от оружия или от тела, поэтому на ходу от них не отстаёт.
    // Back — за левым бедром, где запасные магазины; Side — сбоку от тела, путь туда и обратно.
    enum EPlace { Hold, Load, Rack, Belt, Back, Side };
    /** bFlow — рука проходит точку не останавливаясь. */
    struct FKey { float At; EPlace Place; FVector Off; int32 Turn; float Grip; bool bFlow = false; };
    // Повороты кисти: снизу ладонью вверх; сверху ладонью вниз, пальцы вправо; сбоку слева; к поясу.
    // Atop — вытянутой рукой сверху на кожух, пальцы вперёд; Feed — к барабану, лежащему боком: ладонь вниз и вправо.
    enum { Under, Over, Beside, Down, Same, Atop, Feed };

    // Пистолет, с видео: магазин выпадает сам, рука широко уходит за спину, приносит новый ладонью вверх, вбивает его и тянет затвор сверху.
    static const FKey PistolKeys[] = {{0, Hold, {}, Same, .5f}, {.17f, Hold, {}, Same, .35f}, {.25f, Side, {20, -31, 14}, Same, .3f, true}, {.325f, Back, {}, Down, .35f}, {.37f, Back, {}, Down, .6f},
        {.435f, Side, {19, -29, 20}, Same, .58f, true}, {.505f, Load, {-2, -2, -10}, Under, .55f, true}, {.535f, Load, {0, 0, 1.4}, Under, .4f}, {.59f, Load, {0, 0, 1.4}, Under, .3f},
        {.685f, Rack, {3, 0, 1}, Atop, .3f}, {.71f, Rack, {3, 0, 0}, Atop, .62f}, {.775f, Rack, {-1.5, 0, 0}, Atop, .64f}, {.85f, Rack, {-1.5, 0, 0}, Atop, .6f}, {.885f, Rack, {-4, -4, 2}, Atop, .3f}, {1, Hold, {}, Same, .5f}};
    // Револьвер, с видео: патроны из-за бедра, по одному в барабан, ладонью закрыть. Сами патроны — Pecks ниже.
    static const FKey RevolverKeys[] = {{0, Hold, {}, Same, .5f}, {.08f, Hold, {}, Same, .45f}, {.19f, Back, {}, Down, .4f}, {.235f, Back, {}, Down, .58f}, {.29f, Side, {22, -26, 25}, Same, .55f, true},
        {.35f, Load, {-9, -7, 3}, Feed, .55f}, {.366f, Load, {-7.5, -5.5, 0}, Feed, .55f}, {.72f, Load, {-7.5, -5.5, 0}, Feed, .55f}, {.79f, Load, {-5, -10, 3}, Feed, .25f}, {.85f, Load, {-3, -5.5, 0}, Feed, .25f}, {.863f, Load, {-3, -6.2, .6}, Feed, .28f},
        {1, Hold, {}, Same, .5f}};
    constexpr float FirstRound = .366f, NextRound = .0703f; // шесть патронов; первый и пятый слышны в записи Colt
    // Маузер: те же вытянутые руки, но затвор назад, обойма сверху, затвор вперёд.
    static const FKey MauserKeys[] = {{0, Hold, {}, Same, .5f}, {.14f, Rack, {3, 0, 1}, Atop, .4f}, {.16f, Rack, {3, 0, 0}, Atop, .6f}, {.21f, Rack, {-2, 0, 0}, Atop, .6f}, {.235f, Rack, {-4, -4, 2}, Atop, .35f}, {.3f, Side, {20, -30, 16}, Same, .35f, true},
        {.355f, Back, {}, Down, .45f}, {.378f, Back, {}, Down, .6f}, {.44f, Side, {20, -28, 24}, Same, .55f, true}, {.522f, Load, {-1, -1, 7}, Over, .5f}, {.54f, Load, {0, 0, 5}, Over, .45f}, {.59f, Load, {0, 0, .5}, Over, .35f}, {.635f, Load, {-2, -1, 4}, Over, .35f},
        {.71f, Rack, {-1.5, 0, .5}, Atop, .55f}, {.78f, Rack, {-1.5, 0, 0}, Atop, .55f}, {.85f, Rack, {-3, -4, 2}, Atop, .3f}, {1, Hold, {}, Same, .5f}};
    static const FKey ClipKeys[] = {{0, Hold, {}, Same, .5f}, {.15f, Rack, {}, Over, .55f}, {.22f, Rack, {-4, 0, 0}, Over, .6f}, {.25f, Rack, {-4, -1, 1}, Over, .35f}, {.365f, Belt, {}, Down, .5f}, {.385f, Belt, {}, Down, .6f},
        {.495f, Load, {0, 0, 7}, Over, .5f}, {.52f, Load, {0, 0, 5}, Over, .45f}, {.59f, Load, {0, 0, .5}, Over, .35f}, {.64f, Load, {-2, 0, 3}, Over, .4f}, {.73f, Rack, {-4, 0, 0}, Over, .55f}, {.8f, Rack, {-4, 0, 0}, Over, .55f}, {.86f, Rack, {-1, 0, 1}, Over, .35f}, {1, Hold, {}, Same, .5f}};
    static const FKey ShellKeys[] = {{0, Hold, {}, Same, .8f}, {.1f, Belt, {}, Down, .5f}, {.24f, Load, {0, 0, -4}, Under, .55f}, {.29f, Load, {1.5, 0, -.5}, Under, .5f}, {.42f, Belt, {}, Down, .5f}, {.55f, Load, {0, 0, -4}, Under, .55f}, {.6f, Load, {1.5, 0, -.5}, Under, .5f},
        {.72f, Belt, {}, Down, .5f}, {.84f, Load, {0, 0, -4}, Under, .55f}, {.88f, Load, {1.5, 0, -.5}, Under, .5f}, {1, Hold, {}, Same, .8f}};
    static const FKey MagazineKeys[] = {{0, Hold, {}, Same, .8f}, {.03f, Hold, {}, Same, .6f}, {.15f, Load, {0, 0, 2}, Under, .6f}, {.25f, Load, {-3, -3, -12}, Under, .65f}, {.37f, Belt, {}, Down, .6f}, {.39f, Belt, {}, Down, .65f}, {.5f, Load, {-2, -2, -9}, Under, .65f},
        {.56f, Load, {0, 0, 2}, Under, .6f}, {.58f, Load, {0, 0, 2}, Under, .4f}, {.74f, Rack, {}, Over, .5f}, {.79f, Rack, {-6, 0, 0}, Over, .6f}, {.83f, Rack, {-7, -2, 1}, Over, .4f}, {1, Hold, {}, Same, .8f}};

    /** Пистолет, револьвер и маузер заряжают на вытянутой руке, остальное — у груди. */
    static bool IsFar(const FCarry& C) { return C.Grasp == EGrasp::Pistol && !C.bFore && (C.Load == ELoad::PistolMagazine || C.Load == ELoad::Revolver || C.Load == ELoad::Clip); }

    static TArrayView<const FKey> KeysOf(const FCarry& C)
    {
        if (C.Load == ELoad::Clip && IsFar(C)) return MauserKeys;
        switch (C.Load)
        {
        case ELoad::PistolMagazine: return PistolKeys;
        case ELoad::Revolver: return RevolverKeys;
        case ELoad::Clip: return ClipKeys;
        case ELoad::Shells: return ShellKeys;
        case ELoad::Magazine: return MagazineKeys;
        default: return {};
        }
    }

    /** Что в левой ладони в этот миг: магазин, обойма или патроны. */
    static bool HasItem(ELoad L, float T)
    {
        switch (L)
        {
        case ELoad::PistolMagazine: return T > .35f && T < .535f;
        case ELoad::Magazine: return T > .16f && T < .57f;
        case ELoad::Clip: return T > .37f && T < .59f;
        case ELoad::Revolver: return T > .22f && T < .72f;
        case ELoad::Shells: return FMath::Fmod(FMath::Max(0.f, T - .1f), .31f) < .19f && T > .1f && T < .9f;
        default: return false;
        }
    }

    /** Место левой кисти в миг T. Held — где она держит оружие вне перезарядки. */
    static FTransform Reach(const FCarry& C, const FTransform& Gun, const FTransform& Held, const FQuat& Way, const FQuat& Trunk, const FVector& Hips, float HeldGrip, float& Grip)
    {
        const TArrayView<const FKey> Keys = KeysOf(C);
        auto Spot = [&](const FKey& K)
        {
            if (K.Place == Hold) return Held;
            if (K.Place == Belt) return FTransform(Way * Frame(FVector(-.1, .35, -1), FVector(1, .1, 0)), Hips + Way.RotateVector(FVector(13, -18, 5)));
            if (K.Place == Back) return FTransform(Trunk * Frame(FVector(.35, .35, -.87), FVector(.74, -.44, .12)), Hips + Trunk.RotateVector(FVector(-13, -19, 7)));
            if (K.Place == Side) return FTransform(Held.GetRotation(), Hips + Way.RotateVector(K.Off));
            // К барабану рука идёт от тела: он лежит боком, и от него самого «сверху» было бы вбок.
            if (K.Turn == Feed) return FTransform(Way * Frame(FVector(.8, .55, -.22), FVector(-.05, .4, .9)), Gun.TransformPositionNoScale(C.LoadAt) + Way.RotateVector(K.Off));
            const FVector At = (K.Place == Load ? C.LoadAt : C.Rack) + K.Off;
            const FQuat Turn = K.Turn == Atop ? Frame(FVector(.77, .64, 0), FVector(-.64, .77, 0)) : K.Turn == Over ? Frame(FVector(.25, 1, -.12), FVector(-1, .25, .1)) : K.Turn == Beside ? Frame(FVector(.8, .15, .5), FVector(-.5, 0, .85)) : Frame(FVector(.6, .72, .34), FVector(.7, -.62, .3));
            return FTransform(Gun.GetRotation() * Turn, Gun.TransformPositionNoScale(At));
        };
        // Рука к поясу и обратно проходит через спокойное положение большим пальцем вверх, а из ладони вверх в ладонь вниз — через бок: так не выворачивается предплечье.
        const FQuat Level = Way * Frame(FVector(.72, .6, -.25), FVector(.2, .1, 1)), Aside = Gun.GetRotation() * Frame(FVector(.8, .15, .5), FVector(-.5, 0, .85));
        for (int32 I = 1; I < Keys.Num(); ++I)
        {
            if (C.Loading > Keys[I].At && I + 1 < Keys.Num()) continue;
            const FKey &A = Keys[I - 1], &B = Keys[I];
            const float Raw = FMath::Clamp((C.Loading - A.At) / FMath::Max(.001f, B.At - A.At), 0.f, 1.f), U = Ease(0, 1, Raw);
            const FTransform X = Spot(A), Y = Spot(B);
            Grip = FMath::Lerp(A.Place == Hold ? HeldGrip : A.Grip, B.Place == Hold ? HeldGrip : B.Grip, U);
            FVector P = FMath::Lerp(X.GetLocation(), Y.GetLocation(), double(U));
            if (A.bFlow || B.bFlow)
            {
                // Точка на пути: место — гладкой кривой без остановки, поворот — сразу от прежнего дела к следующему.
                auto Pace = [&](int32 K) { return Keys[K].bFlow ? (Spot(Keys[K + 1]).GetLocation() - Spot(Keys[K - 1]).GetLocation()) / (Keys[K + 1].At - Keys[K - 1].At) * (B.At - A.At) : FVector::ZeroVector; };
                P = FMath::CubicInterp(X.GetLocation(), Pace(I - 1), Y.GetLocation(), Pace(I), double(Raw));
                int32 From = I - 1, To = I;
                while (Keys[From].bFlow) --From;
                while (Keys[To].bFlow) ++To;
                const float V = Ease(Keys[From].At, Keys[To].At, C.Loading);
                return FTransform(FQuat::Slerp(FQuat::Slerp(Spot(Keys[From]).GetRotation(), Level, V), FQuat::Slerp(Level, Spot(Keys[To]).GetRotation(), V), V), P);
            }
            // Патроны по одному: рука отходит за каждым на несколько сантиметров.
            if (C.Load == ELoad::Revolver && C.Loading > FirstRound && C.Loading < FirstRound + 5 * NextRound) P += Way.RotateVector(FVector(-2.6, -2.2, 2)) * (1 - FMath::Cos((C.Loading - FirstRound) / NextRound * UE_TWO_PI)) * .5;
            // Между оружием и поясом кисть идёт дугой наружу, а не сквозь живот и чужие пальцы.
            if (A.Place != B.Place) P += Way.RotateVector(FVector(3, -7, -2)) * (4 * U * (1 - U)) * FMath::Min(1., FVector::Dist(X.GetLocation(), Y.GetLocation()) / 25);
            const bool bBelt = (A.Place >= Belt) != (B.Place >= Belt) || (C.bOne && (A.Place == Hold) != (B.Place == Hold));
            if (!bBelt && (A.Turn == B.Turn || A.Turn == Same || B.Turn == Same)) return FTransform(FQuat::Slerp(X.GetRotation(), Y.GetRotation(), U), P);
            const FQuat& Via = bBelt ? Level : Aside;
            return FTransform(FQuat::Slerp(FQuat::Slerp(X.GetRotation(), Via, U), FQuat::Slerp(Via, Y.GetRotation(), U), U), P);
        }
        Grip = HeldGrip;
        return Held;
    }

    /** Наклон оружия по ходу перезарядки: тангаж, курс, крен. */
    static FRotator LoadTilt(ELoad L, float T)
    {
        static const float PT[] = {0, .16f, .56f, .7f, .85f, 1};
        static const FVector PV[] = {{16, -12, -6}, {26, -20, -18}, {26, -20, -18}, {8, -26, -6}, {8, -26, -6}, {12, -10, 0}};
        static const float CT[] = {0, .1f, .45f, .6f, .85f, 1};
        static const FVector CV[] = {{8, -22, 0}, {2, -28, 6}, {-6, -20, 10}, {-6, -20, 10}, {4, -26, 4}, {10, -10, 0}};
        const FVector V = L == ELoad::Clip ? Curve(CT, CV, T) : Curve(PT, PV, T);
        return FRotator(V.X, V.Y, V.Z);
    }

    /** Правая рука, корпус и голова при перезарядке на вытянутой руке. */
    struct FFar { FVector At, Tilt, Body, Head; }; // от плеч: вперёд, вправо, вверх; оружие: тангаж, курс, крен; курс груди; голова: тангаж, курс, крен
    static FFar Far(ELoad L, float T)
    {
        if (L == ELoad::PistolMagazine)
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
        if (L == ELoad::Revolver)
        {
            // Ствол вверх — гильзы высыпались. Рука опускается к груди и поворачивается ладонью вверх, барабан смотрит на левую руку. Зарядил — вскинул.
            static const float A[] = {0, .055f, .12f, .17f, .25f, .36f, .43f, .78f, .855f, .885f, .94f, 1};
            static const FVector P[] = {{78, 8, 9}, {70, 9, 15}, {62, 10, 20}, {64, 13, 9}, {65, 17, -6}, {59, 13, -9}, {55, 10, -9}, {55, 10, -9}, {54, 11, -9}, {55, 11, -7}, {66, 9, 3}, {78, 8, 9}};
            static const FVector V[] = {{0, 0, 0}, {26, -4, 6}, {52, -8, 12}, {26, -16, 28}, {-4, -30, 54}, {-7, -36, 62}, {-8, -38, 64}, {-7, -37, 62}, {-5, -34, 57}, {0, -26, 42}, {5, -8, 10}, {0, 0, 0}};
            static const float B[] = {0, .1f, .2f, .26f, .37f, .46f, .8f, .88f, 1};
            static const FVector C[] = {{-38, 0, 0}, {-34, 0, 0}, {-34, 0, 0}, {-30, 0, 0}, {-6, 0, 0}, {6, 0, 0}, {5, 0, 0}, {-6, 0, 0}, {-38, 0, 0}};
            static const FVector H[] = {{-3, 0, 0}, {2, -4, 0}, {-22, -40, 0}, {-24, -42, 0}, {-20, -6, -5}, {-22, 2, -8}, {-21, 2, -7}, {-12, 0, -3}, {-3, 0, 0}};
            return {Curve(A, P, T), Curve(A, V, T), Curve(B, C, T), Curve(B, H, T)};
        }
        static const float A[] = {0, .08f, .14f, .21f, .3f, .42f, .5f, .6f, .7f, .78f, .87f, 1};
        static const FVector P[] = {{78, 8, 9}, {62, 7, 6}, {56, 6, 2}, {60, 6, 2}, {64, 12, 3}, {61, 11, 1}, {53, 6, -3}, {53, 6, -5}, {57, 6, 0}, {56, 6, 1}, {61, 7, 4}, {78, 8, 9}};
        static const FVector V[] = {{0, 0, 0}, {4, -8, -26}, {2, -16, -54}, {2, -16, -54}, {10, -24, -14}, {12, -28, 10}, {4, -25, 10}, {2, -24, 8}, {2, -18, -46}, {2, -16, -50}, {3, -8, -26}, {0, 0, 0}};
        static const float B[] = {0, .13f, .22f, .345f, .4f, .5f, .8f, .88f, 1};
        static const FVector C[] = {{-38, 0, 0}, {-2, 0, 0}, {0, 0, 0}, {-25, 0, 0}, {-23, 0, 0}, {6, 0, 0}, {5, 0, 0}, {-6, 0, 0}, {-38, 0, 0}};
        static const FVector H[] = {{-3, 0, 0}, {-12, -3, 0}, {-13, -6, 0}, {-22, -42, 0}, {-22, -42, 0}, {-20, -3, 0}, {-14, -2, 0}, {-9, 0, 0}, {-3, 0, 0}};
        return {Curve(A, P, T), Curve(A, V, T), Curve(B, C, T), Curve(B, H, T)};
    }

    /** 1 — оружие там, где его заряжают. */
    static float Working(const FCarry& C) { return C.Loading < 0 || C.Load == ELoad::None ? 0 : Ease(0, .13f, C.Loading) * (1 - Ease(.86f, 1, C.Loading)); }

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
    };
    static FTrick Trick(int32 Kind, float T)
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
            K.Grip = FMath::Lerp(.84f, .93f, On);
            if (K.bFree)
            {
                // Скоба на пальце: ось вращения — сам палец, поперёк оружия.
                const FVector Guard(5.5, 0, .8);
                const FQuat Hand = K.Turn * GripTurn(), Own = K.Turn * FQuat::Slerp(FQuat::Identity, FRotator(0, 90, 0).Quaternion(), On) * FQuat(FVector::RightVector, -Whirl(.46f, 1.66f, T) * UE_TWO_PI * 4);
                const FVector Held = K.At + K.Turn.RotateVector(Guard), Tip = K.At + Hand.RotateVector(FVector(8.5, 0, 1.5));
                K.Gun = FTransform(Own, FMath::Lerp(Held, Tip, double(On)) - Own.RotateVector(Guard));
            }
            K.Head = FRotator(-6, 8, 0) * (Ease(.2f, .5f, T) * (1 - Ease(1.8f, 2.1f, T)));
        }
        return K;
    }

    // ---------------------------------------------------------------- Пистолет, нож, кулаки, граната

    FTransform Short(FObolonRiderPose& P, const FCarry& C, FHeld& Out)
    {
        const FObolonRiderPose Free = P; // руки, какими их ведёт шаг
        const float Ready = C.Ready * (1 - C.Low), Up = float(FRotator::NormalizeAxis(C.Aim.Pitch)), Side = float(FMath::FindDeltaAngleDegrees(double(C.Yaw), C.Aim.Yaw));
        const bool bGun = C.Grasp == EGrasp::Pistol, bFists = C.Grasp == EGrasp::Fists;
        const float Work = Working(C), Raised = FMath::Max(Ready, Work);
        const FQuat Way = FRotator(0, C.Yaw, 0).Quaternion(), Shot = C.Aim.Quaternion();
        const bool bSwing = C.Swing >= 0;

        // ---- Корпус: пистолет держат почти прямо к цели, в ударе работают плечи и таз.
        float Blade = C.bOne ? -38 : bGun ? 7 : C.Grasp == EGrasp::Throw ? 12 : 20, Bow = C.bOne ? -3 : bGun ? -6 : -7, Turn = 0;
        // Пистолет от выстрела подбрасывает: кисть и предплечье идут вверх, локоть сгибается, корпус почти стоит. Обрез тяжелее и лежит в двух руках.
        const float Flip = !bGun ? 0 : C.Kick * (C.bFore ? 2.7f : 16.f) + (C.bFore ? 0 : (C.bOne ? 15.f : 12.f) * C.Lift);
        Bow += Flip * .06f;
        if (bSwing)
        {
            static const float T[] = {0, .22f, .46f, .64f, 1};
            const float Way1 = bFists ? (C.Blow % 2 ? 1.f : -.75f) : C.Grasp == EGrasp::Knife && C.Blow % 3 == 1 ? -.9f : 1.f;
            const FVector V[] = {{0, 0, 0}, {double(24 * Way1), 3, 0}, {double(-16 * Way1), -6, 0}, {double(-24 * Way1), -7, 0}, {0, 0, 0}};
            FVector B = Curve(T, V, C.Swing);
            if (C.bPlace) { static const FVector D[] = {{0, 0, 0}, {4, -12, 0}, {0, -26, 0}, {0, -22, 0}, {0, 0, 0}}; B = Curve(T, D, C.Swing); }
            else if (C.Grasp == EGrasp::Throw) { static const FVector D[] = {{0, 0, 0}, {32, 7, 0}, {-6, -5, 0}, {-26, -14, 0}, {0, 0, 0}}; B = Curve(T, D, C.Swing); }
            Turn = float(B.X);
            Bow += float(B.Y);
        }
        P.Body.Pitch += (Up * .3f + Bow) * Ready * (1 - .6f * Work) - 3 * Work;
        const float Stood = Ready * (1 - C.Stow); // у кобуры стоит прямо: стойки прежнего и нового оружия сходятся
        const bool bFar = IsFar(C) && Work > 0;
        const FFar Pull = bFar ? Far(C.Load, C.Loading) : FFar{FVector(33, 7, -7), FVector::ZeroVector, FVector::ZeroVector, FVector(-26, -4, 0)};
        const float Yaw = FMath::Lerp((Blade + Turn + Side * .55f) * Stood, float(Pull.Body.X), bFar ? Work : 0.f);
        P.Body = (P.Body.Quaternion() * FRotator(0, Yaw, 0).Quaternion()).Rotator();
        P.Twist -= FMath::Lerp((Blade + Turn * .55f) * .7f * Stood, float(Pull.Body.X) * .7f, bFar ? Work : 0.f);
        P.Wrist = 1;
        FQuat Face = FQuat::Slerp(P.Head.Quaternion(), FRotator(Up * .9f - (bGun && !C.bOne ? 9 : 4), C.Aim.Yaw, bGun && !C.bOne ? 3 : 0).Quaternion(), Ready);
        Face = FQuat::Slerp(Face, Way * FRotator(Pull.Head.X + Up * .3f, Pull.Head.Y, Pull.Head.Z).Quaternion(), (bFar ? .92f : .75f) * Work); // смотрит, что заряжает
        P.Head = Face.Rotator();

        const FQuat Chest = P.Body.Quaternion();
        const FVector Pivot = P.Hips + Chest.RotateVector(FVector(-P.Curl * .35, 0, 46));
        auto From = [&](const FVector& V) { return Pivot + Shot.RotateVector(V); };

        // ---- Правая рука: опущена и идёт с шагом → у груди → вытянута к цели.
        FQuat Loose = Free.HandTurnRight.Quaternion() * GripTurn().Inverse();
        if (C.Move > 0) Loose = FQuat::Slerp(Loose, Way * FRotator(-34, -6, 0).Quaternion(), .8f * C.Move);
        // С оружием рука машет вполсилы, ствол не поднимается выше пояса.
        const FVector Rest = FMath::Lerp(Free.HandRight, P.Hips + Way.RotateVector(FVector(15, 26, -1) + C.Sway * 1.5), .55 * C.Move);
        FVector Goal, GoalLeft = Free.HandLeft;
        FQuat GoalTurn = Shot, GoalLeftTurn = Free.HandTurnLeft.Quaternion();
        float LeftGrip = Free.Grip, Join = FMath::Pow(Ready, 1.4f);
        if (bGun)
        {
            // С одной руки: правое плечо вперёд, рука почти прямая. С двух — руки вытянуты, голова к прицелу. Обрез держат ближе — левой до цевья тоже надо дотянуться.
            // Цель сбоку: одно плечо уходит назад, и руки сгибаются, чтобы достать.
            const double Aside = Side * Side * .0024;
            const FVector Out0 = C.bOne ? FVector(80 - Aside - Flip * .24, 8, 9 + Flip * .27) : C.bFore ? FVector(43 - C.Kick * 1.1, 5, 4 + C.Kick * .4) : FVector(64 - Aside - Flip * .22, 3, 9 + Flip * .32);
            Goal = From(Out0) + Way.RotateVector(C.Sway * (C.bOne ? .5 : .3));
            GoalTurn = Shot * FRotator(Flip, Flip * .06f, 0).Quaternion();
        }
        else
        {
            // Удар правой: стойка, замах, цель, доводка. Места — от груди вдоль взгляда.
            static const float T[] = {0, .22f, .42f, .6f, 1};
            FVector At(34, 13, -9), Aim(16, -14, 0), Other(27, -13, 2);
            FVector OtherWay(.55, .25, .8), OtherUp(-.8, .1, .55);
            LeftGrip = .3f;
            if (C.Grasp == EGrasp::Knife)
            {
                if (bSwing)
                {
                    static const FVector Pos[3][5] = {{{34, 13, -9}, {13, 33, 10}, {56, 4, 3}, {37, -22, -9}, {34, 13, -9}}, {{34, 13, -9}, {23, -18, 7}, {56, 8, 3}, {33, 35, -5}, {34, 13, -9}}, {{34, 13, -9}, {13, 22, -11}, {60, 5, 4}, {52, 6, 0}, {34, 13, -9}}};
                    static const FVector Ang[3][5] = {{{16, -14, 0}, {38, 34, 0}, {0, -22, -40}, {-10, -78, -50}, {16, -14, 0}}, {{16, -14, 0}, {8, -88, 20}, {0, 6, 40}, {-6, 58, 30}, {16, -14, 0}}, {{16, -14, 0}, {4, -8, 0}, {0, -2, 0}, {0, -2, 0}, {16, -14, 0}}};
                    At = Curve(T, Pos[C.Blow % 3], C.Swing);
                    Aim = Curve(T, Ang[C.Blow % 3], C.Swing);
                    static const FVector Guard[] = {{27, -13, 2}, {33, -12, 4}, {16, -20, -4}, {18, -20, -2}, {27, -13, 2}};
                    Other = Curve(T, Guard, C.Swing);
                }
                GoalTurn = Shot * FRotator(Aim.X, Aim.Y, Aim.Z).Quaternion();
            }
            else if (bFists)
            {
                const bool bRight = C.Blow % 2 != 0;
                At = FVector(27, 9, 7);
                Other = FVector(33, -9, 9);
                const FVector Fold(.5, 0, .87), Thumb(-.86, 0, .5);
                float Out0 = 0;
                if (bSwing)
                {
                    static const float B[] = {0, .14f, .36f, .5f, 1};
                    const FVector& Base = bRight ? At : Other;
                    const FVector Pos[] = {Base, Base + FVector(-7, bRight ? 3 : -3, -3), FVector(59, bRight ? -1 : 1, 7), FVector(52, bRight ? 1 : -1, 6), Base};
                    static const FVector Ext[] = {{0, 0, 0}, {.05, 0, 0}, {1, 0, 0}, {.8, 0, 0}, {0, 0, 0}};
                    (bRight ? At : Other) = Curve(B, Pos, C.Swing);
                    Out0 = FMath::Clamp(float(Curve(B, Ext, C.Swing).X), 0.f, 1.f);
                }
                // В выпаде кулак ладонью вниз, в защите — к лицу.
                auto Fist = [&](int32 S, float Reach) { const double In = S ? -1 : 1; return Shot * FQuat::Slerp(Frame(Fold + FVector(0, In * .22, 0), Thumb), Frame(FVector(1, 0, 0), FVector(0, In, .25)), Reach); };
                GoalTurn = Fist(1, bRight ? Out0 : 0) * GripTurn().Inverse();
                const FQuat L = Shot.Inverse() * Fist(0, bRight ? 0 : Out0);
                OtherWay = L.GetForwardVector();
                OtherUp = L.GetUpVector();
                LeftGrip = 1;
            }
            else if (C.bPlace)
            {
                At = FVector(26, 9, -20);
                Aim = FVector(0, -10, 0);
                Other = FVector(26, -9, -20);
                if (bSwing)
                {
                    static const float B[] = {0, .3f, .58f, .72f, 1};
                    static const FVector Pos[] = {{26, 9, -20}, {36, 9, -22}, {47, 7, -30}, {40, 9, -26}, {26, 9, -20}}, Two[] = {{26, -9, -20}, {36, -9, -22}, {47, -8, -30}, {38, -12, -26}, {26, -9, -20}};
                    At = Curve(B, Pos, C.Swing);
                    Other = Curve(B, Two, C.Swing);
                }
                OtherWay = FVector(1, .25, 0);
                OtherUp = FVector(0, -.1, 1);
                GoalTurn = Shot * FRotator(Aim.X, Aim.Y, 0).Quaternion();
            }
            else
            {
                At = FVector(20, 22, 2);
                Aim = FVector(48, 0, 0);
                if (bSwing)
                {
                    static const float B[] = {0, .26f, .42f, .53f, .7f, 1};
                    static const FVector Pos[] = {{20, 22, 2}, {-15, 34, 17}, {4, 30, 33}, {40, 16, 28}, {42, 2, -4}, {20, 22, 2}};
                    static const FVector Ang[] = {{48, 0, 0}, {105, 14, 0}, {92, 4, 0}, {25, -4, 0}, {-22, -14, 0}, {48, 0, 0}};
                    static const FVector Two[] = {{27, -13, 2}, {46, -12, 12}, {34, -18, 4}, {15, -24, -10}, {13, -24, -14}, {27, -13, 2}};
                    At = Curve(B, Pos, C.Swing);
                    Aim = Curve(B, Ang, C.Swing);
                    Other = Curve(B, Two, C.Swing);
                }
                GoalTurn = Shot * FRotator(Aim.X, Aim.Y, 0).Quaternion();
            }
            Goal = From(At);
            GoalLeft = From(Other);
            GoalLeftTurn = Shot * Frame(OtherWay, OtherUp);
            Join = Ease(.05f, .9f, Ready);
        }
        // Подъём — дугой через грудь: так пистолет не чертит полукруг стволом вбок.
        const FVector Mid = P.Hips + Chest.RotateVector(FVector(27, 13, 24));
        FVector Grip = FMath::Lerp(FMath::Lerp(Rest, Mid, double(Ready)), FMath::Lerp(Mid, Goal, double(Ready)), double(Ready));
        FQuat Pointed = FQuat::Slerp(Loose, GoalTurn, Ready);
        if (Work > 0)
        {
            const FVector Table = Pivot + Way.RotateVector(Pull.At + C.Sway * .5);
            Grip = FMath::Lerp(Grip, Table, double(Work));
            Pointed = FQuat::Slerp(Pointed, Way * FRotator(Up * .25f, 0, 0).Quaternion() * (bFar ? FRotator(Pull.Tilt.X, Pull.Tilt.Y, Pull.Tilt.Z) : LoadTilt(C.Load, FMath::Max(0.f, C.Loading))).Quaternion(), Work);
        }
        if (C.Stow > 0)
        {
            // Убирает и достаёт из-за правого бедра.
            const FVector Hip = P.Hips + Way.RotateVector(FVector(-7, 25, -3));
            const FQuat Tucked = Way * FRotator(-82, 0, 0).Quaternion();
            Grip = FMath::Lerp(Grip, Hip, double(C.Stow));
            Pointed = FQuat::Slerp(Pointed, Tucked, C.Stow);
            Join *= 1 - C.Stow;
        }
        const FTrick Fun = C.Trick && bGun ? Trick(C.Trick, C.Time) : FTrick();
        if (Fun.Weight > 0)
        {
            Grip = FMath::Lerp(Grip, P.Hips + Way.RotateVector(Fun.At), double(Fun.Weight));
            Pointed = FQuat::Slerp(Pointed, Way * Fun.Turn, Fun.Weight);
            P.Head = (P.Head.Quaternion() * Fun.Head.Quaternion()).Rotator();
        }
        const FTransform Gun = Fun.bFree ? FTransform(Way * Fun.Gun.GetRotation(), P.Hips + Way.RotateVector(Fun.Gun.GetLocation())) : FTransform(Pointed, Grip);
        Out.bFree = Fun.bFree;
        P.HandRight = Grip;
        P.HandTurnRight = (Pointed * GripTurn()).Rotator();

        // ---- Левая рука.
        if (bGun)
        {
            // Поддержка: ладонь слева на рукояти, пальцы поверх пальцев правой, большой вперёд вдоль рамы. У обреза — за цевьё.
            const FTransform Cup = C.bFore ? FTransform(Pointed * ForeTurn(), Gun.TransformPositionNoScale(C.Fore))
                : FTransform(Pointed * FRotator(-24, 27, -6).Quaternion(), Gun.TransformPositionNoScale(PistolCup()));
            const float CupGrip = C.bFore ? .7f : .62f;
            // Свободная рука опущена и чуть согнута, на ходу идёт с шагом; грудь развёрнута, поэтому кисть чуть позади бедра.
            const FTransform Hang(Free.HandTurnLeft.Quaternion(), Free.HandLeft + Way.RotateVector(FVector(-7, 2, 7)) * (C.bOne ? Ready : 0));
            const float J = C.bOne ? 0 : Join;
            FTransform Left(FQuat::Slerp(Hang.GetRotation(), Cup.GetRotation(), J), FMath::Lerp(Hang.GetLocation(), Cup.GetLocation(), double(J)));
            LeftGrip = FMath::Lerp(Free.Grip, CupGrip, J);
            if (C.Loading >= 0 && C.Load != ELoad::None)
            {
                float Grab = LeftGrip;
                Left = Reach(C, Gun, Left, Way, Way * FRotator(0, Pull.Body.X * .6, 0).Quaternion(), P.Hips, LeftGrip, Grab);
                LeftGrip = Grab;
                Out.bItem = HasItem(C.Load, C.Loading) && !(C.bFore && C.Loading > .7f);
            }
            if (Fun.LeftWeight > 0)
            {
                const FTransform Own(FQuat::Slerp(Way * Fun.LeftTurn, Pointed * FRotator(-24, 27, -6).Quaternion(), Fun.Cup), FMath::Lerp(P.Hips + Way.RotateVector(Fun.Left), FTransform(Pointed, Grip).TransformPositionNoScale(PistolCup()), double(Fun.Cup)));
                Left = FTransform(FQuat::Slerp(Left.GetRotation(), Own.GetRotation(), Fun.LeftWeight), FMath::Lerp(Left.GetLocation(), Own.GetLocation(), double(Fun.LeftWeight)));
                LeftGrip = FMath::Lerp(LeftGrip, Fun.LeftGrip, Fun.LeftWeight);
            }
            P.HandLeft = Left.GetLocation();
            P.HandTurnLeft = Left.Rotator();
        }
        else
        {
            P.HandLeft = FMath::Lerp(Free.HandLeft, GoalLeft, double(Join));
            P.HandTurnLeft = FQuat::Slerp(Free.HandTurnLeft.Quaternion(), GoalLeftTurn, Join).Rotator();
            LeftGrip = FMath::Lerp(Free.Grip, LeftGrip, Join);
        }
        P.GripLeft = LeftGrip;
        P.GripRight = bFists ? FMath::Lerp(FMath::Max(Free.Grip, .45f), 1.f, FMath::Max(Ready, C.Stow * .4f)) : C.Grasp == EGrasp::Throw ? .62f : .84f;
        P.Index = bGun ? FMath::Lerp(1.f, .45f, Ready * (1 - Work)) : 0;
        P.Elbows = FMath::Lerp(Free.Elbows, C.bOne ? .3f : bGun ? .38f : .6f, FMath::Max(Raised, Fun.Weight));
        P.Plumb = FMath::Max(Raised, Fun.Weight);
        if (Fun.Weight > 0) P.GripRight = Fun.Grip;
        return Gun;
    }
}

// ---------------------------------------------------------------- Длинное оружие

FTransform ObolonRider::Carry(FObolonRiderPose& P, const FCarry& C, FHeld* Held)
{
    FHeld Own;
    FHeld& Out = Held ? *Held : Own;
    Out = FHeld();
    if (C.Grasp != EGrasp::Long) return ObolonCarry::Short(P, C, Out);
    using namespace ObolonCarry;
    const FObolonRiderPose Free = P;
    const float Work = Working(C), Ready = C.Ready * (1 - C.Low), Up = float(FRotator::NormalizeAxis(C.Aim.Pitch));
    const double Trunk = P.Body.Yaw; // грудь на ходу поворачивается за ногами, опущенное оружие идёт вместе с ней
    // Стрелок стоит вполоборота, левое плечо впереди; корпус помогает поднять и опустить ствол.
    const float Blade = (30 * Ready + 10 * (1 - C.Ready) * (1 - C.Low)) * (1 - C.Stow);
    P.Body.Pitch += Up * .34f * Ready - 3 * Ready;
    // Вокруг собственной оси корпуса, а не вокруг отвеса: иначе наклон вперёд ушёл бы вбок, и в приседе спину скосило бы вправо.
    P.Body = (P.Body.Quaternion() * FRotator(0, Blade, 0).Quaternion()).Rotator();
    P.Twist -= Blade * .7f;
    P.Head = FQuat::Slerp(P.Head.Quaternion(), FRotator(Up * .9f - 5, C.Aim.Yaw, 9).Quaternion(), Ready).Rotator();

    // Место рукояти: у плеча, на поясе, поперёк груди. Плечо берём от позы корпуса, поэтому от него оружие не отрывается.
    const FQuat Chest = P.Body.Quaternion(), Way = FRotator(0, C.Yaw + FMath::FindDeltaAngleDegrees(double(C.Yaw), Trunk) * (1 - C.Ready), 0).Quaternion();
    const FVector Shoulder = P.Hips + Chest.RotateVector(FVector(-P.Curl * .35, 16, 45));
    const FQuat Shot = C.Aim.Quaternion();
    const FVector AtShoulder = Shoulder + Shot.RotateVector(FVector(C.Stock + 5 - C.Kick, -3, 3.5));
    const FVector AtBelt = Shoulder + Way.RotateVector(FVector(24 - C.Kick, 1, -26));
    const FVector AtChest = Shoulder + Way.RotateVector(FVector(24, -5, -22));
    FVector Grip = FMath::Lerp(FMath::Lerp(AtBelt, AtChest, double(C.Low)), AtShoulder, double(Ready));
    Grip += Way.RotateVector(C.Sway * (1 - .7 * Ready));
    Grip += Way.RotateVector(FVector(-1, -1, -7) * Work + FVector(-10, 8, -20 + 5 * P.Curl / 19) * C.Stow);
    if (C.Bolt >= 0) Grip += Way.RotateVector(FVector(-1, 0, -3)) * FMath::Sin(C.Bolt * UE_PI); // пока работает затвором, приклад чуть опущен
    const FQuat Down = (Way * FRotator(-27, -24, 0).Quaternion()), Across = (Way * FRotator(33, -52, -12).Quaternion());
    FQuat Turn = FQuat::Slerp(FQuat::Slerp(Down, Across, C.Low), Shot * FRotator(C.Kick * .9f, 0, 0).Quaternion(), Ready);
    Turn = Turn * FRotator(16 * Work - 42 * C.Stow, 0, -24 * Work).Quaternion();

    const FTransform Gun(Turn, Grip);
    P.HandRight = Grip;
    P.HandTurnRight = (Turn * GripTurn()).Rotator();
    // Левая: снизу под цевьём, большой палец вдоль ствола. На перезарядке идёт к магазину и обратно.
    // Далеко внизу или вверху цевьё не достать — ладонь съезжает по нему ближе к рукояти.
    FVector Fore = C.Fore - FVector(C.Pump * 8, 0, 0);
    const FVector Left = P.Hips + Chest.RotateVector(FVector(-P.Curl * .35, -17, 44));
    for (int32 I = 0; I < 6; ++I) Fore.X = FMath::Max(8., Fore.X - 1.3 * FMath::Max(0., FVector::Dist(Gun.TransformPositionNoScale(Fore), Left) - 58));
    const float Away = Ease(.1f, .9f, C.Stow); // новое оружие ещё за спиной: рука опущена, как у идущего
    const FQuat Level = Way * Frame(FVector(.72, .6, -.25), FVector(.2, .1, 1)), Loose = Free.HandTurnLeft.Quaternion();
    FTransform Hand(FQuat::Slerp(FQuat::Slerp(Turn * ForeTurn(), Level, Away), FQuat::Slerp(Level, Loose, Away), Away), FMath::Lerp(Gun.TransformPositionNoScale(Fore), Free.HandLeft, double(Away)));
    P.Wrist = 1;
    P.Grip = .82f;
    if (C.Loading >= 0 && C.Load != ELoad::None)
    {
        float Grab = P.Grip;
        Hand = Reach(C, Gun, Hand, Way, Way, P.Hips, P.Grip, Grab);
        P.GripLeft = Grab;
        Out.bItem = HasItem(C.Load, C.Loading);
        // До магазина у пояса рука дотягивается не из всякого наклона: ладонь останавливается, где может.
        if (const FVector To = Hand.GetLocation() - Left; To.SizeSquared() > 56 * 56) Hand.SetLocation(FMath::Lerp(Hand.GetLocation(), Left + To.GetSafeNormal() * 56, double(Work)));
    }
    P.HandLeft = Hand.GetLocation();
    P.HandTurnLeft = Hand.Rotator();
    P.Index = FMath::Lerp(1.f, .45f, Ready * (1 - Work));
    if (C.Bolt >= 0)
    {
        // Продольный затвор: правая кисть сходит с рукояти, поднимает ручку, тянет, толкает, опускает. Оружие держат левая и плечо.
        static const float T[] = {0, .16f, .26f, .33f, .45f, .56f, .7f, .78f, .92f, 1};
        static const FVector At[] = {{0, 0, 0}, {0, 0, 0}, {0, 6.5, 4}, {0, 6, 8}, {-9, 6, 7.5}, {-9, 6, 7.5}, {0, 6, 7.5}, {0, 6.5, 4}, {0, 0, 0}, {0, 0, 0}};
        const float Off = Ease(.16f, .26f, C.Bolt) * (1 - Ease(.78f, .92f, C.Bolt));
        P.HandRight = Gun.TransformPositionNoScale(Curve(T, At, C.Bolt));
        P.HandTurnRight = FQuat::Slerp(Turn * GripTurn(), Turn * Frame(FVector(.72, -.62, .3), FVector(.1, .5, .86)), Off).Rotator();
        P.GripRight = FMath::Lerp(.82f, .6f, Off);
        Out.bFree = true;
    }
    P.Elbows = FMath::Lerp(.45f, .7f, Ready);
    P.Plumb = Ready;
    return Gun;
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

void FObolonSettle::Apply(FObolonRiderPose& P, float Yaw, uint32 Key, float Dt, float Seconds, bool bCalm)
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
        S.Grip[0] = P.GripLeft < 0 ? P.Grip : P.GripLeft;
        S.Grip[1] = P.GripRight < 0 ? P.Grip : P.GripRight;
        S.Index = P.Index;
    };
    FState Now;
    Read(Now);
    if (!bReady || Dt > .25f) { bReady = true; Was = Key; Left = 0; Last = Now; return; }
    if (Key != Was)
    {
        // Другое действие началось посреди этого: разница поз не пропадает рывком, а тает.
        Was = Key;
        for (int32 I = 0; I < 2; ++I) { Off.At[I] = Last.At[I] - Now.At[I]; Off.Turn[I] = Last.Turn[I] * Now.Turn[I].Inverse(); Off.Grip[I] = Last.Grip[I] - Now.Grip[I]; }
        Off.Body = Last.Body * Now.Body.Inverse();
        Off.Head = Last.Head * Now.Head.Inverse();
        Off.Twist = Last.Twist - Now.Twist;
        Off.Elbows = Last.Elbows - Now.Elbows;
        Off.Plumb = Last.Plumb - Now.Plumb;
        Off.Index = Last.Index - Now.Index;
        Left = Time = Seconds;
    }
    if (bCalm) Off.Turn[0] = FQuat::Identity; // меняя оружие, левая кисть поворачивается к новому месту кратчайшим путём, скорость держит предел ниже
    if (Left > 0)
    {
        Left = FMath::Max(0.f, Left - Dt);
        const float W = FMath::SmoothStep(0.f, 1.f, Left / Time);
        auto Part = [W](const FQuat& Q) { return FQuat::Slerp(FQuat::Identity, Q, W); };
        for (int32 I = 0; I < 2; ++I)
        {
            P.Hand(I) += Way.RotateVector(Off.At[I] * W);
            P.HandTurn(I) = (Way * Part(Off.Turn[I]) * Now.Turn[I]).Rotator();
        }
        P.Body = (Way * Part(Off.Body) * Now.Body).Rotator();
        P.Head = (Way * Part(Off.Head) * Now.Head).Rotator();
        P.Twist += Off.Twist * W;
        P.Elbows += Off.Elbows * W;
        P.Plumb += Off.Plumb * W;
        P.GripLeft = Now.Grip[0] + Off.Grip[0] * W;
        P.GripRight = Now.Grip[1] + Off.Grip[1] * W;
        P.Index += Off.Index * W;
    }
    const double Trunk = bCalm ? 29 : 19; // меняя оружие, руки обходят тело шире
    ObolonRider::Clear(P, Yaw, Trunk);
    Read(Now);
    for (int32 I = 0; I < 2; ++I)
    {
        if (Dt <= 0 || (!bCalm && !bLate[I])) { bLate[I] = false; continue; }
        const FVector To = Now.At[I] - Last.At[I];
        const double Far = To.Size(), Most = 850 * Dt, Turned = Now.Turn[I].AngularDistance(Last.Turn[I]), Widest = FMath::DegreesToRadians(800 * Dt);
        bLate[I] = Far > Most || Turned > Widest;
        if (!bLate[I]) continue;
        if (Far > Most) Now.At[I] = Last.At[I] + To * (Most / Far);
        if (Turned > Widest) Now.Turn[I] = FQuat::Slerp(Last.Turn[I], Now.Turn[I], Widest / Turned);
        P.Hand(I) = P.Hips + Way.RotateVector(Now.At[I]);
        P.HandTurn(I) = (Way * Now.Turn[I]).Rotator();
    }
    if (bLate[0] || bLate[1]) { ObolonRider::Clear(P, Yaw); Read(Now); }
    Last = Now;
}
