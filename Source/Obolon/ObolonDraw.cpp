#include "ObolonRider.h"

/**
 * Достаёт и убирает оружие. Рука доходит до оружия, пока оно висит на месте, снимает его и ведёт до рабочего положения; само оно не едет ни кадра.
 * Правое за спиной снимает правая рука: выводит вверх и вокруг плеча, левая подхватывает цевьё. Левое — левая рука за цевьё, рукоять перехватывает правая.
 * Обрез — с поясницы, пистолет и нож — вверх из кобуры и ножен. Убирают другим путём, а не тем же назад.
 */
namespace ObolonDraw
{
    using namespace ObolonRider;
    static float Ease(float A, float B, float V) { return FMath::SmoothStep(A, B, V); }
    static float Bump(float A, float B, float C, float D, float V) { return Ease(A, B, V) * (1 - Ease(C, D, V)); }
    static FQuat Frame(const FVector& Forward, const FVector& Up) { return FRotationMatrix::MakeFromXZ(Forward, Up).ToQuat(); }
    /** Ключ пути: где рукоять и как повёрнуто оружие, в осях груди от середины плеч; с какого по какой момент к нему идут. */
    struct FStep { FVector At; FQuat Turn; float From, To; };
    static FTransform Along(const FTransform& Start, TConstArrayView<FStep> Steps, float T)
    {
        // Следующий ключ начинается раньше, чем кончился прежний: углов у пути нет.
        FVector At = Start.GetLocation();
        FQuat Turn = Start.GetRotation();
        for (const FStep& S : Steps)
        {
            const float W = Ease(S.From, S.To, T);
            At = FMath::Lerp(At, S.At, double(W));
            Turn = FQuat::Slerp(Turn, S.Turn, W);
        }
        return FTransform(Turn, At);
    }
    /** Рука от того, чем была занята, к оружию. Side — на сколько путь обходит бедро и рёбра. */
    static void Hand(FObolonRiderPose& P, int32 S, const FVector& Point, const FQuat& Turn, const FVector& Side, float W)
    {
        P.Hand(S) = FMath::Lerp(P.Hand(S), Point, double(W)) + Side * (4 * W * (1 - W));
        P.HandTurn(S) = FQuat::Slerp(P.HandTurn(S).Quaternion(), Turn, W).Rotator();
    }
}

void ObolonRider::FromBack(FObolonRiderPose& P, FHeld& H, const FCarry& C, const FVector& Fore, const FObolonRiderPose& Free)
{
    using namespace ObolonDraw;
    const float T = C.bStows ? C.Away : 1 - C.Away;
    // Плечи помогают руке: разворачиваются к оружию и возвращаются с ним.
    const FQuat Chest = P.Body.Quaternion();
    const FTransform Body(Chest, P.Hips + Chest.RotateVector(FVector(-P.Curl * .35, 0, 45)));
    const FTransform Hangs = C.Place.GetRelativeTransform(Body), Held = H.Gun.GetRelativeTransform(Body);
    const FVector Home = Hangs.GetLocation();
    const bool bLeft = C.bLeft; // по креплению: по самому месту сторона менялась бы, когда на бегу поворачивается таз
    const double S = bLeft ? -1 : 1;
    // Стволом вниз, прицелом вперёд; вниз и вперёд; за спиной — с прикладом над плечом.
    const FQuat Plumb = FRotator(-84, 0, 0).Quaternion(), Swing = FRotator(bLeft ? -66 : -58, bLeft ? -4 : -10, 0).Quaternion(), Leans = Frame(FVector(-.25, bLeft ? .12 : -.12, -.95), FVector(.6, -S * .75, 0));
    FTransform Gun;
    float On, Off = 0; // ведущая рука на оружии; вторая
    if (!C.bStows)
    {
        On = Ease(0, .27f, T);
        if (!bLeft)
        {
            // Рукоять опускается к бедру: стволом вниз оружие держит только рука с предплечьем вниз.
            const FStep Steps[] = {{FVector(Home.X - 2, FMath::Max(Home.Y + 12, 25.), Home.Z + 1), FQuat::Slerp(Hangs.GetRotation(), Plumb, .4f), .28f, .47f}, {FVector(-8, 34, -34), Plumb, .36f, .62f},
                {FVector(15, 33, -31), Swing, .52f, .8f}, {Held.GetLocation(), Held.GetRotation(), .68f, 1}};
            Gun = Along(Hangs, Steps, T);
        }
        else
        {
            const FStep Steps[] = {{FVector(Home.X + 1, FMath::Min(Home.Y - 11, -34.), Home.Z + 5), FQuat::Slerp(Hangs.GetRotation(), Plumb, .4f), .28f, .46f}, {FVector(7, -38, -22), Plumb, .36f, .62f},
                {FVector(29, 6, -31), Swing, .5f, .78f}, {Held.GetLocation(), Held.GetRotation(), .7f, 1}}; // приклад — перед грудью, а не сквозь неё
            Gun = Along(Hangs, Steps, T);
        }
        Off = bLeft ? Ease(.5f, .76f, T) : Ease(.64f, .88f, T);
    }
    else
    {
        On = 1;
        if (!bLeft)
        {
            const FStep Steps[] = {{FVector(16, 34, -31), Swing, 0, .38f}, {FVector(-7, 35, -34), Plumb, .2f, .52f}, {Home + FVector(-6, 9, 3), FQuat::Slerp(Leans, Hangs.GetRotation(), .5f), .38f, .72f}, {Home, Hangs.GetRotation(), .62f, .92f}};
            Gun = Along(Held, Steps, T);
        }
        else
        {
            const FStep Steps[] = {{FVector(29.3, 6.5, -31.8), Swing, 0, .36f}, {FVector(9, -37, -27), Plumb, .22f, .55f}, {Home + FVector(-3, -9, 8), FQuat::Slerp(Leans, Hangs.GetRotation(), .5f), .4f, .74f}, {Home, Hangs.GetRotation(), .64f, .92f}};
            Gun = Along(Held, Steps, T);
        }
        Off = 1 - (bLeft ? Ease(.12f, .4f, T) : Ease(.06f, .34f, T));
    }
    H.Gun = Gun * Body;
    H.bPath = true;
    const FQuat Turn = H.Gun.GetRotation(), Right = Turn * GripTurn(), Left = Turn * Frame(FVector(.5, .78, .28), FVector(.84, -.5, -.1));
    const FVector Grip = H.Gun.GetLocation(), Under = H.Gun.TransformPositionNoScale(Fore);
    // Близко к месту — за спиной или у бедра: рука держит оружие, как ей удобно, а не как в стойке.
    const float Behind = C.bStows ? Ease(.32f, .56f, T) : 1 - Ease(.42f, .7f, T);
    P.HandLeft = Free.HandLeft;
    P.HandTurnLeft = Free.HandTurnLeft;
    P.HandRight = Free.HandRight;
    P.HandTurnRight = Free.HandTurnRight;
    P.Wrist = 1;
    if (!bLeft)
    {
        Hand(P, 1, Grip, Right, Chest.RotateVector(FVector(-5, 13, -4)), On);
        P.Loose = FMath::Max(P.Loose, Behind);
        P.ElbowRight = Chest.RotateVector(FVector(-.62, .74, .1)) * (Behind * .9f * On);
        if (C.bClimbs) Hand(P, 0, EdgeWait(P, FRotator(0, C.Yaw, 0).Quaternion()), P.HandTurnLeft.Quaternion(), FVector::ZeroVector, 1 - Off);
        else Hand(P, 0, Under, Left, Chest.RotateVector(FVector(8, -4, 0)), Off);
    }
    else
    {
        const FQuat Back = Chest * Frame(FVector(-.25, .8, -.55), FVector(.35, .45, .8));
        Hand(P, 0, Under, FQuat::Slerp(Left, Back, Behind), Chest.RotateVector(FVector(-3, -13, 2)), On);
        P.ElbowLeft = Chest.RotateVector(FVector(-.8, -.55, .1)) * (Behind * .9f * On);
        Hand(P, 1, Grip, Right, Chest.RotateVector(FVector(8, 5, 0)), Off);
    }
    P.GripLeft = FMath::Lerp(.3f, .82f, bLeft ? Ease(.8f, 1, On) : Ease(.8f, 1, Off));
    P.GripRight = FMath::Lerp(.3f, .82f, bLeft ? Ease(.8f, 1, Off) : Ease(.8f, 1, On));
}

void ObolonRider::FromCase(FObolonRiderPose& P, FHeld& H, const FCarry& C, const FVector& Fore, const FObolonRiderPose& Free)
{
    using namespace ObolonDraw;
    const float T = C.bStows ? C.Away : 1 - C.Away;
    const FTransform Held = H.Gun;
    const FQuat Turn = C.Place.GetRotation(), Way = FRotator(0, C.Yaw, 0).Quaternion();
    // Вдоль ствола вверх, пока он не вышел из кожи, потом к груди. Обратно — тем же порядком: сначала дуло над горловиной.
    const FVector Home = C.Place.GetLocation(), Over = Home - C.Place.GetUnitAxis(EAxis::X) * 34, Chest = P.Hips + Way.RotateVector(FVector(26, 17, 27));
    const FQuat Half = FQuat::Slerp(Turn, Held.GetRotation(), .5f);
    float On = 1, Off;
    if (!C.bStows)
    {
        const FStep Steps[] = {{Over, Turn, .2f, .52f}, {Chest, Half, .46f, .76f}, {Held.GetLocation(), Held.GetRotation(), .64f, 1}};
        H.Gun = Along(C.Place, Steps, T);
        On = Ease(0, .24f, T);
        Off = Ease(.56f, .84f, T);
    }
    else
    {
        const FStep Steps[] = {{Chest, Half, 0, .36f}, {Over, Turn, .2f, .56f}, {Home, Turn, .52f, .9f}};
        H.Gun = Along(Held, Steps, T);
        Off = 1 - Ease(.14f, .42f, T);
    }
    H.bPath = true;
    const FQuat Now = H.Gun.GetRotation();
    P.HandLeft = Free.HandLeft;
    P.HandTurnLeft = Free.HandTurnLeft;
    P.HandRight = Free.HandRight;
    P.HandTurnRight = Free.HandTurnRight;
    Hand(P, 1, H.Gun.GetLocation(), Now * GripTurn(), Way.RotateVector(FVector(-4, 9, 4)), On);
    Hand(P, 0, H.Gun.TransformPositionNoScale(Fore), Now * Frame(FVector(.5, .78, .28), FVector(.84, -.5, -.1)), Way.RotateVector(FVector(6, -4, 0)), Off);
    P.Wrist = 1;
    P.Loose = FMath::Max(P.Loose, C.bStows ? Ease(.3f, .6f, T) : 1 - Ease(.4f, .7f, T));
    P.ElbowRight = Way.RotateVector(FVector(-.5, .8, .2)) * (.7f * On);
    P.GripRight = FMath::Lerp(.3f, .82f, Ease(.8f, 1, On));
    P.GripLeft = FMath::Lerp(.3f, .82f, Ease(.8f, 1, Off));
}

FTransform ObolonRider::AtSaddle(FObolonRiderPose& P, const FSaddleMove& M)
{
    using namespace ObolonDraw;
    const float T = M.At;
    // К чехлу всадник наклоняется вправо и поворачивает плечи: иначе до рукояти за бедром рука не достаёт. Таз остаётся в седле.
    const float Lean = M.bIn ? Bump(M.bLeft ? .4f : .24f, M.bLeft ? .62f : .52f, .88f, 1, T) : Bump(0, .18f, M.bLeft ? .3f : .42f, M.bLeft ? .52f : .66f, T);
    const FQuat Was = P.Body.Quaternion(), Chest = Was * FRotator(3 * Lean, 20 * Lean, 15 * Lean).Quaternion();
    P.Body = Chest.Rotator();
    P.Twist -= 20 * Lean;
    P.Head = (P.Head.Quaternion() * FRotator(-16 * Lean, 34 * Lean, 0).Quaternion()).Rotator();
    const FTransform Body(Chest, P.Hips + Chest.RotateVector(FVector(-P.Curl * .35, 0, 45)));
    const FTransform Worn = M.Worn.GetRelativeTransform(Body), Home = M.Case.GetRelativeTransform(Body);
    const FVector Hangs = Worn.GetLocation(), Over = Home.GetLocation() - Home.GetUnitAxis(EAxis::X) * 34 + FVector(0, 2, 0);
    const FQuat Plumb = FRotator(-84, 0, 0).Quaternion(), Swing = FRotator(-62, 6, 0).Quaternion(), Off = FQuat::Slerp(Worn.GetRotation(), Plumb, .4f);
    FTransform Gun;
    float Right, Left = 0;
    if (M.bIn && !M.bLeft)
    {
        const FStep Steps[] = {{FVector(Hangs.X - 2, FMath::Max(Hangs.Y + 12, 28.), Hangs.Z + 2), Off, .16f, .36f}, {Over, Home.GetRotation(), .28f, .58f}, {Home.GetLocation(), Home.GetRotation(), .56f, .86f}};
        Gun = Along(Worn, Steps, T);
        Right = Bump(0, .16f, .88f, 1, T);
    }
    else if (M.bIn)
    {
        const FStep Steps[] = {{FVector(Hangs.X + 1, FMath::Min(Hangs.Y - 11, -34.), Hangs.Z + 5), Off, .12f, .28f}, {FVector(7, -38, -20), Plumb, .2f, .38f}, {FVector(28, 8, -22), Swing, .3f, .52f}, {Over, Home.GetRotation(), .44f, .68f}, {Home.GetLocation(), Home.GetRotation(), .66f, .9f}};
        Gun = Along(Worn, Steps, T);
        Left = Bump(0, .12f, .46f, .6f, T);
        Right = Bump(.3f, .46f, .91f, 1, T);
    }
    else if (!M.bLeft)
    {
        const FStep Steps[] = {{Over, Home.GetRotation(), .16f, .44f}, {FVector(-4, 35, -18), Plumb, .38f, .62f}, {Hangs + FVector(-6, 9, 3), FQuat::Slerp(Plumb, Worn.GetRotation(), .6f), .52f, .78f}, {Hangs, Worn.GetRotation(), .7f, .93f}};
        Gun = Along(Home, Steps, T);
        Right = Bump(0, .16f, .93f, 1, T);
    }
    else
    {
        const FStep Steps[] = {{Over, Home.GetRotation(), .12f, .34f}, {FVector(28, 8, -22), Swing, .3f, .52f}, {FVector(7, -38, -22), Plumb, .48f, .7f}, {Hangs + FVector(-3, -9, 8), FQuat::Slerp(Plumb, Worn.GetRotation(), .6f), .64f, .84f}, {Hangs, Worn.GetRotation(), .78f, .95f}};
        Gun = Along(Home, Steps, T);
        Right = Bump(0, .12f, .5f, .64f, T);
        Left = Bump(.38f, .52f, .95f, 1, T);
    }
    Gun = Gun * Body;
    const FQuat Turn = Gun.GetRotation();
    P.Wrist = FMath::Max(P.Wrist, FMath::Max(Right, Left));
    Hand(P, 1, Gun.GetLocation(), Turn * GripTurn(), Chest.RotateVector(FVector(-4, 10, 0)), Right);
    P.Loose = FMath::Max(P.Loose, Right);
    P.ElbowRight = FMath::Lerp(P.ElbowRight, Chest.RotateVector(FVector(-.6, .75, .1)) * .9, double(Right));
    P.GripRight = FMath::Lerp(P.GripRight < 0 ? P.Grip : P.GripRight, .82f, Right);
    if (Left > 0)
    {
        Hand(P, 0, Gun.TransformPositionNoScale(M.Fore), FQuat::Slerp(Turn * Frame(FVector(.5, .78, .28), FVector(.84, -.5, -.1)), Chest * Frame(FVector(-.25, .8, -.55), FVector(.35, .45, .8)), .5f), Chest.RotateVector(FVector(-3, -13, 2)), Left);
        P.ElbowLeft = FMath::Lerp(P.ElbowLeft, Chest.RotateVector(FVector(-.8, -.55, .1)) * .9, double(Left));
        P.GripLeft = FMath::Lerp(P.GripLeft < 0 ? P.Grip : P.GripLeft, .82f, Left);
    }
    return Gun;
}

void ObolonRider::FromBelt(FObolonRiderPose& P, FHeld& H, const FCarry& C, const FQuat& Way, const FObolonRiderPose& Free)
{
    using namespace ObolonDraw;
    const float T = C.bStows ? C.Away : 1 - C.Away;
    const FTransform Held = H.Gun;
    // Из кобуры — вдоль ствола вверх, пока он не вышел, и только потом вперёд. Обратно — сначала над кобурой стволом вниз, потом в неё.
    const FVector Up = -C.Place.GetUnitAxis(EAxis::X), Home = C.Place.GetLocation(), Out = Way.RotateVector(FVector(1, 4, 0));
    const FQuat Turn = C.Place.GetRotation();
    // Между кобурой и грудью рукоять идёт ниже и снаружи: напрямик она прошла бы у самого плеча, и рука сложилась бы вдвое.
    const FVector Around = P.Hips + Way.RotateVector(FVector(25, 31, 11));
    const FQuat Half = FQuat::Slerp(Turn, Held.GetRotation(), .55f);
    float On;
    if (!C.bStows)
    {
        const FStep Steps[] = {{Home + Up * 16 + Out, Turn, .34f, .58f}, {Around, Half, .5f, .76f}, {Held.GetLocation(), Held.GetRotation(), .62f, 1}};
        H.Gun = Along(C.Place, Steps, T);
        On = Ease(0, .3f, T);
    }
    else
    {
        const FStep Steps[] = {{Around, Half, 0, .48f}, {Home + Up * 16 + Out, Turn, .28f, .7f}, {Home, Turn, .6f, .92f}};
        H.Gun = Along(Held, Steps, T);
        On = 1;
    }
    H.bPath = true;
    const FVector Point = P.HandLeft;
    const FQuat LeftTurn = P.HandTurnLeft.Quaternion();
    P.HandRight = Free.HandRight;
    P.HandTurnRight = Free.HandTurnRight;
    Hand(P, 1, H.Gun.GetLocation(), H.Gun.GetRotation() * GripTurn(), Way.RotateVector(FVector(-3, 6, 3)), On);
    // Большой палец откидывает ремешок: кисть раскрыта, пока не легла на рукоять. Убрал — застёгивает тем же пальцем.
    P.GripRight = C.bStows ? FMath::Lerp(P.Grip, .35f, Ease(.86f, .96f, T)) : FMath::Lerp(.18f, P.Grip, Ease(.2f, .34f, T));
    P.Index = FMath::Max(P.Index, Bump(.1f, .3f, .7f, .95f, T));
    P.Wrist = 1;
    // У кобуры локоть сзади и чуть в стороне: иначе предплечье пришло бы к рукояти спереди, большим пальцем наружу.
    P.ElbowRight = Way.RotateVector(FVector(-.9, .42, .12)) * ((C.bStows ? Ease(.12f, .45f, T) * (1 - Ease(.9f, 1, T)) : On * (1 - Ease(.55f, .85f, T))) * .9f);
    // Левая встречает оружие перед грудью и отпускает его первой.
    const float Joins = C.bStows ? 1 - Ease(0, .4f, T) : Ease(.45f, .95f, T);
    P.HandLeft = FMath::Lerp(Free.HandLeft, Point, double(Joins));
    P.HandTurnLeft = FQuat::Slerp(Free.HandTurnLeft.Quaternion(), LeftTurn, Joins).Rotator();
}
