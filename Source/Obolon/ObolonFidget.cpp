#include "ObolonFidget.h"
#include "ObolonFace.h"
#include "ObolonRider.h"

namespace
{
    /** Точки тела, к которым идёт рука. Rest — обычная поза: рука там, где её держит всё остальное. Free — перед грудью, в воздухе. */
    enum ESpot : uint8 { Rest, Free, Mouth, Chin, Nose, Brow, Hair, Nape, Neck, Far, Pocket, Spots };
    struct FSpot { int32 Bone; FVector At; };
    /** Место на стоящем человеке, см: вперёд, в сторону своей руки, вверх. Far — другое плечо. Сняты с модели SK_Rider. */
    const FSpot& SpotAt(ESpot S)
    {
        using R = FObolonRiderRig;
        static const FSpot All[Spots] = {{R::Spine3, {0, 0, 0}}, {R::Spine3, {0, 0, 120}}, {R::Head, {11, 0, 157.5}}, {R::Head, {10.4, 0, 153.2}}, {R::Head, {12.6, 0, 160.8}}, {R::Head, {10.3, 0, 168.5}},
            {R::Head, {0, 9.5, 171}}, {R::Head, {-6.5, 5.5, 157}}, {R::Neck, {6, 6.5, 149}}, {R::Spine3, {3, -23, 143}}, {R::Pelvis, {12.4, 12.4, 101.8}}};
        return All[S];
    }

    /** Ключ руки: когда, у какой точки, сдвиг от неё, куда смотрят пальцы и большой палец (всё — вперёд, в сторону своей руки, вверх от этой кости), насколько сжат кулак. */
    struct FHandKey
    {
        float T = 0;
        ESpot Spot = Rest;
        FVector At = FVector::ZeroVector, Fingers = FVector::ForwardVector, Thumb = FVector::UpVector;
        float Grip = 0;
        bool bTips = false; // касается подушечками пальцев, а не ладонью
    };
    struct FHeadKey { float T, Pitch, Yaw, Roll; };       // голова: вверх, вправо, к правому плечу
    struct FFaceKey { float T, Blink, Squint, Pucker; };
    struct FSpan { float From = 0, To = 0; };
    struct FAct
    {
        float Long;
        bool bBoth;       // правая рука — зеркально левой
        FVector Elbow;    // куда отвести локоть: вперёд, наружу, вверх; ноль — висит сам
        FSpan Rub, Scratch;
        TArray<FHandKey> Left, Right;
        TArray<FHeadKey> Head;
        TArray<FFaceKey> Face;
    };

    /** Девять движений. Фазы сняты с роликов заказчика; места подобраны по модели так, чтобы кожа ладони легла на кожу лица. */
    const FAct& MoveAt(EObolonFidget Move)
    {
        static const FAct All[] = {
        // Потёр подбородок, размял шею: IMG_5806.
        {5.2f, false, {0, 0, 0}, {}, {},
            {{0}, {.5f, Free, {25, 15, 2}, {.5, -.3, .8}, {-.5, .5, .5}, .35f}, {.95f, Mouth, {3.1, 4.2, -3}, {-.05, -.8, .6}, {.1, .6, .8}, .2f},
             {1.45f, Mouth, {3.1, 4, -3.4}, {-.05, -.8, .6}, {.1, .6, .8}, .24f}, {1.9f, Chin, {1.2, 1.6, -.2}, {-.1, -.72, .69}, {.25, .66, .7}, .34f, true},
             {2.3f, Chin, {.6, 2.6, -1}, {-.1, -.72, .69}, {.25, .66, .7}, .3f, true}, {2.7f, Neck, {1.2, -1.5, 1}, {-.3, -.55, .78}, {.5, .6, .6}, .3f, true},
             {3.05f, Neck, {.9, .2, -.6}, {-.3, -.5, .8}, {.5, .6, .6}, .34f, true}, {3.3f, Neck, {4, 2, -3}, {-.2, -.5, .84}, {.5, .6, .6}, .34f, true},
             {3.65f, Free, {27, 15, 2}, {.5, -.4, .6}, {-.4, .5, .6}, .4f}, {4.25f}},
            {},
            {{0, 0, 0, 0}, {.45f, -12, 0, 0}, {1.3f, -10, 0, 0}, {1.8f, 14, 0, 0}, {2.3f, 17, -4, 0}, {2.9f, 13, 16, 2}, {3.4f, 2, 6, 0}, {3.9f, -6, -6, -13}, {4.5f, -8, -8, -16}, {5.2f, 0, 0, 0}},
            {{0, 0, 0, 0}, {.9f, .3f, .2f, 0}, {1.9f, .5f, .5f, 0}, {3, .25f, .4f, 0}, {3.9f, .6f, .2f, 0}, {5.2f, 0, 0, 0}}},
        // Греет руки: IMG_5807.
        {5.8f, true, {0, 0, 0}, {3.6f, 4.9f}, {},
            {{0}, {.45f, Free, {27, 13, 8}, {.3, -.5, .8}, {-.6, .3, .7}, .35f}, {.85f, Mouth, {7.2, 1.9, -3.4}, {.05, -.62, .78}, {-.75, .5, .43}, .42f},
             {2.95f, Mouth, {7.2, 1.9, -3.6}, {.05, -.62, .78}, {-.75, .5, .43}, .42f}, {3.5f, Free, {25, .45, 21}, {.38, .02, .92}, {-.92, 0, .38}, .03f},
             {4.95f, Free, {25, .45, 20}, {.38, .02, .92}, {-.92, 0, .38}, .03f}, {5.3f, Free, {26, 13, -2}, {.5, -.2, .4}, {-.4, .1, .9}, .3f}, {5.8f}},
            {},
            {{0, 0, 0, 0}, {.8f, -9, 0, 0}, {2.9f, -8, 0, 0}, {3.5f, -3, 4, 0}, {4, -4, -3, 0}, {4.4f, -5, -34, 0}, {4.9f, -5, -36, 0}, {5.8f, 0, 0, 0}},
            {{0, 0, 0, 0}, {.8f, .1f, .1f, .2f}, {1, .2f, .3f, .9f}, {1.7f, .1f, .2f, .9f}, {1.9f, 0, .1f, .2f}, {2.1f, .2f, .3f, .9f}, {2.9f, .1f, .2f, .9f}, {3.3f, 0, 0, 0}, {5.8f, 0, 0, 0}}},
        // Вытер лицо: IMG_5808.
        {5.1f, false, {0, 0, 0}, {}, {},
            {{0}, {.42f, Free, {26, 15, 6}, {.3, -.4, .85}, {-.5, .5, .6}, .3f}, {.8f, Brow, {1.9, 3.4, .2}, {-.05, -.93, .36}, {-.12, .36, .93}, .12f},
             {1.9f, Brow, {1.8, 3.2, -.6}, {-.05, -.93, .36}, {-.12, .36, .93}, .12f}, {2.5f, Nose, {1.2, 3.6, 1.5}, {-.05, -.88, .47}, {.1, .47, .88}, .14f},
             {3.3f, Nose, {1.2, 3.6, -1.5}, {-.05, -.86, .5}, {.1, .5, .86}, .16f}, {3.8f, Mouth, {2.85, 3.2, -1.2}, {-.05, -.84, .54}, {.1, .54, .84}, .2f},
             {4.2f, Chin, {1.8, 2.2, -.2}, {-.05, -.75, .66}, {.2, .64, .74}, .3f, true}, {4.55f, Free, {28, 15, 6}, {.5, -.4, .6}, {-.4, .5, .6}, .4f}, {5.1f}},
            {},
            {{0, 0, 0, 0}, {.7f, -14, 3, 0}, {1.9f, -17, 3, 0}, {3.2f, -13, 2, 0}, {4, -4, 0, 0}, {4.4f, 4, 0, 0}, {5.1f, 0, 0, 0}},
            {{0, 0, 0, 0}, {.6f, .5f, .2f, 0}, {.85f, 1, .4f, 0}, {3.6f, 1, .4f, 0}, {4.1f, .3f, .2f, 0}, {5.1f, 0, 0, 0}}},
        // Руки в карманы: IMG_5809.
        {7, true, {0, 0, 0}, {}, {},
            {{0}, {.5f, Pocket, {5, 15, 4}, {.6, -.5, -.65}, {.75, .2, .6}, .35f}, {.75f, Pocket, {3, 8, 2}, {.6, -.72, -.5}, {.72, .35, .55}, .5f},
             {1.1f, Pocket, {0, 0, 0}, {.47, -.75, -.47}, {.47, -.86, -.01}, .6f}, {6, Pocket, {0, 0, 0}, {.47, -.75, -.47}, {.47, -.86, -.01}, .6f},
             {6.3f, Pocket, {3, 8, 2}, {.6, -.72, -.5}, {.72, .35, .55}, .5f}, {6.55f, Pocket, {5, 15, 3}, {.6, -.5, -.65}, {.75, .2, .6}, .35f}, {7}},
            {},
            {{0, 0, 0, 0}, {.45f, 20, 0, 0}, {1.1f, 20, -6, 0}, {1.6f, -10, 0, 0}, {2, -34, 8, 0}, {2.5f, -32, 8, 0}, {3.2f, -6, 32, 0}, {4.1f, -5, 36, 0}, {4.6f, -4, 4, 0}, {5, -5, -32, 0}, {5.6f, -5, -34, 0}, {6.3f, 0, 0, 0}, {7, 0, 0, 0}},
            {}},
        // Стряхнул пыль с плеч: IMG_5810.
        {3.3f, false, {.55, .75, -.35}, {}, {},
            {{0}, {.28f, Free, {30, 5, 2}, {.3, -.8, .4}, {-.4, .3, .9}, .3f}, {.52f, Far, {8, 4, 4}, {-.35, -.9, .2}, {-.2, .25, .95}, .16f},
             {.7f, Far, {9, 1.5, -2}, {-.35, -.93, -.1}, {-.2, 0, .98}, .12f}, {.87f, Far, {8, 4, 4}, {-.35, -.9, .2}, {-.2, .25, .95}, .16f},
             {1.05f, Far, {9.5, 1, -4}, {-.35, -.93, -.1}, {-.2, 0, .98}, .12f}, {1.3f, Free, {31, 3, 2}, {.35, -.8, .2}, {-.3, .2, .9}, .3f}, {1.75f}},
            {{1.4f}, {1.7f, Free, {30, 5, 2}, {.3, -.8, .4}, {-.4, .3, .9}, .3f}, {1.95f, Far, {8, 4, 4}, {-.35, -.9, .2}, {-.2, .25, .95}, .16f},
             {2.13f, Far, {9, 1.5, -2}, {-.35, -.93, -.1}, {-.2, 0, .98}, .12f}, {2.3f, Far, {8, 4, 4}, {-.35, -.9, .2}, {-.2, .25, .95}, .16f},
             {2.5f, Far, {9.5, 1, -4}, {-.35, -.93, -.1}, {-.2, 0, .98}, .12f}, {2.78f, Free, {31, 3, 2}, {.35, -.8, .2}, {-.3, .2, .9}, .3f}, {3.3f}},
            {{0, 0, 0, 0}, {.45f, -16, 34, 4}, {1.1f, -16, 32, 4}, {1.5f, -6, 0, 0}, {1.9f, -16, -34, -4}, {2.55f, -16, -32, -4}, {3.3f, 0, 0, 0}},
            {}},
        // Поправил волосы: IMG_5811.
        {3.1f, false, {.3, .6, -.5}, {}, {},
            {{0}, {.25f, Free, {22, 27, 6}, {.2, -.1, .95}, {-.5, .1, .3}, .25f}, {.5f, Hair, {6, 2.5, 3}, {-.45, -.5, .74}, {-.6, .8, .1}, .18f, true},
             {.8f, Hair, {1, 1.2, 2}, {-.5, -.45, .74}, {-.6, .8, .1}, .24f, true}, {1.15f, Hair, {-3.5, 1.5, 0}, {-.6, -.3, .74}, {-.6, .8, .1}, .2f, true},
             {1.4f, Free, {14, 30, 20}, {.1, -.1, .95}, {-.6, .3, .2}, .25f}, {1.85f}},
            {{1.3f}, {1.6f, Free, {22, 27, 6}, {.2, -.1, .95}, {-.5, .1, .3}, .25f}, {1.85f, Hair, {6, 2.5, 3}, {-.45, -.5, .74}, {-.6, .8, .1}, .18f, true},
             {2.1f, Hair, {1, 1.2, 2}, {-.5, -.45, .74}, {-.6, .8, .1}, .24f, true}, {2.35f, Hair, {-3.5, 1.5, 0}, {-.6, -.3, .74}, {-.6, .8, .1}, .2f, true},
             {2.5f, Free, {17, 31, 14}, {.3, -.1, .9}, {-.8, .2, .2}, .25f}, {3.1f}},
            {{0, 0, 0, 0}, {.5f, -4, 0, -8}, {1.1f, -4, 0, -9}, {1.5f, -2, 0, 0}, {1.9f, -3, 0, 7}, {2.4f, -3, 0, 7}, {3, 0, 0, 0}},
            {{0, 0, 0, 0}, {.6f, .2f, .3f, 0}, {2.4f, .2f, .3f, 0}, {2.9f, 0, 0, 0}}},
        // Почесал затылок: IMG_5812.
        {3.2f, false, {.3, .72, -.55}, {}, {.85f, 2.3f},
            {{0}, {.3f, Free, {20, 30, 4}, {.3, -.1, .9}, {-.8, .1, .3}, .3f}, {.65f, Nape, {.6, 2.2, .8}, {-.62, -.62, .48}, {-.6, .05, -.8}, .3f, true},
             {.88f, Nape, {.8, 1.9, -.9}, {-.62, -.62, .48}, {-.6, .05, -.8}, .38f, true}, {2.3f, Nape, {.8, 1.9, -.3}, {-.62, -.62, .48}, {-.6, .05, -.8}, .34f, true},
             {2.62f, Free, {18, 31, 18}, {.2, -.1, .95}, {-.9, .1, .2}, .3f}, {3.2f}},
            {},
            {{0, 0, 0, 0}, {.65f, -7, 4, 13}, {2.3f, -9, 5, 15}, {2.8f, 0, 0, 2}, {3.2f, 0, 0, 0}},
            {{0, 0, 0, 0}, {.8f, .35f, .55f, 0}, {2.3f, .3f, .5f, 0}, {3.2f, 0, 0, 0}}},
        // Хрустнул пальцами: IMG_5813, короче.
        {4.6f, false, {0, 0, 0}, {}, {},
            {{0}, {.4f, Free, {29, 9, 14}, {.3, -.6, .7}, {-.4, .3, .8}, .4f}, {.7f, Free, {28, -.5, 24}, {.25, -.9, .35}, {-.5, .2, .84}, .5f},
             {1.05f, Free, {26.5, -2, 23.5}, {.25, -.9, .35}, {-.5, .2, .84}, .62f}, {1.35f, Free, {28, -.5, 24}, {.25, -.9, .35}, {-.5, .2, .84}, .5f},
             {1.7f, Free, {26.5, -2, 23.5}, {.25, -.9, .35}, {-.5, .2, .84}, .64f}, {2, Free, {28, 2, 23}, {.3, -.8, .5}, {-.5, .2, .84}, .4f},
             {2.4f, Free, {28.5, 0, 22}, {.3, -.85, .42}, {-.5, .2, .84}, .55f}, {3.9f, Free, {28.5, 0, 22}, {.3, -.85, .42}, {-.5, .2, .84}, .55f},
             {4.15f, Free, {28, 14, 8}, {.4, -.3, .4}, {-.4, .3, .8}, .3f}, {4.6f}},
            {{0}, {.4f, Free, {27, 13, 12}, {.3, -.5, .8}, {-.6, .3, .7}, .6f}, {.7f, Free, {25, 7.5, 23}, {.35, -.45, .82}, {-.75, .3, .55}, .85f},
             {1.7f, Free, {25, 7.5, 23}, {.35, -.45, .82}, {-.75, .3, .55}, .85f}, {2, Free, {25, 8, 22}, {.35, -.45, .82}, {-.75, .3, .55}, .5f},
             {2.4f, Free, {25, 8, 20}, {.4, -.5, .77}, {-.75, .3, .55}, .22f}, {3.9f, Free, {25, 8, 20}, {.4, -.5, .77}, {-.75, .3, .55}, .22f},
             {4.15f, Free, {27, 15, 8}, {.4, -.3, .4}, {-.5, .2, .8}, .3f}, {4.6f}},
            {{0, 0, 0, 0}, {.6f, -14, 5, 0}, {1.8f, -13, 5, 0}, {2.4f, -16, 6, 0}, {3.9f, -14, 6, 0}, {4.6f, 0, 0, 0}},
            {{0, 0, 0, 0}, {.9f, .1f, .3f, 0}, {1.8f, .1f, .3f, 0}, {4.6f, 0, 0, 0}}},
        // Потёр нос: IMG_5815.
        {2.2f, false, {0, 0, 0}, {}, {},
            {{0}, {.36f, Free, {26, 15, 6}, {.3, -.4, .85}, {-.5, .5, .6}, .4f}, {.62f, Nose, {.2, 1, -.6}, {-.35, -.62, .7}, {.1, .7, .7}, .52f, true},
             {.95f, Nose, {.3, 1.4, -1.1}, {-.35, -.62, .7}, {.1, .7, .7}, .5f, true}, {1.25f, Nose, {.2, 1, -.5}, {-.35, -.62, .7}, {.1, .7, .7}, .54f, true},
             {1.6f, Nose, {.3, 1.3, -1}, {-.35, -.62, .7}, {.1, .7, .7}, .5f, true}, {1.85f, Free, {28, 17, 8}, {.4, -.3, .8}, {-.5, .5, .5}, .4f}, {2.2f}},
            {},
            {{0, 0, 0, 0}, {.6f, -9, 3, 0}, {1.6f, -9, 2, 0}, {2.2f, 0, 0, 0}},
            {{0, 0, 0, 0}, {.6f, .45f, .5f, .15f}, {1.6f, .4f, .5f, .15f}, {2.2f, 0, 0, 0}}},
        };
        return All[FMath::Clamp(int32(Move) - 1, 0, int32(UE_ARRAY_COUNT(All)) - 1)];
    }

    /** Кривая через ключи без перелёта: рука у точки касания не проскакивает в лицо (монотонный сплайн Фритча — Карлсона). */
    template<int32 N, typename GetT, typename GetV>
    void Curve(int32 Num, float T, GetT&& At, GetV&& Value, double (&Out)[N])
    {
        int32 K = 0;
        while (K < Num - 1 && At(K + 1) <= T) ++K;
        double P[4][N];
        if (T <= At(0) || K >= Num - 1) { Value(K, Out); return; }
        for (int32 I = 0; I < 4; ++I) if (const int32 J = K - 1 + I; J >= 0 && J < Num) Value(J, P[I]);
        const double H = At(K + 1) - At(K), S = (T - At(K)) / H;
        for (int32 C = 0; C < N; ++C)
        {
            const double Now = (P[2][C] - P[1][C]) / H;
            auto Slope = [&](double A, double B, double Ha, double Hb)
            {
                if (A * B <= 0) return 0.;
                const double Wa = 2 * Hb + Ha, Wb = Hb + 2 * Ha;
                return (Wa + Wb) / (Wa / A + Wb / B);
            };
            const double M0 = K > 0 ? Slope((P[1][C] - P[0][C]) / (At(K) - At(K - 1)), Now, At(K) - At(K - 1), H) : 0;
            const double M1 = K + 2 < Num ? Slope(Now, (P[3][C] - P[2][C]) / (At(K + 2) - At(K + 1)), H, At(K + 2) - At(K + 1)) : 0;
            Out[C] = P[1][C] * (1 + 2 * S) * (1 - S) * (1 - S) + M0 * H * S * (1 - S) * (1 - S) + P[2][C] * S * S * (3 - 2 * S) + M1 * H * S * S * (S - 1);
        }
    }

    float Within(const FSpan& S, float T, float Edge) { return S.To > S.From ? FMath::SmoothStep(S.From, S.From + Edge, T) * (1 - FMath::SmoothStep(S.To - Edge, S.To, T)) : 0; }
}

// ---------------------------------------------------------------- Что выбрать

const FObolonFidgetOdds* UObolonIdle::Find(EObolonFidget Move) const
{
    const FName Name(FObolonFidget::NameOf(Move));
    return Odds.FindByPredicate([Name](const FObolonFidgetOdds& O) { return O.Move == Name; });
}

EObolonFidget UObolonIdle::Pick(const FMoment& Now, EObolonFidget Last, TFunctionRef<bool(EObolonFidget)> Can) const
{
    float Weight[int32(EObolonFidget::Count)] = {}, Sum = 0;
    for (int32 I = 1; I < int32(EObolonFidget::Count); ++I)
    {
        const EObolonFidget Move = EObolonFidget(I);
        const FObolonFidgetOdds* O = Find(Move);
        if (!O || Move == Last || !Can(Move)) continue;
        Sum += Weight[I] = FMath::Max(0.f, O->Weight * (Now.bCold ? O->Cold : 1) * (Now.bSweat ? O->Sweat : 1) * (Now.bDusty ? O->Dusty : 1) * (Now.bWindy ? O->Windy : 1));
    }
    float At = FMath::FRand() * Sum;
    for (int32 I = 1; I < int32(EObolonFidget::Count); ++I) if (Weight[I] > 0 && (At -= Weight[I]) <= 0) return EObolonFidget(I);
    return EObolonFidget::None;
}

// ---------------------------------------------------------------- Ход движения

const TCHAR* FObolonFidget::NameOf(EObolonFidget Move)
{
    static const TCHAR* Names[] = {TEXT("None"), TEXT("Chin"), TEXT("Warm"), TEXT("Face"), TEXT("Pockets"), TEXT("Dust"), TEXT("Hair"), TEXT("Nape"), TEXT("Knuckles"), TEXT("Nose")};
    static_assert(UE_ARRAY_COUNT(Names) == int32(EObolonFidget::Count));
    return Move < EObolonFidget::Count ? Names[int32(Move)] : Names[0];
}

EObolonFidget FObolonFidget::Find(const FString& Name)
{
    for (int32 I = 1; I < int32(EObolonFidget::Count); ++I) if (Name.Equals(NameOf(EObolonFidget(I)), ESearchCase::IgnoreCase) || Name == FString::FromInt(I)) return EObolonFidget(I);
    return EObolonFidget::None;
}

void FObolonFidget::Begin(EObolonFidget In, float Seconds)
{
    if (In == EObolonFidget::None || In >= EObolonFidget::Count) return;
    const FAct& M = MoveAt(In);
    Move = In;
    Time = Left = Extra = 0;
    Long = M.Long;
    for (TArray<FVector>& P : Pads) P.Reset();
    Looks.Reset();
    for (const FHeadKey& T : M.Head) Looks.Add({T.T, T.Pitch, T.Yaw, T.Roll});
    if (In != EObolonFidget::Pockets || Seconds <= Long) return;
    // Руки в карманах держит дольше: пока стоит, смотрит то в одну сторону, то в другую, то под ноги.
    Extra = Seconds - Long;
    Long = Seconds;
    Looks.SetNum(Looks.Num() - 2);
    float Side = Looks.Last().Yaw < 0 ? 1 : -1;
    for (float T = Looks.Last().T; ; Side = -Side)
    {
        const float Goes = FMath::FRandRange(.7f, 1.1f), Holds = FMath::FRandRange(.6f, 2.f);
        if (T + Goes + Holds > Long - 1) break;
        const bool bDown = FMath::FRand() < .25f;
        const float Yaw = bDown ? Side * 8 : Side * FMath::FRandRange(14.f, 38.f), Pitch = bDown ? -30 : FMath::FRandRange(-9.f, 4.f);
        Looks.Add({T += Goes, Pitch, Yaw, 0});
        Looks.Add({T += Holds, Pitch + 1, Yaw + Side * 2, 0});
    }
    Looks.Add({Long - .5f, 0, 0, 0});
    Looks.Add({Long, 0, 0, 0});
}

void FObolonFidget::Stop()
{
    if (!IsOn()) return;
    Move = EObolonFidget::None;
    Left = UObolonIdle::Get().Drop;
}

void FObolonFidget::Step(float Dt)
{
    if (!IsOn()) { Left = FMath::Max(0.f, Left - Dt); return; }
    Time += Dt;
    if (Time >= Long) { Move = EObolonFidget::None; Left = 0; } // в последнем ключе рука уже там, где её ждёт обычная поза
}

FVector FObolonFidget::Comb() const
{
    if (Move != EObolonFidget::Hair) return FVector::ZeroVector;
    // Рука ведёт от лба назад: сначала левая, потом правая.
    const float L = Within({.5f, 1.15f}, Time, .12f), R = Within({1.85f, 2.35f}, Time, .12f);
    return FVector(-.9, -.35, .25) * L + FVector(-.9, .35, .25) * R;
}

void FObolonFidget::Mimic(FObolonFaceNow& Face) const
{
    using namespace ObolonFace;
    const float Part = IsOn() ? 1 : FMath::SmoothStep(0.f, 1.f, Left / FMath::Max(.01f, UObolonIdle::Get().Drop));
    if (!IsShown()) return;
    auto Most = [&](EChannel C, float V) { Face.Weight[C] = FMath::Max(Face.Weight[C], V * Part); };
    Most(BlinkL, Now.Face[0]);
    Most(BlinkR, Now.Face[0]);
    Most(SquintL, Now.Face[1]);
    Most(SquintR, Now.Face[1]);
    Most(Pucker, Now.Face[2]);
}

void FObolonFidget::Pose(FObolonRiderPose& P, float Yaw, const FObolonRiderRig& Rig)
{
    if (!IsOn())
    {
        if (Left > 0) Put(P, Yaw, FMath::SmoothStep(0.f, 1.f, Left / FMath::Max(.01f, UObolonIdle::Get().Drop)));
        return;
    }
    const FAct& M = MoveAt(Move);
    // Время рук: лишние секунды в карманах они просто стоят на месте.
    const float T = Time < M.Long * .5f ? Time : FMath::Max(M.Long * .5f, Time - Extra);
    const float On = FMath::SmoothStep(0.f, .35f, Time) * (1 - FMath::SmoothStep(Long - .5f, Long, Time));
    Now = FNow();
    double H[3];
    Curve(Looks.Num(), Time, [&](int32 I) { return Looks[I].T; }, [&](int32 I, double (&V)[3]) { V[0] = Looks[I].Pitch; V[1] = Looks[I].Yaw; V[2] = Looks[I].Roll; }, H);
    Now.Head = FRotator(H[0], H[1], H[2]);
    Now.Look = On;
    Now.Curl = float(FMath::Max(0., -H[0])) * .12f;
    if (M.Face.Num())
    {
        double V[3];
        Curve(M.Face.Num(), T, [&](int32 I) { return M.Face[I].T; }, [&](int32 I, double (&X)[3]) { X[0] = M.Face[I].Blink; X[1] = M.Face[I].Squint; X[2] = M.Face[I].Pucker; }, V);
        for (int32 I = 0; I < 3; ++I) Now.Face[I] = float(V[I]);
    }

    // Голова и грудь этой позы: ладонь ложится туда, где лицо окажется сейчас, а не в прошлом кадре.
    FObolonRiderPose Body = P;
    Put(Body, Yaw, 1);
    FTransform Bones[FObolonRiderRig::Head + 1];
    for (int32 I = 0; I <= FObolonRiderRig::Head; ++I) Bones[I] = Rig.Ahead(Body, I);
    const FQuat Way = FRotator(0, Yaw, 0).Quaternion();
    for (int32 S = 0; S < 2; ++S)
    {
        const TArray<FHandKey>& Keys = S && !M.bBoth ? M.Right : M.Left;
        if (!Keys.Num() || T < Keys[0].T || T > Keys.Last().T) continue;
        const FVector Side(1, S ? 1 : -1, 1);
        if (!Pads[S].Num()) for (const FHandKey& K : Keys) Pads[S].Add(K.bTips ? Rig.GetPads(S, K.Grip) : FVector::ZeroVector);
        const FQuat Own = P.HandTurn(S).Quaternion();
        const float Grip = (S ? P.GripRight : P.GripLeft) < 0 ? P.Grip : S ? P.GripRight : P.GripLeft;
        double V[10];
        Curve(Keys.Num(), T, [&](int32 I) { return Keys[I].T; }, [&](int32 I, double (&X)[10])
        {
            const FHandKey& K = Keys[I];
            FVector At = P.Hand(S);
            FQuat Turn = Own;
            if (K.Spot != Rest)
            {
                const FSpot& Spot = SpotAt(K.Spot);
                const FTransform& B = Bones[Spot.Bone];
                Turn = FRotationMatrix::MakeFromXZ(B.TransformVectorNoScale(K.Fingers * Side), B.TransformVectorNoScale(K.Thumb * Side)).ToQuat();
                At = B.TransformPositionNoScale((Spot.At + K.At) * Side) - Turn.RotateVector(Pads[S][I]);
            }
            const FVector X_ = Turn.GetForwardVector(), Z_ = Turn.GetUpVector();
            for (int32 C = 0; C < 3; ++C) { X[C] = At[C]; X[3 + C] = X_[C]; X[6 + C] = Z_[C]; }
            X[9] = K.Spot == Rest ? Grip : K.Grip;
        }, V);
        // Ближайший ключ перед собой: через него рука опустится, если сейчас прервут.
        int32 First = INDEX_NONE, Last = INDEX_NONE;
        for (int32 I = 0; I < Keys.Num(); ++I) if (Keys[I].Spot == Free) { if (First == INDEX_NONE) First = I; Last = I; }
        if (First != INDEX_NONE && T > Keys[First].T && T < Keys[Last].T)
        {
            const FHandKey& K = Keys[T - Keys[First].T < Keys[Last].T - T ? First : Last];
            const FTransform& B = Bones[SpotAt(Free).Bone];
            Now.bMid[S] = true;
            Now.Mid[S] = Way.UnrotateVector(B.TransformPositionNoScale((SpotAt(Free).At + K.At) * Side) - P.Hips);
            Now.MidTurn[S] = Way.Inverse() * FRotationMatrix::MakeFromXZ(B.TransformVectorNoScale(K.Fingers * Side), B.TransformVectorNoScale(K.Thumb * Side)).ToQuat();
        }
        FVector At(V[0], V[1], V[2]);
        const FQuat Turn = FRotationMatrix::MakeFromXZ(FVector(V[3], V[4], V[5]), FVector(V[6], V[7], V[8])).ToQuat();
        if (const float Rub = Within(M.Rub, T, .2f); Rub > 0) At += Turn.GetForwardVector() * (2.6 * FMath::Sin(T * 15) * Rub * (S ? 1 : -1));
        if (const float Scratch = Within(M.Scratch, T, .1f); Scratch > 0) { At.Z += .9 * FMath::Sin(T * 17) * Scratch; V[9] += .05 * FMath::Sin(T * 17 + 1) * Scratch; }
        Now.Arm[S] = 1;
        Now.Hand[S] = Way.UnrotateVector(At - P.Hips);
        Now.Turn[S] = Way.Inverse() * Turn;
        Now.Grip[S] = float(V[9]);
        Now.Elbow[S] = M.Elbow * Side * (FMath::SmoothStep(Keys[0].T, Keys[0].T + .45f, T) * (1 - FMath::SmoothStep(Keys.Last().T - .5f, Keys.Last().T, T)));
    }
    Put(P, Yaw, 1);
}

void FObolonFidget::Put(FObolonRiderPose& P, float Yaw, float Part) const
{
    const FQuat Way = FRotator(0, Yaw, 0).Quaternion();
    // Голову движение забирает у взгляда: камерой можно крутить, она не дёрнется.
    const FQuat Ahead = FQuat::Slerp(P.Head.Quaternion(), FRotator(P.Head.Pitch * .3, Yaw, P.Body.Roll).Quaternion(), Now.Look * Part * .9f);
    P.Head = (Ahead * (Now.Head * Part).Quaternion()).Rotator();
    P.Curl += Now.Curl * Part;
    for (int32 S = 0; S < 2; ++S)
    {
        if (Now.Arm[S] <= 0) continue;
        FVector& At = S ? P.HandRight : P.HandLeft;
        FRotator& Turn = S ? P.HandTurnRight : P.HandTurnLeft;
        float& Grip = S ? P.GripRight : P.GripLeft;
        const FVector To = P.Hips + Way.RotateVector(Now.Hand[S]);
        const FQuat Own = Turn.Quaternion(), Goes = Way * Now.Turn[S];
        if (Now.bMid[S] && Part < 1)
        {
            // Опускается дугой через точку перед собой: кривая Безье и для места, и для поворота.
            const FVector Mid = P.Hips + Way.RotateVector(Now.Mid[S]);
            const FQuat Half = Way * Now.MidTurn[S];
            At = FMath::Lerp(FMath::Lerp(At, Mid, double(Part)), FMath::Lerp(Mid, To, double(Part)), double(Part));
            Turn = FQuat::Slerp(FQuat::Slerp(Own, Half, Part), FQuat::Slerp(Half, Goes, Part), Part).Rotator();
        }
        else
        {
            // Обратно рука идёт не сквозь грудь, а перед ней.
            const double Bow = Part * (1 - Part) * FMath::Min(60., FVector::Dist(At, To));
            At = FMath::Lerp(At, To, double(Part)) + Way.RotateVector(FVector(.8, S ? .5 : -.5, 0)) * Bow;
            Turn = FQuat::Slerp(Own, Goes, Part).Rotator();
        }
        Grip = FMath::Lerp(Grip < 0 ? P.Grip : Grip, Now.Grip[S], Part);
        (S ? P.ElbowRight : P.ElbowLeft) = FMath::Lerp(S ? P.ElbowRight : P.ElbowLeft, Way.RotateVector(Now.Elbow[S]), double(Part));
        P.Wrist = FMath::Max(P.Wrist, Part);
    }
}
