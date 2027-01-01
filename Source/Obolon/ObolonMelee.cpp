#include "ObolonMelee.h"
#include "ObolonCombat.h"
#include "ObolonFx.h"
#include "ObolonMountable.h"
#include "ObolonStats.h"
#include "ObolonStatusEffects.h"
#include "ObolonStealth.h"
#include "ObolonWeapon.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

using ObolonRider::EBlow;

UObolonMeleeComponent::UObolonMeleeComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UObolonMeleeComponent::BeginPlay()
{
    Super::BeginPlay();
    Arsenal = GetOwner()->FindComponentByClass<UObolonArsenal>();
    Stats = GetOwner()->FindComponentByClass<UObolonStats>();
    if (UObolonCombatComponent* C = UObolonCombatComponent::Of(GetOwner()))
    {
        C->OnDamaged.AddDynamic(this, &UObolonMeleeComponent::Hurt);
        C->Guard = [this](FObolonStrike& S, float& Scale) { return Block(S, Scale); };
    }
}

void UObolonMeleeComponent::Press()
{
    if (!Arsenal || !Arsenal->IsMelee() || Arsenal->IsBlocked()) return;
    bHeld = true;
    bSpent = false;
    HeldFor = 0;
    SetComponentTickEnabled(true);
}

void UObolonMeleeComponent::Release()
{
    if (bHeld && !bSpent) Strike(false);
    bHeld = false;
}

bool UObolonMeleeComponent::Strike(bool bHard)
{
    if (!Arsenal || !Arsenal->IsMelee() || Arsenal->IsBlocked() || Arsenal->GetEquipLeft() > 0 || (Stats && Stats->IsDead())) return false;
    const auto* Effects = GetOwner()->FindComponentByClass<UObolonStatusEffectComponent>();
    if (Effects && Effects->IsStunned()) return false;
    if (IsStriking())
    {
        // Следующий удар серии заказан заранее: начнётся, когда этот пройдёт цель.
        if (GetBlowAt() > .3f) Queue = bHard ? 2 : 1;
        return false;
    }
    Weapon = Arsenal->GetWeapon();
    const FObolonMeleeStats& M = Weapon->Melee;
    const double Now = GetWorld()->GetTimeSeconds();
    Combo = !bHard && M.Combo > 1 && Now - EndedAt < ComboTime ? (Combo + 1) % M.Combo : 0;
    bHeavy = bHard;
    const bool bFists = Weapon->WeaponCategory == EObolonWeaponCategory::Fists;
    Power = bHeavy ? M.HeavyScale : Combo == M.Combo - 1 && M.Combo > 1 ? 1.25f : 1;
    if (bFists) Blow = bHeavy ? EBlow::PunchHeavy : Combo == 0 ? EBlow::PunchRight : Combo == 1 ? EBlow::PunchLeft : EBlow::PunchHeavy;
    else if (bHeavy) Blow = M.bThrust ? EBlow::Thrust : EBlow::Heavy;
    else Blow = Combo == 0 ? (M.bThrust ? EBlow::Thrust : EBlow::SlashRight) : Combo == 1 ? EBlow::SlashLeft : M.bThrust ? EBlow::SlashRight : EBlow::Thrust;
    Full = bHeavy ? M.HeavyTime : M.LightTime;
    // Без сил бить можно, но медленно и слабо.
    if (Stats && !Stats->SpendStamina(bHeavy ? M.HeavyStamina : M.LightStamina)) { Power *= .55f; Full *= 1.4f; }
    Time = 0;
    Queue = 0;
    bSwept = bWall = false;
    Done.Reset();
    Aim = FindAim();
    ++Strikes;
    if (Weapon->SoundSet) AObolonFx::Get(this)->Play(Weapon->SoundSet->Action, GetOwner()->GetActorLocation(), bHeavy ? .8f : .55f);
    ObolonNoise::Make(GetOwner(), GetOwner()->GetActorLocation(), 20);
    SetComponentTickEnabled(true);
    return true;
}

bool UObolonMeleeComponent::Butt()
{
    const UObolonWeapon* W = Arsenal ? Arsenal->GetWeapon() : nullptr;
    if (!W || !W->IsGun() || W->GetAnim().Hold >= EObolonHold::Pistol || Arsenal->IsBlocked() || Arsenal->IsReloading() || Arsenal->GetEquipLeft() > 0 || IsStriking() || (Stats && Stats->IsDead())) return false;
    const auto* Effects = GetOwner()->FindComponentByClass<UObolonStatusEffectComponent>();
    if (Effects && Effects->IsStunned()) return false;
    Weapon = Arsenal->GetWeapon();
    Arsenal->SetTrigger(false);
    Blow = EBlow::Butt;
    Full = ButtTime;
    Power = 1;
    Combo = Queue = 0;
    Time = 0;
    bHeavy = true;
    bSwept = bWall = false;
    Done.Reset();
    Aim = FindAim();
    ++Strikes;
    if (const UObolonWeapon* Fists = UObolonGearLibrary::Get()->FindWeapon(TEXT("Fists")); Fists && Fists->SoundSet) AObolonFx::Get(this)->Play(Fists->SoundSet->Action, GetOwner()->GetActorLocation(), .8f);
    ObolonNoise::Make(GetOwner(), GetOwner()->GetActorLocation(), 20);
    SetComponentTickEnabled(true);
    return true;
}

AActor* UObolonMeleeComponent::FindAim() const
{
    const APawn* Pawn = Cast<APawn>(GetOwner());
    if (!Pawn || StepRange <= 0) return nullptr;
    const FVector From = Pawn->GetActorLocation(), Look = Pawn->GetControlRotation().Vector().GetSafeNormal2D();
    TArray<FOverlapResult> Near;
    GetWorld()->OverlapMultiByObjectType(Near, From, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(StepRange), FCollisionQueryParams(SCENE_QUERY_STAT(ObolonMeleeAim), false, Pawn));
    AActor* Best = nullptr;
    double Most = .82; // около 35° от взгляда
    for (const FOverlapResult& O : Near)
    {
        AActor* A = O.GetActor();
        const UObolonStats* Life = A ? A->FindComponentByClass<UObolonStats>() : nullptr;
        if (!Life || Life->IsDead() || FMath::Abs(A->GetActorLocation().Z - From.Z) > 70) continue;
        const double Dot = (A->GetActorLocation() - From).GetSafeNormal2D() | Look;
        if (Dot > Most && ObolonCombat::IsClear(GetWorld(), From + FVector(0, 0, 45), A->GetActorLocation() + FVector(0, 0, 30), Pawn, A)) { Most = Dot; Best = A; }
    }
    return Best;
}

void UObolonMeleeComponent::SetBlock(bool bOn) { bBlock = bOn; }
bool UObolonMeleeComponent::IsBlocking() const { return bBlock && !IsStriking() && Arsenal && Arsenal->IsMelee() && !Arsenal->IsBlocked() && Arsenal->GetEquipLeft() <= 0; }
bool UObolonMeleeComponent::IsReady() const { return Arsenal && Arsenal->IsMelee() && (IsStriking() || IsBlocking() || bHeld || GetWorld()->GetTimeSeconds() - EndedAt < 1.6); }

void UObolonMeleeComponent::Cancel()
{
    if (IsStriking()) EndedAt = GetWorld()->GetTimeSeconds();
    Blow = EBlow::None;
    bHeld = false;
    Queue = 0;
}

void UObolonMeleeComponent::Hurt(const FObolonDamageReport& R)
{
    if (R.bKill || (IsStriking() && GetBlowAt() < .3f && R.Final >= InterruptDamage && R.Kind != EObolonDamageKind::Bleeding)) Cancel();
}

// Блок держит удары спереди и стоит выносливости. Пули он не останавливает.
bool UObolonMeleeComponent::Block(FObolonStrike& S, float& Scale)
{
    if (S.Kind != EObolonDamageKind::Blade && S.Kind != EObolonDamageKind::Blunt) return false;
    if ((GetOwner()->GetActorForwardVector() | S.Direction.GetSafeNormal2D()) > -.35) return false;
    if (GunParry > 0 && Arsenal && Arsenal->GetWeapon() && Arsenal->GetWeapon()->IsGun() && !Arsenal->IsBlocked() && Arsenal->GetEquipLeft() <= 0 && !(Stats && Stats->IsDead()))
    {
        const auto* Effects = GetOwner()->FindComponentByClass<UObolonStatusEffectComponent>();
        if (Effects && Effects->IsStunned()) return false;
        Scale = 1 - GunParry;
        S.Stun = 0;
        AObolonFx::Get(this)->Knock(EObolonSurface::Metal, GetOwner()->GetActorLocation(), .5f);
        return true;
    }
    if (!IsBlocking()) return false;
    const float Hold = Arsenal->GetWeapon()->Melee.Block;
    if (Stats && !Stats->SpendStamina(S.Damage * .7f))
    {
        // Сил нет: руки отбросило.
        bBlock = false;
        Scale = 1 - Hold * .5f;
        S.Stun = FMath::Max(S.Stun, .7f);
        return true;
    }
    Scale = 1 - Hold;
    S.Bleed = 0;
    S.Stun = 0;
    AObolonFx::Get(this)->Knock(Arsenal->GetWeapon()->WeaponCategory == EObolonWeaponCategory::Fists ? EObolonSurface::Flesh : EObolonSurface::Metal, GetOwner()->GetActorLocation(), .6f);
    return true;
}

void UObolonMeleeComponent::Sweep(const FVector& From, const FVector& To)
{
    const float At = GetBlowAt();
    if (!IsStriking() || At < .28f || At > .66f) { bSwept = false; return; }
    // Клинок — от кулака до острия; у кулака это одна точка.
    const FVector Now[2] = {From, To};
    if (!bSwept) { bSwept = true; Was[0] = From; Was[1] = To; return; }
    AActor* Owner = GetOwner();
    APawn* Pawn = Cast<APawn>(Owner);
    AObolonFx* Fx = AObolonFx::Get(this);
    const FObolonMeleeStats& M = Weapon->Melee;
    const bool bButt = Blow == EBlow::Butt;
    const int32 Points = FVector::Dist(From, To) > 10 ? 4 : 1;
    for (int32 I = 0; I < Points; ++I)
    {
        const double T = Points > 1 ? double(I) / (Points - 1) : 1;
        const FVector A = FMath::Lerp(Was[0], Was[1], T), B = FMath::Lerp(Now[0], Now[1], T);
        FHitResult Hit;
        if (FVector::DistSquared(A, B) < .25 || !ObolonCombat::Trace(GetWorld(), Hit, A, B, Owner, bButt ? 8 : M.Radius)) continue;
        AActor* Target = Hit.GetActor();
        if (!Target || Done.Contains(Target)) continue;
        const UObolonStats* Life = Target->FindComponentByClass<UObolonStats>();
        if (const IObolonMountable* Ride = Cast<IObolonMountable>(Target); Ride && Ride->GetKind() == EObolonMountKind::Horse) { Done.Add(Target); continue; }
        FObolonBlow What{bButt || Weapon->WeaponCategory == EObolonWeaponCategory::Fists ? EObolonDamageKind::Blunt : EObolonDamageKind::Blade};
        What.bHeavy = bButt || bHeavy;
        What.Way = (B - A).GetSafeNormal();
        // За стеной не достать: кулак мог пройти сквозь тонкий угол.
        if (Life && !ObolonCombat::IsClear(GetWorld(), Owner->GetActorLocation() + FVector(0, 0, 45), Hit.ImpactPoint, Owner, Target)) continue;
        if (!Life)
        {
            if (bWall) continue;
            bWall = true;
            Fx->Impact(Hit, What, false, true);
            ObolonNoise::Make(Owner, Hit.ImpactPoint, 35);
            continue;
        }
        Done.Add(Target);
        if (Life->IsDead()) continue;
        const bool bFists = Weapon->WeaponCategory == EObolonWeaponCategory::Fists;
        FObolonStrike S;
        S.Damage = bButt ? ButtDamage : Arsenal->GetRuntime().Damage * Power;
        S.Kind = bFists || bButt ? EObolonDamageKind::Blunt : EObolonDamageKind::Blade;
        S.HeadMultiplier = bButt ? 1.3f : Weapon->HeadMultiplier;
        S.Hit = Hit;
        S.Direction = (Pawn ? Pawn->GetControlRotation().Vector().GetSafeNormal2D() : Owner->GetActorForwardVector()) + (B - A).GetSafeNormal() * .3;
        S.Direction.Normalize();
        S.SourceID = Weapon->GetWeaponID();
        S.Bleed = bButt ? 0 : M.Bleed * (bHeavy ? 1.6f : 1);
        S.Stun = bButt ? ButtStun : bFists && (bHeavy || Combo == 2) ? .8f : 0;
        S.Push = bHeavy ? 1.8f : 1;
        const UObolonWeapon* Voice = bButt ? UObolonGearLibrary::Get()->FindWeapon(TEXT("Fists")) : Weapon.Get();
        Fx->Play(Voice && Voice->SoundSet ? Voice->SoundSet->Strike.Get() : nullptr, Hit.ImpactPoint, bHeavy ? 1 : .8f);
        ObolonCombat::Deliver(Target, S, Owner);
        // Приклад отбрасывает: у бьющего появляется место для выстрела.
        if (bButt && !Life->IsDead()) if (const ACharacter* Man = Cast<ACharacter>(Target); Man && Man->GetCharacterMovement()->IsMovingOnGround()) Man->GetCharacterMovement()->AddImpulse(S.Direction.GetSafeNormal2D() * ButtPush, true);
        ObolonNoise::Make(Owner, Hit.ImpactPoint, 35);
        ++Hits;
        const UObolonCombatComponent* Body = UObolonCombatComponent::Of(Target);
        const bool bArmor = Body && Body->GetLast().Absorbed > 0;
        Fx->Impact(Hit, What, true, bArmor, bArmor);
        Arsenal->MarkHit(Body && Body->GetLast().Zone == EObolonHitZone::Head, Life->IsDead());
        Arsenal->SpendDurability(Weapon->DurabilityCost * (bHeavy ? 2 : 1));
    }
    Was[0] = Now[0];
    Was[1] = Now[1];
}

void UObolonMeleeComponent::TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn)
{
    Super::TickComponent(Dt, Type, Fn);
    if (bHeld && !bSpent && (HeldFor += Dt) >= HoldTime) { bSpent = true; Strike(true); }
    if (IsStriking())
    {
        if (!Arsenal || Arsenal->GetWeapon() != Weapon) { Cancel(); return; }
        Time += Dt;
        // Полшага к цели обычным движением: стены, склоны и сетка путей действуют как всегда.
        if (const AActor* To = Aim.Get(); To && GetBlowAt() < .6f)
        {
            const FVector Way = To->GetActorLocation() - GetOwner()->GetActorLocation();
            if (Way.Size2D() > StepStop) if (APawn* Pawn = Cast<APawn>(GetOwner())) Pawn->AddMovementInput(Way.GetSafeNormal2D(), 1);
        }
        // Заказанный удар начинается сразу после проводки этого.
        if (Time >= Full * (Queue ? .72f : 1))
        {
            const int32 Next = Queue;
            Blow = EBlow::None;
            EndedAt = GetWorld()->GetTimeSeconds();
            if (Next) Strike(Next == 2);
        }
    }
    else if (!bHeld) SetComponentTickEnabled(false);
}
