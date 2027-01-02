#include "ObolonRider.h"

/**
 * Перезарядка длинного оружия по точкам касания. Только математика, как у пистолетов в ObolonCarry.cpp.
 * Пока магазин, патроны или обойма у гнезда, ведёт предмет: он качается на переднем зацепе, выходит, встаёт — а кисть стоит на нём там, где держит.
 * Дальше ведёт кисть: предмет лежит в ней до подсумка. Поэтому у самого гнезда он не дрожит, а рука ни на кадр не проходит мимо.
 * Kar98k заряжает правая: рукоять затвора вверх, назад, обойма сверху, большой палец давит патроны, затвор вперёд. Оружие всё это время держит левая.
 */
namespace ObolonLoad
{
    using namespace ObolonRider;

    static float Ease(float A, float B, float V) { return FMath::SmoothStep(A, B, V); }
    static float Bump(float A, float B, float C, float D, float V) { return Ease(A, B, V) * (1 - Ease(C, D, V)); }
    static FQuat Frame(const FVector& Forward, const FVector& Up) { return FRotationMatrix::MakeFromXZ(Forward, Up).ToQuat(); }

    /** Кривая через ключи без остановок, в начале и в конце стоит. */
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

    /** Кисть в мире. bFlow — точка на пути: рука проходит её, не останавливаясь. */
    struct FStop { float At; FVector Place; FQuat Turn; float Grip; bool bFlow = false; };
    using FStops = TArray<FStop, TInlineAllocator<20>>;

    static FStop Along(const FStops& K, float T)
    {
        if (T <= K[0].At) return K[0];
        for (int32 I = 1; I < K.Num(); ++I)
        {
            if (T > K[I].At) continue;
            const FStop &A = K[I - 1], &B = K[I];
            const float H = FMath::Max(.001f, B.At - A.At), U = (T - A.At) / H;
            auto Pace = [&](int32 J) { return K[J].bFlow ? (K[J + 1].Place - K[J - 1].Place) / (K[J + 1].At - K[J - 1].At) * H : FVector::ZeroVector; };
            // Поворот идёт так же: у точки на пути не замирает.
            const float V = FMath::Clamp(FMath::CubicInterp(0.f, A.bFlow ? 1.f : 0.f, 1.f, B.bFlow ? 1.f : 0.f, U), 0.f, 1.f);
            return {T, FMath::CubicInterp(A.Place, Pace(I - 1), B.Place, Pace(I), U), FQuat::Slerp(A.Turn, B.Turn, V), FMath::Lerp(A.Grip, B.Grip, V)};
        }
        return K.Last();
    }

    // ---- Как стоит оружие, пока его заряжают: рукоять от правого плеча (вперёд, вправо, вверх), наклон оружия (тангаж, курс, крен), взгляд (тангаж, курс).
    struct FWork { FVector At, Tilt, Head; };
    static FWork WorkOf(EReload Style, float T)
    {
        // Взгляд: на гнездо, вперёд, пока рука в подсумке, снова на гнездо и опять вперёд.
        static const float E[] = {0, .1f, .26f, .38f, .48f, .58f, .7f, .82f, 1};
        static const FVector Look[] = {{0, 0, 0}, {-24, -12, 0}, {-26, -14, 0}, {-7, -4, 0}, {-8, -4, 0}, {-25, -13, 0}, {-22, -10, 0}, {-9, -3, 0}, {0, 0, 0}};
        const FVector Head = Curve(E, Look, T);
        switch (Style)
        {
        case EReload::Rear:
        {
            // Приклад под мышкой, ствол вверх: горловина магазина выходит из-под правой руки к левой.
            static const float A[] = {0, .14f, .22f, .29f, .43f, .55f, .64f, .68f, .78f, .84f, .866f, 1};
            static const FVector P[] = {{31, 0, -13}, {31, 0, -12}, {31, 0, -13}, {31, 0, -11}, {31, 1, -13}, {31, 0, -12}, {31, 0, -10}, {31, 0, -12}, {30, 0, -13}, {28.5, 0, -13}, {31, 0, -13}, {30, 0, -14}};
            static const FVector V[] = {{16, -15, -6}, {27, -16, -14}, {28, -17, -18}, {24, -16, -14}, {27, -14, -10}, {28, -17, -17}, {31, -17, -15}, {27, -16, -8}, {16, -15, 14}, {15, -15, 16}, {18, -14, 8}, {8, -12, -2}};
            return {Curve(A, P, T), Curve(A, V, T), Head};
        }
        case EReload::Break:
        {
            // Стволы упали, гильзы вылетели, оружие ждёт патроны казёнником вверх. Закрывает рывком снизу.
            static const float A[] = {0, .07f, .16f, .3f, .46f, .56f, .62f, .74f, .845f, .88f, 1};
            static const FVector P[] = {{26, -3, -18}, {26, -4, -17}, {27, -4, -20}, {26, -4, -21}, {26, -4, -20}, {26, -5, -19}, {26.5, -5, -20.5}, {26, -5, -20}, {26, -4, -17}, {26, -4, -19}, {26, -3, -18}};
            static const FVector V[] = {{2, -14, -4}, {6, -15, -10}, {-6, -16, -14}, {2, -15, -12}, {4, -15, -12}, {5, -17, -14}, {2, -17, -14}, {5, -16, -10}, {14, -15, -4}, {8, -14, -4}, {2, -14, -4}};
            return {Curve(A, P, T), Curve(A, V, T), Head};
        }
        case EReload::Clip:
        {
            // Приклад под мышкой, оружие лежит в левой чуть набок. Каждое движение затвора качает ствол, обойма давит вниз.
            static const float A[] = {0, .08f, .105f, .155f, .2f, .45f, .52f, .57f, .61f, .67f, .715f, .75f, .8f, 1};
            static const FVector P[] = {{24, 0, -17}, {24, 0, -16}, {24, 0, -15}, {23, 0, -16}, {24, 0, -17}, {24, 0, -16}, {24, 0, -16}, {24, 0, -17.5}, {24, 0, -16.5}, {24, 0, -16}, {25, 0, -16}, {24, 0, -17}, {24, 0, -16}, {24, 0, -17}};
            static const FVector V[] = {{4, -14, -8}, {8, -15, -16}, {9, -15, -20}, {12, -15, -16}, {9, -15, -14}, {10, -15, -14}, {10, -15, -14}, {6, -15, -13}, {10, -15, -14}, {9, -15, -14}, {6, -15, -14}, {8, -15, -11}, {8, -15, -12}, {4, -14, -8}};
            return {Curve(A, P, T), Curve(A, V, T), Head};
        }
        default:
        {
            // Магазин отщёлкнут носком вперёд, оружие без него легче и всплывает. К затвору — набок, окном вверх.
            static const float A[] = {0, .13f, .2f, .29f, .43f, .56f, .62f, .67f, .71f, .775f, .832f, .862f, 1};
            static const FVector P[] = {{25, 2, -15}, {25, 2, -14}, {25, 2, -15.5}, {25, 2, -13}, {25, 3, -15}, {24, 2, -14}, {24, 2, -14.5}, {24, 2, -12}, {24, 2, -14}, {25, 1, -14}, {23, 1, -14}, {25.5, 1, -14}, {25, 2, -15}};
            static const FVector V[] = {{6, -15, -6}, {15, -16, -16}, {12, -17, -22}, {18, -16, -18}, {20, -13, -12}, {17, -17, -20}, {15, -17, -23}, {21, -17, -20}, {15, -17, -24}, {8, -18, -42}, {9, -18, -45}, {5, -17, -38}, {6, -15, -6}};
            return {Curve(A, P, T), Curve(A, V, T), Head};
        }
        }
    }

    /** Когда предмет у гнезда и рука стоит на нём: вынимает от Pull до Drop, вставляет от Bring до Leave. Take — новый в руке. */
    struct FTimes { float Pull, Drop, Take, Bring, Seat, Leave; };
    static FTimes TimesOf(EReload Style)
    {
        switch (Style)
        {
        case EReload::Rear: return {.155f, .29f, .435f, .545f, .64f, .67f};
        case EReload::Break: return {0, 0, .39f, .53f, .625f, .655f};
        case EReload::Clip: return {0, 0, .305f, .45f, .5f, .62f};
        default: return {.155f, .3f, .445f, .545f, .67f, .7f};
        }
    }

    /** Предмет у гнезда в осях оружия. */
    static FTransform Thing(const FCarry& C, float T)
    {
        float Rock = 0;
        FVector Off = FVector::ZeroVector;
        switch (C.Style)
        {
        case EReload::Rear:
            // Прямо вниз и прямо вверх, у края горловины рука на миг замедляется: нащупала.
            Rock = 7 * (Ease(.2f, .29f, T) * (T < .4f) + (1 - Ease(.55f, .6f, T)) * (T > .4f));
            Off = T < .4f ? FVector(-1.5, 0, -10) * Ease(.185f, .29f, T) : FVector(-1.2, 0, -6.4) * (1 - Ease(.545f, .597f, T)) + FVector(0, 0, -2.6) * (1 - Ease(.603f, .64f, T));
            break;
        case EReload::Break:
            Off = FVector(-6, 0, 0) * (1 - Ease(.53f, .578f, T)) + FVector(-3.4, 0, 0) * (1 - Ease(.585f, .625f, T));
            break;
        case EReload::Clip:
            Off = FVector(0, 0, 7) * (1 - Ease(.45f, .5f, T)) - FVector(0, 0, 5.4) * Ease(.53f, .605f, T);
            break;
        default:
            // Носок держится за передний зацеп: сначала качнулся, потом вышел. Обратно — носок в окно и на себя до щелчка.
            Rock = 32 * (Ease(.175f, .24f, T) * (T < .4f) + (1 - Ease(.625f, .67f, T)) * (T > .4f));
            Off = T < .4f ? FVector(4, 0, -9) * Ease(.225f, .3f, T) : FVector(2.5, 0, -7) * (1 - Ease(.545f, .622f, T));
        }
        const FVector Toe(4.2, 0, .8);
        return FTransform(-Toe) * FTransform(FRotator(Rock, 0, 0)) * FTransform(Toe + Off) * C.Well;
    }

    /** Ход затвора за перезарядку. У Kar98k первая часть — рукоять вверх, остальное — назад. */
    static float OpenAt(EReload Style, float T)
    {
        if (T <= 0) return 0;
        switch (Style)
        {
        case EReload::Break: return Ease(.07f, .16f, T) * (1 - FMath::Square(Ease(.735f, .845f, T)));
        case EReload::Clip: return LiftPart * (Ease(.07f, .105f, T) - Ease(.715f, .75f, T)) + (1 - LiftPart) * (Ease(.105f, .155f, T) - Ease(.67f, .715f, T));
        default: return Bump(.765f, .83f, .847f, .864f, T);
        }
    }
    static float BoltAt(float T) { return LiftPart * (Ease(.2f, .31f, T) - Ease(.67f, .78f, T)) + (1 - LiftPart) * (Ease(.31f, .47f, T) - Ease(.52f, .67f, T)); }

    /** Рукоять затвора при таком ходе, в осях оружия. */
    static FVector KnobAt(const FCarry& C, float Open)
    {
        return Open < LiftPart ? FMath::Lerp(C.Knob[0], C.Knob[1], double(Open / LiftPart)) : FMath::Lerp(C.Knob[1], C.Knob[2], double((Open - LiftPart) / (1 - LiftPart)));
    }
    /** Левая ладонь под стволами: у обреза они падают вместе с ней. */
    static FTransform ForeAt(const FCarry& C, const FVector& Fore, float Open)
    {
        const FQuat Q = C.Style == EReload::Break ? FQuat::Slerp(FQuat::Identity, C.Swing.Quaternion(), Open) : FQuat::Identity;
        return FTransform(Q * Frame(FVector(.5, .78, .28), FVector(.84, -.5, -.1)), C.Hinge + Q.RotateVector(Fore - C.Hinge));
    }
    /** Правая на рукояти затвора: шар в ладони, она смотрит назад и влево. */
    static FQuat KnobTurn() { return Frame(FVector(.55, -.75, .3), FVector(.4, .2, .9)); }
}

float ObolonRider::LoadWork(const FCarry& C) { return C.ReloadAt <= 0 ? 0 : ObolonLoad::Ease(0, .12f, C.ReloadAt) * (1 - ObolonLoad::Ease(.87f, 1, C.ReloadAt)); }

// Из любого положения оружие приходит в одно рабочее: приклад у бока, гнездо — перед левой рукой.
void ObolonRider::LoadPose(FObolonRiderPose& P, const FCarry& C, const FVector& Shoulder, const FQuat& Way, float Up, FVector& Grip, FQuat& Turn)
{
    using namespace ObolonLoad;
    const float W = LoadWork(C);
    if (W <= 0) return;
    const FWork Now = WorkOf(C.Style, C.ReloadAt);
    Grip = FMath::Lerp(Grip, Shoulder + Way.RotateVector(Now.At + C.Sway * .6 + C.LowOffset * .3), double(W));
    Turn = FQuat::Slerp(Turn, Way * FRotator(Up * .2f, 0, 0).Quaternion() * FRotator(Now.Tilt.X, Now.Tilt.Y, Now.Tilt.Z).Quaternion(), W);
    P.Head = FQuat::Slerp(P.Head.Quaternion(), Way * FRotator(Now.Head.X + Up * .4f, Now.Head.Y, 0).Quaternion(), .85f * W).Rotator();
}

void ObolonRider::LoadLong(FObolonRiderPose& P, FHeld& H, const FCarry& C, const FVector& Left, const FVector& Right, const FQuat& Way, const FVector& Fore)
{
    using namespace ObolonLoad;
    const FTransform& Gun = H.Gun;
    const float T = C.ReloadAt, Bolt = C.Bolt;
    H.Open = T > 0 ? OpenAt(C.Style, T) : BoltAt(Bolt);
    auto OnGun = [&Gun](const FVector& At) { return Gun.TransformPositionNoScale(At); };
    const FQuat G = Gun.GetRotation();
    const FQuat Knob = G * KnobTurn(), Fist = G * GripTurn();

    if (T <= 0)
    {
        // Затвор после выстрела, правой рукой.
        const FVector Out = G.RotateVector(FVector(-3, 5, 1));
        const FStops K = {{0, OnGun(FVector::ZeroVector), Fist, .82f}, {.19f, OnGun(C.Knob[0]), Knob, .6f}, {.31f, OnGun(C.Knob[1]), Knob, .66f}, {.47f, OnGun(C.Knob[2]), Knob, .66f}, {.52f, OnGun(C.Knob[2]), Knob, .66f},
            {.67f, OnGun(C.Knob[1]), Knob, .6f}, {.78f, OnGun(C.Knob[0]), Knob, .55f}, {.87f, OnGun(C.Knob[0] * .5) + Out, FQuat::Slerp(Knob, Fist, .6f), .35f, true}, {1, OnGun(FVector::ZeroVector), Fist, .82f}};
        FStop R = Along(K, Bolt);
        if (Bolt > .19f && Bolt < .78f) R.Place = OnGun(KnobAt(C, H.Open));
        H.HandOff = Bump(0, .12f, .9f, 1, Bolt);
        P.HandRight = R.Place;
        P.HandTurnRight = R.Turn.Rotator();
        P.GripRight = R.Grip;
        return;
    }

    const FTimes At = TimesOf(C.Style);
    const bool bRight = C.Style == EReload::Clip;
    const FQuat Ahead = Way * Frame(FVector(.86, .32, -.2), FVector(.2, .1, 1)), AheadR = Way * Frame(FVector(.86, -.32, -.2), FVector(.2, -.1, 1));
    const FVector Pouch = Left + Way.RotateVector(FVector(13, -2, -45)), PouchR = Right + Way.RotateVector(FVector(11, 5, -45));
    const FQuat Dips = Way * Frame(FVector(.25, .1, -.95), FVector(.85, .4, .2)), DipsR = Way * Frame(FVector(.25, -.1, -.95), FVector(.85, -.4, .2));

    // Где кисть на предмете, в его осях: магазин — в кулаке, патроны — в щепоти, обойма — под большим пальцем.
    FTransform Grab;
    switch (C.Style)
    {
    case EReload::Rear: Grab = FTransform(Frame(FVector(.3, .94, .1), FVector(.05, -.05, 1)), FVector(.7, -.6, FMath::Clamp(C.MagazineLow * .55, -9., -6.))); break;
    case EReload::Break: { const FQuat Q = Frame(FVector(.8, .5, -.3), FVector(-.25, .7, .66)); Grab = FTransform(Q, FVector(-1.4, -.7, 0) - Q.RotateVector(FVector(2.35, 2.95, 3.25))); break; }
    case EReload::Clip: Grab = FTransform(Frame(FVector(.9, -.1, -.35), FVector(.3, -.45, .85)), FVector(-3.5, 6.2, 3.6)); break; // пальцы вдоль коробки справа, большой сверху
    default: Grab = FTransform(Frame(FVector(.88, .42, .2), FVector(-.22, 0, .97)), FVector(1, -.3, FMath::Clamp(C.MagazineLow * .5, -9.5, -6.)));
    }
    auto OnItem = [&](float When)
    {
        FTransform On = Grab;
        if (C.Style == EReload::Break) On.AddToTranslation(FVector(-2.2 * Ease(.56f, .62f, When), -3.4 * Ease(.6f, .635f, When), 0)); // патроны уходят в стволы, пальцы — нет
        return On * Thing(C, When) * Gun;
    };
    auto Key = [](float When, const FTransform& X, float Hold, bool bFlow = false) { return FStop{When, X.GetLocation(), X.GetRotation(), Hold, bFlow}; };
    auto Rests = [&](float When, float Hold) { return Key(When, ForeAt(C, Fore, OpenAt(C.Style, When)) * Gun, Hold); };

    FStops K;
    if (!bRight)
    {
        K.Add(Rests(0, .82f));
        if (C.Style == EReload::Break)
        {
            // Ладонь ведёт стволы вниз, уходит за патронами, вставляет оба разом, подхватывает стволы снизу и захлопывает.
            K.Append({Rests(.06f, .8f), Rests(.17f, .6f), {.25f, Left + Way.RotateVector(FVector(24, 0, -30)), Ahead, .35f, true}, {.345f, Pouch, Dips, .35f}, {.39f, Pouch, Dips, .56f}, {.46f, Left + Way.RotateVector(FVector(24, 6, -26)), Ahead, .56f, true},
                Key(At.Bring, OnItem(At.Bring), .56f), Key(At.Leave, OnItem(At.Leave), .4f), Rests(.735f, .55f), Rests(.85f, .8f), Rests(1, .82f)});
        }
        else
        {
            const bool bRear = C.Style == EReload::Rear;
            // «Вулкан»: магазин за рукоятью, рука идёт к нему понизу, мимо правой.
            if (bRear) K.Add({.075f, OnGun(FVector(1, -11, -14)), G * Frame(FVector(.55, .8, .1), FVector(.3, -.2, .93)), .4f, true});
            K.Append({Key(.13f, OnItem(0), .4f), Key(At.Pull, OnItem(At.Pull), .7f), Key(At.Drop, OnItem(At.Drop), .5f), {At.Drop + .055f, Left + Way.RotateVector(bRear ? FVector(20, -7, -30) : FVector(24, -5, -34)), Ahead, .28f, true},
                {.415f, Pouch, Dips, .32f}, {At.Take, Pouch, Dips, .68f}, {.497f, Left + Way.RotateVector(bRear ? FVector(20, -4, -29) : FVector(26, -1, -35)), Ahead, .68f, true}, Key(At.Bring, OnItem(At.Bring), .68f), Key(At.Leave, OnItem(At.Leave), .5f)});
            // Рукоять справа — через крышку сверху, пальцы свешиваются на неё; слева — крюком спереди.
            const bool bOver = C.Knob[0].Y > 0;
            const FQuat Hook = G * (bOver ? Frame(FVector(.12, .8, -.58), FVector(-1, .1, 0)) : Frame(FVector(.1, .72, .68), FVector(-.25, -.66, .7)));
            const FVector Off = bOver ? FVector(.6, -5.8, 6) : FVector(1.8, -3.6, -3.2), Before = bOver ? FVector(1, -16, 8) : FVector(2, -10, -7);
            K.Append({{.732f, OnGun(C.Knob[0] + Before), FQuat::Slerp(K.Last().Turn, Hook, .6f), .35f, true}, {.765f, OnGun(C.Knob[0] + Off), Hook, .5f}, {.83f, OnGun(C.Knob[2] + Off), Hook, .56f},
                {.86f, OnGun(C.Knob[2] + Off + (bOver ? FVector(-2, -1.5, 2.5) : FVector(-2.5, -3, 0))), Hook, .34f, true}, {.91f, OnGun(FMath::Lerp(C.Knob[2] + Off, Fore, .5) + (bOver ? FVector(1, -14, 1) : FVector(0, -12, -3))), FQuat::Slerp(Hook, P.HandTurnLeft.Quaternion(), .5f), .35f, true},
                {.955f, OnGun(Fore + FVector(-1, -7, -8)), FQuat::Slerp(Hook, P.HandTurnLeft.Quaternion(), .92f), .35f, true}, Rests(1, .82f)}); // под цевьё — снизу, раскрытой ладонью
        }
    }
    else
    {
        const FVector Out = G.RotateVector(FVector(-2, 6, 2));
        K = {{0, OnGun(FVector::ZeroVector), Fist, .82f}, {.055f, OnGun(C.Knob[0]), Knob, .4f}, {.07f, OnGun(C.Knob[0]), Knob, .64f}, {.105f, OnGun(C.Knob[1]), Knob, .66f}, {.155f, OnGun(C.Knob[2]), Knob, .66f},
            {.2f, OnGun(C.Knob[2]) + Out + Way.RotateVector(FVector(0, 2, -14)), AheadR, .35f, true}, {.275f, PouchR, DipsR, .35f}, {.305f, PouchR, DipsR, .58f}, {.38f, Right + Way.RotateVector(FVector(23, 11, -23)), AheadR, .58f, true},
            Key(At.Bring, OnItem(At.Bring), .58f), Key(At.Leave, OnItem(At.Leave), .5f), {.64f, OnGun(C.Knob[2]) + G.RotateVector(FVector(1, 5, 2)), FQuat::Slerp(OnItem(At.Leave).GetRotation(), Knob, .5f), .35f, true}, {.655f, OnGun(C.Knob[2]), Knob, .5f}, {.67f, OnGun(C.Knob[2]), Knob, .64f}, {.715f, OnGun(C.Knob[1]), Knob, .6f}, {.75f, OnGun(C.Knob[0]), Knob, .55f},
            {.8f, OnGun(C.Knob[0] * .5) + Out, FQuat::Slerp(Knob, Fist, .6f), .35f, true}, {.86f, OnGun(FVector::ZeroVector), Fist, .7f}, {1, OnGun(FVector::ZeroVector), Fist, .82f}};
        H.HandOff = Bump(0, .04f, .83f, .87f, T);
    }
    FStop Now = Along(K, T);

    // У гнезда кисть стоит на предмете, на затворе — на его рукояти, под стволами — на них: точно в каждом кадре, а не между ключами.
    const bool bPulls = T >= At.Pull && T < At.Drop, bBrings = T >= At.Bring && T < At.Leave;
    if (bPulls || bBrings) { const FTransform X = OnItem(T); Now.Place = X.GetLocation(); Now.Turn = X.GetRotation(); }
    if (bRight && ((T > .055f && T < .155f) || (T > .655f && T < .75f))) Now.Place = OnGun(KnobAt(C, H.Open));
    if (C.Style == EReload::Break && (T < .17f || T > .735f)) { const FTransform X = ForeAt(C, Fore, H.Open) * Gun; Now.Place = X.GetLocation(); Now.Turn = X.GetRotation(); }

    H.bRight = bRight;
    H.bItem = (T > At.Pull && T < At.Drop) || (T > At.Take && T < At.Seat + (bRight ? .11f : 0));
    H.bFixed = true;
    H.Item = Thing(C, T);
    H.Grab = Grab;
    H.Loose = 1 - Ease(At.Bring - .03f, At.Bring, T) * (T > At.Take) - (T < At.Drop);
    const FLoadCues Cues = CuesOf(C.Style, C.Hold);
    H.bMagazineGone = bRight ? T < At.Take || T > .61f : T > Cues.Spill && T < At.Take;
    H.bSpent = bRight && T > .53f && T < Cues.Spill;

    // Руки не длиннее, чем есть.
    const FVector From = bRight ? Right : Left;
    if (const FVector Out = Now.Place - From; Out.SizeSquared() > 57 * 57) Now.Place = From + Out.GetSafeNormal() * 57;
    (bRight ? P.HandRight : P.HandLeft) = Now.Place;
    (bRight ? P.HandTurnRight : P.HandTurnLeft) = Now.Turn.Rotator();
    (bRight ? P.GripRight : P.GripLeft) = Now.Grip;
    (bRight ? P.GripLeft : P.GripRight) = .82f;
    P.Wrist = FMath::Max(P.Wrist, LoadWork(C));
    // Патроны двустволки — в щепоти, пока не сели в стволы.
    if (C.Style == EReload::Break) P.Pinch = Bump(.355f, At.Take, At.Seat, At.Leave, T);
}

ObolonRider::FLoadCues ObolonRider::LongCues(EReload Style)
{
    switch (Style)
    {
    case EReload::Rear: return {.02f, .185f, .6f, .765f, .29f};
    case EReload::Break: return {.05f, .15f, .54f, .8f, .165f};
    case EReload::Clip: return {.07f, .42f, .53f, .665f, .7f};
    case EReload::Cylinder: return {.02f, .22f, .62f, .86f, 0};
    default: return {.02f, .175f, .63f, .765f, .3f};
    }
}

// ---------------------------------------------------------------- Без дела

// 1 — приоткрыл затвор и заглянул в патронник, 2 — повернул оружие боком и осмотрел, 3 — перехватил и размял левую руку.
void ObolonRider::IdleLong(FObolonRiderPose& P, FHeld& H, const FCarry& C, const FVector& Left, const FVector& Right, const FQuat& Way, const FVector& Fore)
{
    using namespace ObolonLoad;
    const float T = C.Time, All = TrickSeconds(C.Trick), W = Bump(0, .42f, All - .5f, All, T);
    if (C.Trick < 1 || W <= 0) return;
    const FWork Work = WorkOf(C.Style, 0);
    FVector At = Work.At, Tilt = Work.Tilt, Head(-16, -8, 0);
    if (C.Trick == 1) { At += FVector(-1, 0, 2); Tilt = FVector(14, -18, C.Knob[0].Y > 0 ? -34 : 12); Head = FVector(-27, -10, 0); }
    else if (C.Trick == 2)
    {
        // Сначала один бок, потом другой.
        const float Roll = FMath::Lerp(-46.f, 34.f, Ease(All * .45f, All * .65f, T));
        At += FVector(3, -3, 5);
        Tilt = FVector(30, -34, Roll);
        Head = FVector(-22, -10, 0);
    }
    else { At += FVector(-4, 1, 1); Tilt = FVector(48, -10, -4); Head = FVector(-20, -22, 0); }
    H.Gun = FTransform(FQuat::Slerp(H.Gun.GetRotation(), Way * FRotator(Tilt.X, Tilt.Y, Tilt.Z).Quaternion(), W), FMath::Lerp(H.Gun.GetLocation(), Right + Way.RotateVector(At), double(W)));
    P.HandRight = H.Gun.GetLocation();
    P.HandTurnRight = (H.Gun.GetRotation() * GripTurn()).Rotator();
    P.Head = FQuat::Slerp(P.Head.Quaternion(), Way * FRotator(Head.X, Head.Y, 0).Quaternion(), .8f * W).Rotator();
    const FTransform Rest = ForeAt(C, Fore, 0) * H.Gun;
    FTransform Hand = Rest;
    float Grip = .82f;
    if (C.Trick == 1)
    {
        const float Look = Bump(.62f, .84f, 1.36f, 1.52f, T);
        if (C.Style == EReload::Break) { H.Open = .62f * Look; Hand = ForeAt(C, Fore, H.Open) * H.Gun; }
        else if (C.Style == EReload::Clip)
        {
            // Затвор — правой, оружие держит левая.
            H.Open = LiftPart * Bump(.5f, .68f, 1.42f, 1.58f, T) + (1 - LiftPart) * .5f * Bump(.68f, .9f, 1.2f, 1.42f, T);
            const float On = Bump(.2f, .48f, 1.6f, 1.86f, T);
            P.HandRight = FMath::Lerp(P.HandRight, H.Gun.TransformPositionNoScale(KnobAt(C, H.Open)), double(On));
            P.HandTurnRight = FQuat::Slerp(P.HandTurnRight.Quaternion(), H.Gun.GetRotation() * KnobTurn(), On).Rotator();
            P.GripRight = FMath::Lerp(.82f, .62f, On);
            H.HandOff = Bump(.12f, .24f, 1.82f, 1.94f, T);
        }
        else
        {
            H.Open = .42f * Look;
            const bool bOver = C.Knob[0].Y > 0;
            const FQuat Hook = H.Gun.GetRotation() * (bOver ? Frame(FVector(.12, .8, -.58), FVector(-1, .1, 0)) : Frame(FVector(.1, .72, .68), FVector(-.25, -.66, .7)));
            const float On = Bump(.12f, .58f, 1.54f, 1.96f, T);
            const FVector There = H.Gun.TransformPositionNoScale(FMath::Lerp(C.Knob[0], C.Knob[2], double(H.Open)) + (bOver ? FVector(.6, -5.8, 6) : FVector(1.8, -3.6, -3.2)));
            // Мимо оружия, а не сквозь него.
            Hand = FTransform(FQuat::Slerp(Rest.GetRotation(), Hook, On), FMath::Lerp(Rest.GetLocation(), There, double(On)) + H.Gun.GetRotation().RotateVector(FVector(0, bOver ? -11 : -12, bOver ? 7 : -5)) * (4 * On * (1 - On)));
            Grip = FMath::Lerp(.82f, .52f, On);
        }
    }
    else if (C.Trick == 3)
    {
        const float On = Bump(.3f, .75f, 1.75f, 2.2f, T);
        const FVector Air = Left + Way.RotateVector(FVector(30, 7, -14 + 1.5 * FMath::Sin(T * 5)));
        Hand = FTransform(FQuat::Slerp(Rest.GetRotation(), Way * Frame(FVector(.55, .5, .55), FVector(-.5, -.2, .8)), On), FMath::Lerp(Rest.GetLocation(), Air, double(On)));
        Grip = FMath::Lerp(.82f, .42f - .38f * FMath::Cos((T - .75f) * 9.4f), On); // сжал и разжал
    }
    P.HandLeft = Hand.GetLocation();
    P.HandTurnLeft = Hand.Rotator();
    P.GripLeft = Grip;
    if (P.GripRight < 0) P.GripRight = .82f;
    P.Wrist = FMath::Max(P.Wrist, W);
}
