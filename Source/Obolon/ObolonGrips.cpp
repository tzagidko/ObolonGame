#include "ObolonGrips.h"
#include "ObolonWeapon.h"
#include "ObolonWeaponDisplay.h"
#include "Misc/PackageName.h"

// Таблица хватов: Tools\Weapons\grips.py считает, Tools\Weapons\UE_Grips.py кладёт в /Game/Weapons/DT_Grips. Описание — Docs/Weapons/Grips.md.

namespace
{
    TMap<FName, FObolonGripRow>& Known() { static TMap<FName, FObolonGripRow> Rows; return Rows; }
    const TCHAR* const Places[] = {TEXT("Grip"), TEXT("Cup"), TEXT("Fore"), TEXT("Back"), TEXT("Magazine"), TEXT("Bolt"), TEXT("Slide"), TEXT("Drum"), TEXT("Carry")};
    FQuat Frame(const FVector& X, const FVector& Z) { return FRotationMatrix::MakeFromXZ(X, Z).ToQuat(); }
    FTransform Palm(const FObolonRiderPose& P, int32 S) { return FTransform(P.HandTurn(S).Quaternion(), P.Hand(S)); }
}

FObolonFingers FObolonGripRow::GetFingers(float Away, float Pull) const
{
    FObolonFingers F;
    const FObolonDigit* const All[] = {&Thumb, &Index, &Middle, &Ring, &Pinky};
    auto Set = [&F](int32 D, const FObolonDigit& To, float Part)
    {
        const float By[] = {To.Base, To.Middle, To.Tip, To.Aside, To.Roll};
        for (int32 J = 0; J < FObolonFingers::Parts; ++J) F.By[D][J] = FMath::Lerp(F.By[D][J], By[J], Part);
    };
    for (int32 D = 0; D < 5; ++D) Set(D, *All[D], 1);
    if (Pull > 0 && (Trigger.Base != 0 || Trigger.Middle != 0))
    {
        // От рамы к спуску палец идёт снаружи, приподнявшись: по прямой он прошёл бы сквозь коробку.
        Set(1, Trigger, Pull);
        F.By[1][0] -= Lift * FMath::Sin(Pull * UE_PI);
    }
    // Раскрытая ладонь: пальцы почти прямые. То же считает opened в grips.py.
    if (Away > 0) for (int32 D = 0; D < 5; ++D)
    {
        if (!D) { Set(0, Open, Away); continue; }
        FObolonDigit Wide = *All[D];
        Wide.Base = FMath::Max(Wide.Base - 22, -20.f);
        Wide.Middle *= .3f;
        Wide.Tip *= .3f;
        Set(D, Wide, Away);
    }
    F.Weight = 1;
    return F;
}

void FObolonGrips::Read()
{
    static const TCHAR* const Path = TEXT("/Game/Weapons/DT_Grips");
    Known().Reset();
    const UDataTable* T = FPackageName::DoesPackageExist(Path) ? LoadObject<UDataTable>(nullptr, TEXT("/Game/Weapons/DT_Grips.DT_Grips")) : nullptr;
    if (!T || T->GetRowStruct() != FObolonGripRow::StaticStruct()) return; // пальцы сожмутся по-прежнему, одним числом
    for (const auto& Row : T->GetRowMap()) Known().Add(Row.Key, *reinterpret_cast<const FObolonGripRow*>(Row.Value));
}

void FObolonGrips::Round(FObolonRiderPose& P, int32 S, float Radius, float Part)
{
    // Строки посчитаны для трёх толщин, остальное — между ними.
    static const struct { const TCHAR* Name; float Radius; } All[] = {{TEXT("Round.Thin"), .8f}, {TEXT("Round.Usual"), 1.7f}, {TEXT("Round.Thick"), 3.6f}};
    const FObolonGripRow* Rows[3];
    for (int32 I = 0; I < 3; ++I)
    {
        Rows[I] = Known().Find(All[I].Name);
        if (!Rows[I]) return;
    }
    const int32 K = Radius < All[1].Radius ? 0 : 1;
    const float X = FMath::Clamp((Radius - All[K].Radius) / (All[K + 1].Radius - All[K].Radius), 0.f, 1.f);
    const FObolonGripRow &A = *Rows[K], &B = *Rows[K + 1];
    // Строки — для правой кисти, левая им зеркальна.
    const double Side = S ? 1 : -1;
    const FVector At = FMath::Lerp(A.At, B.At, double(X)) * FVector(1, Side, 1);
    const FRotator T = FQuat::Slerp(A.Turn.Quaternion(), B.Turn.Quaternion(), X).Rotator();
    const FTransform Was = Palm(P, S), To = FTransform(FRotator(T.Pitch, T.Yaw * Side, T.Roll * Side), At) * Was;
    P.Hand(S) = FMath::Lerp(Was.GetLocation(), To.GetLocation(), double(Part));
    P.HandTurn(S) = FQuat::Slerp(Was.GetRotation(), To.GetRotation(), Part).Rotator();
    P.Fingers[S] = FObolonFingers::Mix(A.GetFingers(), B.GetFingers(), X);
    P.Fingers[S].Weight = Part;
}

void FObolonGrips::Take(const UObolonWeapon* W)
{
    const FName Now = W ? W->GetWeaponID() : NAME_None;
    if (Now == Of) return;
    Of = Now;
    Count = 0;
    for (int32 I = 0; I < int32(EObolonGrip::Count); ++I)
    {
        const FObolonGripRow* R = W ? Known().Find(FName(*FString::Printf(TEXT("%s.%s"), *Now.ToString(), Places[I]))) : nullptr;
        Has[I] = R != nullptr;
        if (R) { Rows[I] = *R; ++Count; }
    }
}

bool FObolonGrips::Seat(EObolonGrip Place, FVector& At) const
{
    const FObolonGripRow* Row = Find(Place);
    if (Row) At = Row->At;
    return Row != nullptr;
}

FTransform FObolonGrips::Fit(FObolonRiderPose& P, ObolonRider::FHeld& Held, const ObolonRider::FCarry& C, const UObolonWeaponDisplayComponent& Gun, const FObolonInspect::FShown* Shown, const FObolonRiderRig& Rig)
{
    FMemory::Memzero(Weight);
    using namespace ObolonRider;
    const FTransform& Body = Held.Gun, WasPalm[2] = {Palm(P, 0), Palm(P, 1)};
    const float Open = Shown ? FMath::Max(Shown->Open, Shown->Cycle) : Held.Open;
    const double Now = Gun.GetWorld()->GetTimeSeconds();
    const float Dt = float(Now - FitAt);
    FitAt = Now;

    TArray<FSpot, TInlineAllocator<12>> Spots;
    FTransform Magazine = FTransform::Identity;
    const int32 Item = Held.bRight;
    const bool bPistol = C.Hold == EHold::Pistol, bLoads = bPistol && C.ReloadAt > 0 && !Shown;
    float Out = 0; // магазин пистолета: 0 — в рукояти, 1 — в руке сам по себе
    if (Count) Spots.Add({EObolonGrip::Grip, 1, FTransform::Identity, FTransform(GripTurn())});
    if (Count && C.Hold < EHold::Pistol)
    {
        // Цевьё обреза падает вместе со стволами. Далеко внизу и на осмотре ладонь стоит по нему ближе к рукояти.
        const FTransform Falls = C.Style == EReload::Break ? FTransform(-C.Hinge) * FTransform(FQuat::Slerp(FQuat::Identity, C.Swing.Quaternion(), Open)) * FTransform(C.Hinge) : FTransform::Identity;
        Spots.Add({EObolonGrip::Fore, 0, Falls, FTransform(Frame(FVector(.5, .78, .28), FVector(.84, -.5, -.1)), C.Fore), FVector2D(-22, 1)});
        // Магазин в руке стоит в ней так, как его взяли, в гнезде — на своём месте.
        const bool bRear = C.Style == EReload::Rear;
        Magazine = Shown ? Shown->Magazine : Held.bItem ? (Held.Grab.Inverse() * WasPalm[Item]).GetRelativeTransform(Body) : Gun.GetMagazineHome(Held.Open);
        if (C.Style != EReload::Break && C.Style != EReload::Clip)
            Spots.Add({EObolonGrip::Magazine, 0, Magazine, bRear ? FTransform(Frame(FVector(.3, .94, .1), FVector(.05, -.05, 1)), FVector(.7, -.6, FMath::Clamp(C.MagazineLow * .55f, -9.f, -6.f)))
                                                                 : FTransform(Frame(FVector(.88, .42, .2), FVector(-.22, 0, .97)), FVector(1, -.3, FMath::Clamp(C.MagazineLow * .5f, -9.5f, -6.f)))});
        // Рукоять затвора: справа — через крышку, слева — спереди, у продольного затвора её берёт правая.
        const FTransform Knob(Gun.GetKnob(Open));
        if (C.Style == EReload::Clip)
        {
            const FQuat Turn = Frame(FVector(.55, -.75, .3), FVector(.4, .2, .9));
            Spots.Add({EObolonGrip::Bolt, 1, Knob, FTransform(Turn)});
            Spots.Add({EObolonGrip::Bolt, 1, Knob, FTransform(Turn, FVector(-1, 2, 0))}); // на осмотре
        }
        else if (C.Knob[0].Y > 0) Spots.Add({EObolonGrip::Bolt, 0, Knob, FTransform(Frame(FVector(.12, .8, -.58), FVector(-1, .1, 0)), FVector(.6, -5.8, 6))});
        else
        {
            Spots.Add({EObolonGrip::Bolt, 0, Knob, FTransform(Frame(FVector(.1, .72, .68), FVector(-.25, -.66, .7)), FVector(1.8, -3.6, -3.2))});
            Spots.Add({EObolonGrip::Bolt, 0, Knob, FTransform(Frame(FVector(.3, .9, .2), FVector(-.2, -.1, .95)), FVector(0, -3, 0))});
        }
    }
    else if (Count && bPistol)
    {
        Spots.Add({EObolonGrip::Cup, 0, FTransform::Identity, FTransform(FRotator(-24, 27, -6), PistolCup())});
        const UObolonWeapon* W = Gun.GetWeapon();
        if (bLoads && Find(EObolonGrip::Magazine))
        {
            const FTransform Home = Gun.GetMagazineHome(Held.Open);
            Magazine = Held.bItem ? ItemAt(Held, Home, WasPalm[0].GetRelativeTransform(Body)) : Home;
            Out = FMath::SmoothStep(1.f, 4.f, float(FVector::Dist(Magazine.GetLocation(), Home.GetLocation())));
            Spots.Add({EObolonGrip::Magazine, 0, Magazine, Held.Grab.GetRelativeTransform(Home)});
        }
        // Барабан закрывают ладонью. Пока в щепоти патрон, её ведёт он.
        if (C.Style == EReload::Cylinder && !(bLoads && C.ReloadAt < .715f)) Spots.Add({EObolonGrip::Drum, 0, FTransform(Gun.GetAction(0, Open).GetLocation()), FTransform(Frame(FVector(.53, .67, .53), FVector(-.85, .3, .43)), FVector(0, -1.9, 0))});
        else if (C.Style != EReload::Cylinder)
        {
            // Кожух едет вместе с рукой. На осмотре её ставят чуть иначе, чем на перезарядке.
            const FTransform Slide(C.Rack + (W ? W->ActionTravel * Open : FVector::ZeroVector));
            const bool bClip = C.Style == EReload::Clip;
            Spots.Add({EObolonGrip::Slide, 0, Slide, FTransform(Frame(FVector(.77, .64, 0), FVector(-.64, .77, 0)), FVector(bClip ? 0 : 2, 0, 0)), bClip ? FVector2D::ZeroVector : FVector2D(-1.5, 1.5)});
            Spots.Add({EObolonGrip::Slide, 0, Slide, bClip ? FTransform(Frame(FVector(.5, .8, .1), FVector(-.55, .3, .75)), FVector(-3, -2, -1)) : FTransform(Frame(FVector(.5, .8, -.1), FVector(-.8, .5, .3)), FVector(-1, -1, -1))});
        }
    }

    for (int32 S = 0; S < 2; ++S)
    {
        float Least = 1e6;
        FTransform To;
        const FObolonGripRow* By = nullptr;
        bool bGrip = false, bMagazine = false;
        float Back = 0;
        for (const FSpot& Spot : Spots)
        {
            const FObolonGripRow* Row = Spot.Hand == S ? Find(Spot.Place) : nullptr;
            if (!Row) continue;
            const FTransform Part = Spot.Part * Body, Here = WasPalm[S].GetRelativeTransform(Part);
            FVector Off = Here.GetLocation() - Spot.Usual.GetLocation();
            const double Slid = FMath::Clamp(Off.X, Spot.Along.X, Spot.Along.Y);
            Off.X -= Slid;
            // Девять градусов мимо — как сантиметр мимо.
            const float Away = float(Off.Size()) + FMath::Max(0.f, float(FMath::RadiansToDegrees(Here.GetRotation().AngularDistance(Spot.Usual.GetRotation()))) - 1.5f) / 9;
            float& Seen = Weight[S][int32(Spot.Place)];
            Seen = FMath::Max(Seen, 1 - FMath::SmoothStep(.5f, 3.f, Away));
            if (Away >= Least) continue;
            Least = Away;
            By = Row;
            bGrip = Spot.Place == EObolonGrip::Grip;
            bMagazine = Spot.Place == EObolonGrip::Magazine;
            // Рядом с местом ладонь идёт по прямой, на которой она ничего не задевает, и чем ближе, тем меньше от неё до места.
            FTransform Seat(Row->Turn, Row->At + FVector(Slid, 0, 0));
            FVector From = Row->From;
            Back = 0;
            if (const FObolonGripRow* Near = Spot.Place == EObolonGrip::Fore ? Find(EObolonGrip::Back) : nullptr)
            {
                // У цевья посчитаны два места, дальнее и ближнее; остальные — между ними.
                const double Step = Near->At.X - Row->At.X;
                Back = float(FMath::Clamp(Slid / FMath::Min(Step, -1.), 0., 1.));
                Seat.Blend(Seat, FTransform(Near->Turn, Near->At + FVector(FMath::Max(Slid - Step, -.5), 0, 0)), Back);
                From = FMath::Lerp(From, Near->From, double(Back)).GetSafeNormal();
                Seat.AddToTranslation(From * (3.2 * Back * (1 - Back)));
            }
            // Подброшенный пистолет ловят раскрытой ладонью.
            if (Spot.Place == EObolonGrip::Cup) Seat.AddToTranslation(From * (1.5 * Held.Toss));
            To = FTransform(Seat.GetRotation(), Seat.GetLocation() + From * Away) * Part;
        }
        // Подбросил или крутит на пальце: ладонь ждёт там, где рукоять лежала бы в кулаке, и за оружием не гонится.
        // На перезарядке пустая рука ходит вокруг оружия раскрытой, где бы ни была.
        const bool bFlies = bGrip && Held.bFree, bEmpty = C.ReloadAt > 0 && !Shown && S == Item && !Held.bItem, bNear = By && (bFlies || bEmpty || Least < 20);
        // За спиной и у кобуры кисть повёрнута, как удобно руке: там её не поправляем. Не дал повернуться предел запястья — пальцы не сжимаем до конца.
        const float Loose = S ? FMath::Clamp(P.Loose, 0.f, 1.f) : 0.f, Strain = float(FMath::RadiansToDegrees(Rig.Slack[S].AngularDistance(FQuat::Identity)));
        FTransform Want = FTransform::Identity;
        if (bFlies)
        {
            Want.Blend(FTransform::Identity, FTransform(By->Turn, By->At).GetRelativeTransform(FTransform(GripTurn())), Held.bSpins ? 1 - FMath::Min(Held.Toss * 4, 1.f) : 1);
        }
        else if (bNear)
        {
            FTransform There = WasPalm[S];
            const float Part = (1 - FMath::SmoothStep(4.f, 9.f, Least)) * (1 - FMath::SmoothStep(0.f, .6f, Loose));
            There.Blend(There, To, Part);
            Want = There.GetRelativeTransform(WasPalm[S]);
        }
        // Сдвиг нарастает не быстрее, чем человек доворачивает кисть: рука бывает у места за один кадр.
        FTransform& Is = Moved[S];
        if (Dt > .25f) Is = Want;
        else if (Dt > 0)
        {
            const double Turn = FMath::RadiansToDegrees(Is.GetRotation().AngularDistance(Want.GetRotation())), Own = FMath::RadiansToDegrees(WasPalm[S].GetRotation().AngularDistance(Led[S])) / Dt;
            const double Most = FMath::Clamp(950 - Own, 90., 420.) * Dt;
            Is.SetRotation(Turn > Most ? FQuat::Slerp(Is.GetRotation(), Want.GetRotation(), Most / Turn) : Want.GetRotation());
            Is.SetLocation(Is.GetLocation() + (Want.GetLocation() - Is.GetLocation()).GetClampedToMaxSize(75 * Dt));
        }
        if (Dt > 0) Led[S] = WasPalm[S].GetRotation();
        const float Late = float(FVector::Dist(Is.GetLocation(), Want.GetLocation()) + FMath::RadiansToDegrees(Is.GetRotation().AngularDistance(Want.GetRotation())) / 9);
        const FTransform Stands = Is * WasPalm[S];
        P.Hand(S) = Stands.GetLocation();
        P.HandTurn(S) = Stands.Rotator();
        if (bGrip)
        {
            // Со спуска и на него — не прыжком: за десятую долю секунды палец успевает обойти скобу.
            const float Trigger = Shown || !bNear ? 0.f : FMath::Clamp((1 - P.Index) / .55f, 0.f, 1.f), Step = Dt > .25f ? 1.f : Dt * 10;
            Pull += FMath::Clamp(Trigger - Pull, -Step, Step);
        }
        const float Gone = FMath::SmoothStep(.05f, 2.2f, Least);
        if (bFlies && Held.bSpins)
        {
            // Указательный прямой, в скобе. Остальные раскрываются, пока рукоять выходит из кулака, и снова сжимаются.
            static const float Straight[] = {-10, 2, 2, 0, 0};
            const float On = FMath::Min(Held.Toss * 4, 1.f), Parted = FMath::SmoothStep(0.f, .25f, Held.Toss) * (1 - FMath::SmoothStep(.6f, 1.f, Held.Toss));
            P.Fingers[S] = By->GetFingers(Parted);
            P.Fingers[S].bSwift = true;
            for (int32 J = 0; J < FObolonFingers::Parts; ++J) P.Fingers[S].By[1][J] = FMath::Lerp(P.Fingers[S].By[1][J], Straight[J], On);
            for (int32 D = 2; D < 5; ++D) for (int32 J = 0; J < 3; ++J) P.Fingers[S].By[D][J] *= 1 - .75f * Parted;
            P.Fingers[S].Weight = 1;
            continue;
        }
        if (!bNear)
        {
            // Прежний магазин отпустил, нового ещё не достал: ладонь раскрыта, и новый ложится в неё, а не сквозь сжатые пальцы.
            if (const FObolonGripRow* Next = S == Item && Held.bMagazineGone ? Find(EObolonGrip::Magazine) : nullptr) P.Fingers[S] = Next->GetFingers(1);
            continue;
        }
        const float Wide = FMath::Max3(Gone, FMath::Max(FMath::SmoothStep(.1f, 1.5f, Late), FMath::SmoothStep(4.f, 14.f, Strain)), FMath::Max(Held.Toss, bGrip ? Loose : 0.f));
        P.Fingers[S] = By->GetFingers(Wide, bGrip ? Pull : 0);
        // Рядом со спуском винтовки торчит рукоять затвора: указательный лежит вдоль ложи, даже когда ладонь раскрыта.
        if (bGrip && C.Style == EReload::Clip && !bPistol) { const FObolonFingers Shut = By->GetFingers(0, Pull); const float Near = 1 - FMath::SmoothStep(1.5f, 4.f, Least); for (int32 J = 0; J < FObolonFingers::Parts; ++J) P.Fingers[S].By[1][J] = FMath::Lerp(P.Fingers[S].By[1][J], Shut.By[1][J], Near); }
        if (Back > 0) P.Fingers[S] = FObolonFingers::Mix(P.Fingers[S], Find(EObolonGrip::Back)->GetFingers(Wide), Back);
        if (const FObolonGripRow* Alone = bMagazine && Out > 0 ? Find(EObolonGrip::Carry) : nullptr) P.Fingers[S] = FObolonFingers::Mix(P.Fingers[S], Alone->GetFingers(Wide), Out);
        if (bGrip) for (int32 D = 1; D < 5; ++D) for (int32 J = 0; J < 3; ++J) P.Fingers[S].By[D][J] *= 1 - .5f * Held.Toss;
        P.Fingers[S].Weight = bFlies ? 1 : bEmpty ? 1 - FMath::SmoothStep(22.f, 32.f, Least) : 1 - FMath::SmoothStep(12.f, 20.f, Least);
    }
    if (P.Pinch > 0)
    {
        // Патрон держат большой и указательный; остальные поджаты, чтобы не упираться в барабан и стволы.
        static const float Nips[] = {38, 46, 25, 0, 0}, Tucked[] = {74, 88, 48, 0, 0};
        FObolonFingers& F = P.Fingers[0];
        for (int32 D = 1; D < 5; ++D) for (int32 J = 0; J < FObolonFingers::Parts; ++J) F.By[D][J] = FMath::Lerp(F.By[D][J], (D == 1 ? Nips : Tucked)[J], P.Pinch);
        F.Weight = FMath::Max(F.Weight, P.Pinch);
    }
    // Магазин остаётся там же, где был, а ладонь на нём стоит по-новому.
    if (Held.bItem && Held.bFixed && !Shown) Held.Grab = Palm(P, Item).GetRelativeTransform(Magazine * Body);
    else if (Held.bItem && bLoads && Find(EObolonGrip::Magazine))
    {
        const FTransform Home = Gun.GetMagazineHome(Held.Open), Free = Home * Held.Grab.Inverse() * WasPalm[0].GetRelativeTransform(Body);
        Held.Grab = Palm(P, 0).GetRelativeTransform(Body) * Free.Inverse() * Home;
    }
    const FTransform Back(GripTurn().Inverse());
    return (Back * WasPalm[1]).GetRelativeTransform(Back * Palm(P, 1));
}
