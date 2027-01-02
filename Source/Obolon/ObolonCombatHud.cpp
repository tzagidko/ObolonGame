#include "ObolonCombatHud.h"
#include "ObolonCare.h"
#include "ObolonCharacter.h"
#include "ObolonCombat.h"
#include "ObolonEquipment.h"
#include "ObolonExplore.h"
#include "ObolonMedicine.h"
#include "ObolonMount.h"
#include "ObolonMountComponent.h"
#include "ObolonPen.h"
#include "ObolonSmoking.h"
#include "ObolonStats.h"
#include "ObolonDrunk.h"
#include "ObolonStatusEffects.h"
#include "ObolonStealth.h"
#include "ObolonThrow.h"
#include "ObolonWalkCamera.h"
#include "ObolonWeapon.h"
#include "ObolonWeaponIcon.h"
#include "ObolonWeaponWheel.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

using namespace ObolonPen;

namespace
{
    const FColor HudPaper(0xF2, 0xE7, 0xCE), HudInk(0x14, 0x15, 0x19), HudRed(0xD9, 0x33, 0x26), HudAmber(0xE8, 0xA2, 0x38), HudGreen(0x6F, 0xB8, 0x5A);
    FPoint Around(float Degrees) { const float A = FMath::DegreesToRadians(Degrees); return FPoint(FMath::Sin(A), -FMath::Cos(A)); }

    /** Дуга от A до B градусов, 0 — вверх, по часовой. */
    void Arc(FPen& P, FPoint C, float R, float A, float B, FColor Col, float Width, float Alpha = 1)
    {
        const int32 N = FMath::Max(2, FMath::CeilToInt(FMath::Abs(B - A) / 6));
        TArray<FPoint> Q;
        for (int32 I = 0; I <= N; ++I) Q.Add(C + Around(FMath::Lerp(A, B, float(I) / N)) * R);
        P.Line(MoveTemp(Q), Col, Width, false, Alpha);
    }

    /** Полоса со срезанными углами: подложка, прежнее значение, нынешнее. */
    void Bar(FPen& P, FPoint At, FPoint Size, float Share, float Was, FColor Col, float S)
    {
        const float Skew = Size.Y * .55f, E = 3 * S;
        auto Piece = [&](float A, float B, FColor C, float Alpha)
        {
            if (B - A < .002f) return;
            P.Fill({At + FPoint(Size.X * A + Skew, 0), At + FPoint(Size.X * B + Skew, 0), At + FPoint(Size.X * B, Size.Y), At + FPoint(Size.X * A, Size.Y)}, C, Alpha);
        };
        P.Fill({At + FPoint(Skew - E * .4f, -E), At + FPoint(Size.X + Skew + E * 1.6f, -E), At + FPoint(Size.X + E * .6f, Size.Y + E), At + FPoint(-E * 1.5f, Size.Y + E)}, HudInk, .82f);
        ++P.Layer;
        Piece(Share, FMath::Max(Share, Was), HudPaper, .75f);
        Piece(0, Share, Col, 1);
        ++P.Layer;
    }

    struct FMark { FColor Color; float Order; };
    FMark MarkOf(FName Id)
    {
        if (Id == ObolonEffect::HeavyBleeding) return {FColor(0xB8, 0x12, 0x12), 0};
        if (Id == ObolonEffect::Bleeding) return {HudRed, 1};
        if (Id == ObolonEffect::Stun) return {FColor(0xE9, 0xD2, 0x3C), 2};
        if (Id == ObolonEffect::Slow) return {FColor(0x5B, 0x86, 0xC8), 3};
        if (Id == ObolonEffect::Unsteady) return {FColor(0xA7, 0xA2, 0x98), 4};
        if (Id == ObolonEffect::Exhaustion) return {HudAmber, 5};
        if (Id == ObolonEffect::Weakness) return {FColor(0x9A, 0x6F, 0xC4), 6};
        if (Id == ObolonEffect::Regeneration) return {HudGreen, 7};
        if (Id == ObolonEffect::Drunk) return {FColor(0xD8, 0x96, 0x2E), 9};
        if (Id == ObolonEffect::Rush) return {FColor(0x4F, 0xC3, 0xE8), 10};
        return {FColor(0x3F, 0xB0, 0xA6), 8};
    }

    /** Знак эффекта в квадрате 24×24: капля, звезда, шевроны… */
    void Glyph(FPen& P, FName Id, FPoint C, float S, FColor Col)
    {
        auto L = [&](std::initializer_list<FPoint> Q, bool bClosed = false) { TArray<FPoint> Pts; for (const FPoint& O : Q) Pts.Add(C + O * S); P.Line(MoveTemp(Pts), Col, 2.6f * S, bClosed); };
        auto F = [&](std::initializer_list<FPoint> Q) { TArray<FPoint> Pts; for (const FPoint& O : Q) Pts.Add(C + O * S); P.Fill(Pts, Col); };
        auto Drop = [&](FPoint O, float K) { TArray<FPoint> Pts{C + O * S + FPoint(0, -10 * K) * S}; for (int32 I = 0; I <= 10; ++I) Pts.Add(C + O * S + (FPoint(0, 2) + Around(70 + 22 * I) * 6) * K * S); P.Fill(Pts, Col); };
        if (Id == ObolonEffect::Bleeding) Drop({0, 0}, 1);
        else if (Id == ObolonEffect::HeavyBleeding) { Drop({-5, -1}, .85f); Drop({5, 3}, .85f); }
        else if (Id == ObolonEffect::Stun) { L({{-9, 0}, {9, 0}}); L({{-5, -8}, {5, 8}}); L({{5, -8}, {-5, 8}}); }
        else if (Id == ObolonEffect::Slow) { L({{-7, -8}, {0, -2}, {7, -8}}); L({{-7, 0}, {0, 6}, {7, 0}}); }
        else if (Id == ObolonEffect::Unsteady) L({{-10, 3}, {-6, -5}, {-2, 5}, {2, -6}, {6, 5}, {10, -3}});
        else if (Id == ObolonEffect::Exhaustion) F({{3, -10}, {-6, 2}, {-1, 2}, {-3, 10}, {6, -2}, {1, -2}});
        else if (Id == ObolonEffect::Weakness) { L({{0, -9}, {0, 7}}); L({{-6, 1}, {0, 8}, {6, 1}}); }
        else if (Id == ObolonEffect::Drunk) { L({{-2.5f, -10}, {-2.5f, -4}, {-6, 0}, {-6, 10}, {6, 10}, {6, 0}, {2.5f, -4}, {2.5f, -10}}, true); L({{-6, 4}, {6, 4}}); } // бутылка
        else if (Id == ObolonEffect::Rush) { L({{-8, 6}, {-2, 0}, {-8, -6}}); L({{1, 6}, {7, 0}, {1, -6}}); }
        else if (Id == ObolonEffect::Regeneration) { F({{-3, -9}, {3, -9}, {3, 9}, {-3, 9}}); F({{-9, -3}, {9, -3}, {9, 3}, {-9, 3}}); }
        else { L({{-7, 2}, {2, -7}, {7, -2}, {-2, 7}}, true); L({{-2.5f, -2.5f}, {2.5f, 2.5f}}); }
    }

    /** Красный край экрана: плотнее у рамки, к середине сходит на нет. */
    void Edge(FPen& P, const FVector2f& Size, FLinearColor C, float Share)
    {
        FLinearColor Clear = C;
        Clear.A = 0;
        const FPoint Side(Size.X * Share, Size.Y), Flat(Size.X, Size.Y * Share);
        auto Put = [&](FPoint At, FPoint Box, bool bAcross, bool bFlip)
        {
            const float Long = bAcross ? Box.X : Box.Y;
            TArray<FSlateGradientStop> Stops{FSlateGradientStop(FVector2f(0, 0), bFlip ? Clear : C), FSlateGradientStop(bAcross ? FVector2f(Long, 0) : FVector2f(0, Long), bFlip ? C : Clear)};
            FSlateDrawElement::MakeGradient(P.Out, P.Layer, P.G.ToPaintGeometry(Box, FSlateLayoutTransform(At)), MoveTemp(Stops), bAcross ? Orient_Vertical : Orient_Horizontal, ESlateDrawEffect::None);
        };
        Put({0, 0}, Side, true, false);
        Put({Size.X - Side.X, 0}, Side, true, true);
        Put({0, 0}, Flat, false, false);
        Put({0, Size.Y - Flat.Y}, Flat, false, true);
        ++P.Layer;
    }
}

UObolonCombatHudWidget* UObolonCombatHudWidget::Make(APlayerController* Owner) { return Create<UObolonCombatHudWidget>(Owner, TEXT("/Game/Weapons/UI/WBP_CombatHud.WBP_CombatHud_C"), 3); }

void UObolonCombatHudWidget::Watch(const AObolonCharacter* Who)
{
    if (Source.Get() == Who) return;
    Source = Who;
    Trail = WasHealth = -1;
    Hurt = 0;
    WasAmmo = WasWear = -1;
    WasItem.Invalidate();
    GearWear.Reset();
    Seen.Reset();
    NoteUntil = 0;
    bBlocked = false;
    Icon = ThrownIcon = nullptr;
}

void UObolonCombatHudWidget::Notice(const FString& Text, FLinearColor Color, float Seconds)
{
    const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0;
    if (Text == NoteText && NoteUntil > Now) { NoteUntil = Now + Seconds; return; }
    NoteText = Text;
    NoteColor = Color;
    NoteFrom = Now;
    NoteUntil = Now + Seconds;
}

int32 UObolonCombatHudWidget::CountHurtMarks() const
{
    int32 N = 0;
    if (const AObolonCharacter* P = Source.Get())
        for (const FObolonDamageReport& R : P->Combat->GetRecent()) N += GetWorld()->GetTimeSeconds() - R.Time < HurtTime && !R.Direction.IsNearlyZero();
    return N;
}

// Сообщения — только о переменах: что-то кончилось, сломалось, началось.
void UObolonCombatHudWidget::Compare(const AObolonCharacter& P)
{
    const UObolonArsenal* A = P.Arsenal;
    const double Now = GetWorld()->GetTimeSeconds();
    const bool bSame = A->GetItemId() == WasItem;
    if (A->IsGun())
    {
        const int32 Ammo = A->GetAmmo();
        // Пусто — и сразу после последнего выстрела, и когда спуск жмут впустую.
        if (Ammo == 0 && !A->IsReloading() && ((bSame && WasAmmo > 0) || (A->IsTriggerDown() && NoteUntil < Now + .3)))
            Notice(A->GetReserve() > 0 ? TEXT("Магазин пуст — R") : TEXT("Патроны закончились"), FLinearColor(HudAmber));
        WasAmmo = Ammo;
    }
    else WasAmmo = -1;
    if (const FObolonWeaponInstance* I = A->GetItem())
    {
        const int32 Wear = int32(I->GetWear());
        if (bSame && WasWear >= 0 && Wear > WasWear) Notice(FString::Printf(TEXT("%s: %s"), *A->GetWeapon()->DisplayName.ToString(), *ObolonWeaponText::Wear(I->GetWear()).ToString().ToLower()), ObolonWeaponText::WearColor(I->GetWear()), 3);
        WasWear = Wear;
    }
    WasItem = A->GetItemId();
    for (const FObolonGearItem& G : P.Equipment->GetItems())
    {
        const UObolonArmor* Armor = G.GetArmor();
        if (!Armor || Armor->MaxDurability <= 0) continue;
        const int32 Level = G.Durability <= 0 ? 3 : G.GetShare() < .25f ? 2 : G.GetShare() < .5f ? 1 : 0;
        int32& Was = GearWear.FindOrAdd(G.InstanceID, Level);
        if (Level > Was) Notice(Armor->DisplayName.ToString() + (Level == 3 ? TEXT(": броня разбита") : TEXT(": броня повреждена")), FLinearColor(Level == 3 ? HudRed : HudAmber), 3);
        Was = Level;
    }
    const auto Effects = P.Effects->GetEffects();
    for (const FObolonStatusEffect& E : Effects)
    {
        const bool bStep = E.EffectID == ObolonEffect::Drunk && E.StackCount != Tipsy; // новая стадия подписана заново
        if (bStep) Tipsy = E.StackCount;
        if (bStep || !Seen.Contains(E.EffectID)) Seen.Add(E.EffectID, Now);
    }
    if (!P.Effects->Has(ObolonEffect::Drunk)) Tipsy = 0;
    for (auto It = Seen.CreateIterator(); It; ++It) if (!P.Effects->Has(It.Key())) It.RemoveCurrent();
}

// Звучит в голове, а не из места: это подсказка игроку, как и сам глаз.
void UObolonCombatHudWidget::Warn()
{
    const auto* Stealth = GetWorld()->GetSubsystem<UObolonStealthSubsystem>();
    const uint8 Alert = Stealth ? uint8(Stealth->GetAlert()) : 0;
    const double Now = GetWorld()->GetTimeSeconds();
    const bool bSharp = Alert == uint8(EObolonAlert::Alarmed) && WasAlert != Alert, bSoft = Alert > 0 && WasAlert == 0;
    WasAlert = Alert;
    // Рядом с тревогой мягкий сигнал лишний, а у края зрения глаз мигает — чаще раза в несколько секунд не напоминает.
    double& At = bSharp ? SharpAt : SoftAt;
    if ((!bSharp && !bSoft) || Now - At < (bSharp ? 6 : 4)) return;
    At = Now;
    if (USoundBase* S = LoadObject<USoundBase>(nullptr, bSharp ? TEXT("/Game/Obolon/NPC/Voices/S_Signal_Spotted.S_Signal_Spotted") : TEXT("/Game/Obolon/NPC/Voices/S_Signal_Notice.S_Signal_Notice"), nullptr, LOAD_NoWarn | LOAD_Quiet))
        UGameplayStatics::PlaySound2D(this, S, bSharp ? .75f : .55f);
}

void UObolonCombatHudWidget::NativeTick(const FGeometry& G, float Dt)
{
    Super::NativeTick(G, Dt);
    const AObolonCharacter* P = Source.Get();
    if (!P || !GetWorld()) return;
    const float Health = P->Stats->GetHealth();
    if (WasHealth < 0) WasHealth = Trail = Health;
    if (Health < WasHealth) Hurt = FMath::Min(1.f, Hurt + .25f + (WasHealth - Health) / 45);
    WasHealth = Health;
    Hurt = FMath::Max(0.f, Hurt - Dt * 1.6f);
    Trail = Trail > Health ? FMath::Max(Health, Trail - Dt * 38) : Health;
    Compare(*P);
    Warn();

    auto* Icons = UObolonWeaponIcons::Get(this);
    const UObolonWeapon* W = P->Arsenal->GetWeapon();
    Icon = nullptr;
    if (Icons && W && W->WeaponCategory != EObolonWeaponCategory::Fists)
    {
        FObolonWeaponInstance Look;
        if (const FObolonWeaponInstance* I = P->Arsenal->GetItem()) Look = *I;
        else { Look.WeaponID = W->WeaponID; Look.Durability = 100; }
        Icon = Icons->Find(Look);
    }
    // Что полетит по клавише 5: маленькая картинка и число.
    ThrownIcon = nullptr;
    const UObolonWeapon* Next = P->Wheel->GetThrowable();
    ThrownCount = Next && Next != W ? P->Throwing->GetCount(Next) : 0;
    if (Icons && ThrownCount > 0)
    {
        FObolonWeaponInstance Look;
        Look.WeaponID = Next->WeaponID;
        Look.Durability = 100;
        ThrownIcon = Icons->Find(Look);
    }

    // Прицел смотрит мимо укрытия, а ствол — в него: показываем, куда пуля попадёт на самом деле.
    bBlocked = false;
    const APlayerController* PC = GetOwningPlayer();
    if (PC && P->Arsenal->IsAiming())
    {
        FHitResult Hit;
        FVector End;
        bool bFromMuzzle = false;
        FVector2D At;
        FIntPoint View;
        PC->GetViewportSize(View.X, View.Y);
        if (P->Arsenal->TraceShot(P->GetViewRotation().Vector(), Hit, End, bFromMuzzle) && View.Y > 0 && PC->ProjectWorldLocationToScreen(End, At, true))
        {
            BlockedAt = FVector2f(At) * G.GetLocalSize() / FVector2f(View);
            bBlocked = FVector2f::Distance(BlockedAt, G.GetLocalSize() / 2) > G.GetLocalSize().Y * .02f;
        }
    }
}

int32 UObolonCombatHudWidget::NativePaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out_, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const
{
    Layer = Super::NativePaint(Args, G, Cull, Out_, Layer, Style, bEnabled);
    const AObolonCharacter* P = Source.Get();
    const UWorld* World = GetWorld();
    if (!P || !World || !P->Stats) return Layer;
    const FVector2f Size = G.GetLocalSize();
    const float S = Size.Y / 1080, Now = World->GetTimeSeconds();
    if (S <= 0) return Layer;
    FPen Pen{Out_, G, Layer, Style.GetColorAndOpacityTint().A * GetRenderOpacity()};
    const UObolonStats* St = P->Stats;
    const UObolonArsenal* A = P->Arsenal;
    const UObolonWeapon* W = A->GetWeapon();
    const EObolonHealthState State = St->GetHealthState();
    const bool bDead = State == EObolonHealthState::Dead, bRides = P->Mount->IsRiding() || P->Mount->IsWatchingFall(), bWheel = P->Wheel->IsOpen();
    const FPoint C = Size / 2;
    const float Beat = State == EObolonHealthState::Critical ? .5f + .5f * FMath::Sin(Now * 7) : State == EObolonHealthState::Low ? .5f + .5f * FMath::Sin(Now * 4) : 0;
    auto Font = [&](float Pt, bool bBold = true) { return Pen.Font(bBold ? TEXT("Bold") : TEXT("Regular"), Pt * S, HudInk, FMath::Max(1, FMath::RoundToInt(2 * S))); };

    // Край экрана: вспышка от удара, пульс при малом здоровье, тёмная кромка при кровотечении.
    if (!bDead)
    {
        const float Low = State == EObolonHealthState::Critical ? .3f + .18f * Beat : State == EObolonHealthState::Low ? .16f + .1f * Beat : 0;
        const float Blood = P->Effects->GetBleedRate() > 0 ? .1f + .06f * FMath::Sin(Now * 3) : 0;
        if (const float K = FMath::Max3(Hurt * VignetteStrength, Low, Blood); K > .01f) Edge(Pen, Size, FLinearColor(.42f, .015f, .01f, K * Pen.Alpha), .17f + .06f * Hurt);
    }

    // ------------------------------------------------ Слева: здоровье, выносливость, броня, эффекты
    const float X = 48 * S;
    float Y = Size.Y - 84 * S;
    {
        const FPoint Long(340 * S, 22 * S);
        const FColor Red = State == EObolonHealthState::Fine ? FColor(0xB5, 0x2A, 0x22) : FMath::Lerp(FLinearColor(HudRed), FLinearColor(1, .32f, .2f), Beat).ToFColor(true);
        Bar(Pen, {X, Y - 26 * S}, Long, St->GetHealth() / St->MaxHealth, Trail / St->MaxHealth, Red, S);
        // Число — только когда здоровье уже не полное.
        if (St->GetHealth() < St->MaxHealth - .5f) Pen.Text(FString::FromInt(FMath::CeilToInt(St->GetHealth())), {X + Long.X + 22 * S, Y - 31 * S}, Font(16), State == EObolonHealthState::Fine ? HudPaper : Red);
        const bool bTired = !P->IsSprinting() && St->GetStamina() < P->SprintMinStamina;
        const FPoint Thin(300 * S, 12 * S);
        Bar(Pen, {X, Y + 10 * S}, Thin, St->GetStamina() / St->MaxStamina, 0, bTired ? FColor(0x8A, 0x7C, 0x52) : FColor(0xDB, 0xB0, 0x3A), S);
        // Предел выносливости урезан слабостью: недоступный конец заштрихован.
        for (float K = St->GetStaminaLimit() / St->MaxStamina; K < .985f; K += .035f) Pen.Line({FPoint(X + Thin.X * K + 7 * S, Y + 10 * S), FPoint(X + Thin.X * K, Y + 22 * S)}, FColor(0x9A, 0x6F, 0xC4), 2 * S);
        ++Pen.Layer;
        Y -= 48 * S;
    }
    float GearX = X + 4 * S;
    for (const EObolonGearSlot Part : {EObolonGearSlot::Torso, EObolonGearSlot::Head})
    {
        const FObolonGearItem* I = P->Equipment->GetWorn(Part);
        const UObolonArmor* Armor = I ? I->GetArmor() : nullptr;
        if (!Armor || Armor->MaxDurability <= 0) continue;
        const float Share = I->GetShare();
        const FColor Col = Share <= 0 ? HudRed : Share < .25f ? HudAmber : FColor(0x9F, 0xB4, 0xC4);
        const FPoint At(GearX + 12 * S, Y - 14 * S);
        if (Part == EObolonGearSlot::Torso) { Pen.Fill({At + FPoint(-11, -11) * S, At + FPoint(11, -11) * S, At + FPoint(11, 2) * S, At + FPoint(0, 13) * S, At + FPoint(-11, 2) * S}, HudInk, .85f); ++Pen.Layer; Pen.Fill({At + FPoint(-8, -8) * S, At + FPoint(8, -8) * S, At + FPoint(8, 1) * S, At + FPoint(0, 9) * S, At + FPoint(-8, 1) * S}, Col); }
        else
        {
            TArray<FPoint> Dome{At + FPoint(-13, 5) * S}, In{At + FPoint(-10, 3) * S};
            for (int32 K = 0; K <= 10; ++K) { Dome.Add(At + FPoint(0, 1) * S + Around(-90 + 18 * K) * 12 * S); In.Add(At + FPoint(0, 1) * S + Around(-90 + 18 * K) * 9 * S); }
            Dome.Add(At + FPoint(13, 5) * S); In.Add(At + FPoint(10, 3) * S);
            Pen.Fill(Dome, HudInk, .85f); ++Pen.Layer; Pen.Fill(In, Col);
        }
        ++Pen.Layer;
        const float Long = (Part == EObolonGearSlot::Torso ? 110 : 62) * S;
        Bar(Pen, {GearX + 32 * S, Y - 18 * S}, {Long, 8 * S}, Share, 0, Col, S * .8f);
        GearX += Long + 62 * S;
    }
    if (GearX > X + 5 * S) Y -= 40 * S;
    auto Effects = P->Effects->GetEffects();
    if (P->Effects->Has(ObolonEffect::Rush)) Effects.RemoveAll([](const FObolonStatusEffect& E) { return E.EffectID == ObolonEffect::Drunk; }); // «Ривок» его прячет
    Effects.Sort([](const FObolonStatusEffect& L, const FObolonStatusEffect& R) { return MarkOf(L.EffectID).Order < MarkOf(R.EffectID).Order; });
    float EffectX = X;
    for (const FObolonStatusEffect& E : Effects)
    {
        const FMark M = MarkOf(E.EffectID);
        const FPoint At(EffectX, Y - 42 * S), Box(38 * S, 38 * S);
        Pen.Fill(Shard(At, Box, 8 * S), HudInk, .85f);
        ++Pen.Layer;
        Glyph(Pen, E.EffectID, At + Box / 2, .95f * S, M.Color);
        if (E.Duration > 0) Pen.Box(At + FPoint(4 * S, Box.Y + 3 * S), FPoint((Box.X - 8 * S) * FMath::Clamp(E.RemainingDuration / E.Duration, 0.f, 1.f), 3 * S), M.Color);
        ++Pen.Layer;
        EffectX += Box.X + 8 * S;
        // Новый эффект первые секунды подписан, дальше хватает знака.
        if (const double* From = Seen.Find(E.EffectID); From && Now - *From < 3 && Effects.Num() < 4)
        {
            const FString Name = (E.EffectID == ObolonEffect::Drunk ? P->Drunk->NameOf(E.StackCount) : UObolonStatusEffectComponent::NameOf(E.EffectID)).ToString();
            Pen.Text(Name, At + FPoint(Box.X + 8 * S, 6 * S), Font(13), M.Color);
            EffectX += FPen::Measure(Name, Font(13)).X + 14 * S;
        }
    }

    // ------------------------------------------------ Сигарета: сколько осталось, огонёк ярче на затяжке
    if (const UObolonSmokingComponent* Smoke = P->Smoking; Smoke->HasCigarette() && !bDead)
    {
        if (Effects.Num()) Y -= 48 * S;
        const float Rest = 1 - Smoke->CigaretteBurnProgress, Glow = Smoke->GetGlow(), Paper = 66 * S * Rest, High = 9 * S;
        const FPoint At(X + 4 * S, Y - 24 * S);
        Pen.Box(At - FPoint(3, 3) * S, FPoint(26 * S + Paper + 12 * S, High + 6 * S), HudInk, .85f);
        ++Pen.Layer;
        Pen.Box(At, FPoint(24 * S, High), FColor(0xD0, 0x92, 0x52));
        Pen.Box(At + FPoint(24 * S, 0), FPoint(Paper, High), HudPaper);
        if (Smoke->bIsSmoking) Pen.Box(At + FPoint(24 * S + Paper, 0), FPoint(7 * S, High), FMath::Lerp(FLinearColor(.36f, .06f, .02f), FLinearColor(1, .42f, .08f), Glow).ToFColor(true));
        ++Pen.Layer;
        TArray<FPoint> Wisp;
        if (Smoke->bIsSmoking) for (int32 K = 0; K <= 10; ++K) Wisp.Add(At + FPoint(28 * S + Paper + 4 * S * FMath::Sin(float(Now) * 2.2f + K * .55f) * K / 10, -4 * S - K * 2.6f * S));
        if (Wisp.Num()) Pen.Line(Wisp, HudPaper, 2.2f * S, false, .55f);
        // Первые секунды — подпись клавиш, дальше хватает рисунка.
        if (Smoke->bIsSmoking && Smoke->GetLitTime() < 9) Pen.Text(TEXT("X — затяжка   V — бросить"), At + FPoint(24 * S + 66 * S + 26 * S, -5 * S), Font(12), HudPaper);
        ++Pen.Layer;
    }

    // ------------------------------------------------ Справа: оружие
    auto Right = [&](const FString& Text, float R, float T, const FSlateFontInfo& F, FColor Col) { const FPoint M = FPen::Measure(Text, F); Pen.Text(Text, {R - M.X, T}, F, Col); return R - M.X; };
    const float RX = Size.X - 48 * S;
    if (W && !bDead && !bRides)
    {
        const FObolonWeaponInstance* Item = A->GetItem();
        float T = Size.Y - 64 * S;
        const float NameLeft = Right(W->DisplayName.ToString(), RX, T, Font(14), HudPaper);
        if (Item)
        {
            // Состояние: короткая полоска, цвет — только о состоянии.
            const FColor Col = ObolonWeaponText::WearColor(Item->GetWear()).ToFColor(true);
            Bar(Pen, {NameLeft - 78 * S, T + 9 * S}, {60 * S, 6 * S}, Item->Durability / 100, 0, Col, S * .7f);
            // При осмотре — и словами.
            if (const float Peek = P->CameraArm->GetPeek(); Peek > .02f)
            {
                TGuardValue<float> Guard(Pen.Alpha, Pen.Alpha * Peek);
                Right(FString::Printf(TEXT("Состояние: %s, %.0f%%"), *ObolonWeaponText::Wear(Item->GetWear()).ToString().ToLower(), Item->Durability), RX, T + 25 * S, Font(13), Col);
            }
        }
        T -= 58 * S;
        float Left = RX;
        if (A->IsGun())
        {
            const int32 Ammo = A->GetAmmo(), Full = A->GetRuntime().MagazineSize;
            const bool bLow = Ammo * 4 <= Full;
            Left = Right(FString::Printf(TEXT(" / %d"), A->GetReserve()), RX, T + 20 * S, Font(17), A->GetReserve() > 0 ? FColor(0xCF, 0xC6, 0xB2) : HudRed);
            Left = Right(FString::FromInt(Ammo), Left, T, Font(33), bLow ? HudRed : HudPaper);
        }
        else if (A->IsThrown())
        {
            Left = Right(FString::Printf(TEXT("×%d"), P->Throwing->GetCount(W)), RX, T, Font(30), HudPaper);
            if (const int32 N = P->Throwing->CountCharges()) Right(FString::Printf(TEXT("R — подорвать (%d)"), N), RX, T - 34 * S, Font(14), HudAmber);
        }
        if (Icon)
        {
            const FPoint Pic(190 * S, 95 * S);
            FSlateDrawElement::MakeBox(Out_, Pen.Layer++, G.ToPaintGeometry(Pic, FSlateLayoutTransform(FPoint(Left - Pic.X - 16 * S, T - 22 * S))), Icon, ESlateDrawEffect::None, FLinearColor(1, 1, 1, .95f * Pen.Alpha));
        }
        if (ThrownIcon)
        {
            const FPoint Pic(76 * S, 38 * S), At(RX - 118 * S, T - 48 * S);
            FSlateDrawElement::MakeBox(Out_, Pen.Layer++, G.ToPaintGeometry(Pic, FSlateLayoutTransform(At)), ThrownIcon, ESlateDrawEffect::None, FLinearColor(1, 1, 1, .85f * Pen.Alpha));
            Right(FString::Printf(TEXT("×%d"), ThrownCount), RX, At.Y + 8 * S, Font(13), HudPaper);
        }
    }

    // ------------------------------------------------ Сверху: обнаружение
    if (const auto* Stealth = World->GetSubsystem<UObolonStealthSubsystem>(); Stealth && !bDead)
    {
        const float Seen_ = Stealth->GetDetection() / 100;
        const EObolonAlert Alert = Stealth->GetAlert();
        const bool bHide = P->bIsCrouched && !bRides;
        if (Seen_ > .02f || Alert != EObolonAlert::Calm || bHide)
        {
            const FPoint At(C.X, 104 * S);
            const FColor Col = Alert == EObolonAlert::Alarmed ? HudRed : Alert == EObolonAlert::Searching ? FColor(0xE0, 0x74, 0x24) : Seen_ > .02f ? HudAmber : FColor(0xB9, 0xB4, 0xA6);
            // Глаз: веки раскрываются вместе с уверенностью наблюдателя, зрачок — насколько героя сейчас видно.
            const float Open = FMath::Lerp(7.f, 17.f, FMath::Max(Seen_, Alert >= EObolonAlert::Searching ? .8f : 0.f)) * S, Wide = 34 * S;
            TArray<FPoint> Lid, Back;
            for (int32 K = 0; K <= 12; ++K) { const float U = K / 12.f; Lid.Add(At + FPoint(FMath::Lerp(-Wide, Wide, U), -Open * FMath::Sin(U * UE_PI))); }
            for (int32 K = 12; K >= 0; --K) { const float U = K / 12.f; Lid.Add(At + FPoint(FMath::Lerp(-Wide, Wide, U), Open * FMath::Sin(U * UE_PI))); }
            Pen.Fill(Lid, HudInk, .78f);
            Pen.Line(Lid, HudInk, 7 * S, true, .8f);
            ++Pen.Layer;
            Pen.Line(Lid, Col, 3 * S, true);
            const float Pupil = FMath::Lerp(2.f, 7.5f, P->Stealth->GetVisibility() / 100) * S;
            TArray<FPoint> Dot;
            for (int32 K = 0; K < 12; ++K) Dot.Add(At + Around(30 * K) * FMath::Min(Pupil, Open * .8f));
            Pen.Fill(Dot, Col);
            if (Seen_ > .02f) Arc(Pen, At, 46 * S, -90, -90 + 180 * FMath::Min(1.f, Seen_), Col, 4 * S);
            ++Pen.Layer;
            const TCHAR* Word = Alert == EObolonAlert::Alarmed ? TEXT("Тревога") : Alert == EObolonAlert::Searching ? TEXT("Ищут") : Alert == EObolonAlert::Curious ? TEXT("Насторожились") : nullptr;
            if (Word) { const auto F = Font(13); Pen.Text(Word, At + FPoint(-FPen::Measure(Word, F).X / 2, 22 * S), F, Col); }
        }
    }

    if (bDead || bWheel || P->Mount->IsWatchingFall()) return Pen.Layer;

    // ------------------------------------------------ Бросок сигареты: тонкая дуга и место, куда упадёт
    if (const UObolonSmokingComponent* Smoke = P->Smoking; Smoke->bIsAimingCigaretteThrow && Smoke->GetPath().Num() > 1)
    {
        const APlayerController* PC = Cast<APlayerController>(P->GetController());
        int32 VX = 0, VY = 0;
        if (PC) PC->GetViewportSize(VX, VY);
        auto On = [&](const FVector& World_, FPoint& Out)
        {
            FVector2D Q;
            if (VX <= 0 || VY <= 0 || !UGameplayStatics::ProjectWorldToScreen(PC, World_, Q, true)) return false;
            Out = FPoint(float(Q.X) / VX * Size.X, float(Q.Y) / VY * Size.Y);
            return true;
        };
        const FColor Col = Smoke->IsOnEnemy() ? HudRed : HudPaper;
        const TArray<FVector>& Path = Smoke->GetPath();
        TArray<FPoint> Arch;
        FPoint Q;
        for (int32 K = 1; K < Path.Num(); ++K) if (On(Path[K], Q)) Arch.Add(Q);
        if (Arch.Num() > 1) { Pen.Line(Arch, HudInk, 4.5f * S, false, .35f); ++Pen.Layer; Pen.Line(Arch, Col, 2 * S, false, .65f); ++Pen.Layer; }
        const FHitResult& Hit = Smoke->GetTarget();
        if (Hit.bBlockingHit)
        {
            // Кружок лежит на поверхности: на стене он стоит, на земле — лежит.
            const FVector N = Hit.ImpactNormal.GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector), A1 = (FMath::Abs(N.Z) > .9 ? FVector::ForwardVector : FVector::UpVector).Cross(N).GetSafeNormal(), B1 = N.Cross(A1);
            TArray<FPoint> Ring;
            for (int32 K = 0; K < 18; ++K) { const double T = K * UE_TWO_PI / 18; if (On(Hit.ImpactPoint + N + (A1 * FMath::Cos(T) + B1 * FMath::Sin(T)) * 11, Q)) Ring.Add(Q); }
            if (Ring.Num() == 18) { Pen.Line(Ring, HudInk, 4.5f * S, true, .4f); ++Pen.Layer; Pen.Line(Ring, Col, 2 * S, true, .85f); ++Pen.Layer; }
        }
    }

    // ------------------------------------------------ Откуда попали
    const float ViewYaw = P->GetViewRotation().Yaw;
    for (const FObolonDamageReport& R : P->Combat->GetRecent())
    {
        const float Age = Now - R.Time;
        if (Age > HurtTime || R.Direction.IsNearlyZero() || R.Kind == EObolonDamageKind::Bleeding || R.Kind == EObolonDamageKind::Fall) continue;
        const float K = 1 - FMath::Square(Age / HurtTime), Angle = FRotator::NormalizeAxis((-R.Direction).Rotation().Yaw - ViewYaw), Half = 13 + FMath::Min(14.f, R.Final * .5f);
        const FColor Col = R.bBlocked || R.Final <= 0 ? FColor(0x9F, 0xB4, 0xC4) : HudRed;
        Arc(Pen, C, 176 * S, Angle - Half - 1.5f, Angle + Half + 1.5f, HudInk, 15 * S, .55f * K);
        ++Pen.Layer;
        Arc(Pen, C, 176 * S, Angle - Half, Angle + Half, Col, 9 * S, K);
        const FPoint Way = Around(Angle), Side(-Way.Y, Way.X);
        Pen.Fill({C + Way * 202 * S, C + Way * 184 * S + Side * 11 * S, C + Way * 184 * S - Side * 11 * S}, Col, K);
        ++Pen.Layer;
    }

    // ------------------------------------------------ Прицел
    // Рассматривает оружие — целиться не во что.
    if (const float Peek = P->CameraArm->GetPeek(); W && !bRides && Peek < .98f)
    {
        TGuardValue<float> Guard(Pen.Alpha, Pen.Alpha * (1 - Peek));
        const float Half = FMath::Tan(FMath::DegreesToRadians(P->Camera->FieldOfView / 2)), Aim = A->GetAimAlpha();
        const FObolonHitMark& Mark = A->GetHitMark();
        const float Age = Now - Mark.Time;
        const bool bBarred = A->IsFireBarred(), bGun = A->IsGun();
        const bool bScope = bGun && A->GetRuntime().bScope && Aim > .7f;
        const float Kick = Age < .14f ? 5 * S * (1 - Age / .14f) : 0; // прицел вздрагивает от попадания
        const float Gap = FMath::Max(3 * S, FMath::Tan(FMath::DegreesToRadians(A->GetSpread())) / Half * Size.X / 2) + Kick;
        const FColor White = Age < .14f ? (Mark.bKill ? HudRed : FColor(0xFF, 0xD8, 0x8A)) : FColor::White;
        auto Stroke = [&](FPoint From, FPoint To, FColor Col, float Width, float Alpha)
        {
            Pen.Line({From, To}, HudInk, Width + 2.5f * S, false, .65f * Alpha);
            ++Pen.Layer;
            Pen.Line({From, To}, Col, Width, false, Alpha);
        };
        if (bScope)
        {
            // Оптика: тёмное кольцо и тонкая сетка. Герой остаётся в кадре — игра от третьего лица.
            const float K = (Aim - .7f) / .3f, R0 = 300 * S;
            TArray<FPoint> Ring;
            for (int32 I = 0; I <= 48; ++I) Ring.Add(C + Around(7.5f * I) * (R0 + 26 * S));
            Pen.Line(Ring, HudInk, 52 * S, false, .5f * K);
            Ring.Reset();
            for (int32 I = 0; I <= 48; ++I) Ring.Add(C + Around(7.5f * I) * R0);
            Pen.Line(Ring, HudInk, 5 * S, false, .95f * K);
            ++Pen.Layer;
            for (int32 I = 0; I < 4; ++I)
            {
                const FPoint D = Around(90.f * I), Q(-D.Y, D.X);
                Pen.Line({C + D * 14 * S, C + D * R0}, HudInk, 1.6f * S, false, .9f * K);
                Pen.Line({C + D * 150 * S, C + D * R0}, HudInk, 5 * S, false, .9f * K);
                if (I != 0) for (int32 N = 1; N <= 3; ++N) Pen.Line({C + D * (34 * N) * S - Q * 5 * S, C + D * (34 * N) * S + Q * 5 * S}, HudInk, 1.6f * S, false, .9f * K);
            }
            ++Pen.Layer;
        }
        Pen.Box(C - FPoint(2.5f, 2.5f) * S, FPoint(5, 5) * S, HudInk, .7f);
        ++Pen.Layer;
        Pen.Box(C - FPoint(1.5f, 1.5f) * S, FPoint(3, 3) * S, bScope ? HudRed : White, .95f);
        const float Show = (P->IsSprinting() || bBarred ? .35f : .9f) * (1 - Aim);
        if (bGun && Show > .02f)
        {
            if (W->WeaponCategory == EObolonWeaponCategory::Shotgun)
                for (int32 I = 0; I < 4; ++I) { Arc(Pen, C, Gap, 90 * I + 18, 90 * I + 72, HudInk, 5 * S, .6f * Show); ++Pen.Layer; Arc(Pen, C, Gap, 90 * I + 20, 90 * I + 70, White, 2.4f * S, Show); }
            else
                for (int32 I = 0; I < 4; ++I) Stroke(C + Around(90.f * I) * Gap, C + Around(90.f * I) * (Gap + 10 * S), White, 2.4f * S, Show);
        }
        if (bBarred)
        {
            // Животное под прицелом: перечёркнутый круг, выстрела не будет.
            Arc(Pen, C, 17 * S, 0, 360, HudInk, 7 * S, .65f);
            ++Pen.Layer;
            Arc(Pen, C, 17 * S, 0, 360, HudRed, 3.5f * S);
            Stroke(C + FPoint(-12, 12) * S, C + FPoint(12, -12) * S, HudRed, 3.5f * S, 1);
        }
        if (bBlocked)
        {
            Stroke(BlockedAt + FPoint(-7, -7) * S, BlockedAt + FPoint(7, 7) * S, HudAmber, 3 * S, 1);
            Stroke(BlockedAt + FPoint(-7, 7) * S, BlockedAt + FPoint(7, -7) * S, HudAmber, 3 * S, 1);
        }
        // Отметка попадания: белая, в голову жёлтая, последний выстрел красный.
        if (const float Life = Mark.bKill ? .4f : .22f; Age < Life)
        {
            const FColor Col = Mark.bKill ? FColor(0xFF, 0x3A, 0x28) : Mark.bHead ? FColor(0xFF, 0xD2, 0x3C) : FColor::White;
            const float K = 1 - FMath::Square(Age / Life), In = (Mark.bKill ? 10 : 7) * S + 5 * S * Age / Life, Out = In + (Mark.bHead || Mark.bKill ? 13 : 9) * S;
            for (int32 I : {-1, 1}) for (int32 J : {-1, 1}) Stroke(C + FPoint(I * In, J * In), C + FPoint(I * Out, J * Out), Col, 3 * S, K);
        }
        ++Pen.Layer;
    }

    // ------------------------------------------------ Кольцо дела: перезарядка, лечение
    const bool bHeal = P->Medicine->IsBusy();
    const float Work = P->GetCaring() ? P->GetCaring()->GetShare() : -1; // ремонт и заправка машины
    if (bHeal || Work >= 0 || A->IsReloading())
    {
        const float Share = bHeal ? P->Medicine->GetProgress() : Work >= 0 ? Work : A->GetReloadProgress();
        const FColor Col = bHeal ? HudGreen : HudPaper;
        Arc(Pen, C, 40 * S, 0, 360, HudInk, 8 * S, .5f);
        ++Pen.Layer;
        Arc(Pen, C, 40 * S, 0, 360 * FMath::Max(.01f, Share), Col, 4.5f * S);
        ++Pen.Layer;
        if (bHeal)
        {
            const FString Name = ObolonText::Item(P->Medicine->GetCurrent()).ToString();
            const auto F = Font(14);
            Pen.Text(Name, C + FPoint(-FPen::Measure(Name, F).X / 2, 52 * S), F, Col);
        }
    }

    // ------------------------------------------------ Сообщение
    if (Now < NoteUntil && !NoteText.IsEmpty())
    {
        const float K = FMath::Min(1.f, FMath::Min(float(Now - NoteFrom) * 8, float(NoteUntil - Now) * 3));
        const auto F = Font(16);
        const FPoint M = FPen::Measure(NoteText, F), At(C.X - M.X / 2, C.Y + 150 * S);
        FPen Soft{Out_, G, Pen.Layer, Pen.Alpha * K};
        Soft.Fill(Shard(At - FPoint(20, 8) * S, M + FPoint(40, 16) * S, 11 * S), HudInk, .8f);
        ++Soft.Layer;
        Soft.Text(NoteText, At, F, NoteColor.ToFColor(true));
        Pen.Layer = Soft.Layer + 1;
    }
    return Pen.Layer;
}
