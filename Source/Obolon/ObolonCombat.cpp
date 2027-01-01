#include "ObolonCombat.h"
#include "ObolonEquipment.h"
#include "ObolonInteract.h"
#include "ObolonMount.h"
#include "ObolonSmoking.h"
#include "ObolonStats.h"
#include "ObolonStatusEffects.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"

// ---------------------------------------------------------------- Зоны

UObolonHitZones::UObolonHitZones()
{
    using Z = EObolonHitZone;
    auto Put = [this](Z Zone, std::initializer_list<const TCHAR*> Names) { for (const TCHAR* N : Names) Bones.Add(N, Zone); };
    Put(Z::Head, {TEXT("head"), TEXT("jaw"), TEXT("lid_top_l"), TEXT("lid_top_r")});
    Put(Z::Neck, {TEXT("neck_01"), TEXT("neck_02")});
    Put(Z::Chest, {TEXT("spine_03"), TEXT("spine_04"), TEXT("spine_05"), TEXT("clavicle_l"), TEXT("clavicle_r")});
    Put(Z::Abdomen, {TEXT("spine_01"), TEXT("spine_02")});
    Put(Z::Pelvis, {TEXT("pelvis")});
    Put(Z::LeftArm, {TEXT("upperarm_l"), TEXT("lowerarm_l")});
    Put(Z::RightArm, {TEXT("upperarm_r"), TEXT("lowerarm_r")});
    Put(Z::LeftLeg, {TEXT("thigh_l"), TEXT("calf_l")});
    Put(Z::RightLeg, {TEXT("thigh_r"), TEXT("calf_r")});
    Put(Z::Hands, {TEXT("hand_l"), TEXT("hand_r"), TEXT("thumb_01_l"), TEXT("thumb_01_r"), TEXT("index_01_l"), TEXT("index_01_r"), TEXT("middle_01_l"), TEXT("middle_01_r")});
    Put(Z::Feet, {TEXT("foot_l"), TEXT("foot_r"), TEXT("ball_l"), TEXT("ball_r")});
    Tags = {{TEXT("Head"), Z::Head}, {TEXT("Chest"), Z::Chest}, {TEXT("Leg"), Z::LeftLeg}, {TEXT("Arm"), Z::LeftArm}};
    Multipliers = {{Z::Head, 2.f}, {Z::Neck, 1.5f}, {Z::Chest, 1.f}, {Z::Abdomen, .9f}, {Z::Pelvis, .85f}, {Z::LeftArm, .6f}, {Z::RightArm, .6f},
        {Z::LeftLeg, .65f}, {Z::RightLeg, .65f}, {Z::Hands, .45f}, {Z::Feet, .45f}, {Z::Unknown, 1.f}};
    // Тело SK_Rider: рост 182 см, X вперёд, Z вверх.
    auto Capsule = [this](const TCHAR* Bone, const TCHAR* Next, float R, const FVector& Shift = FVector(0.), const FVector& Tip = FVector(0.))
    {
        FObolonHitBody& B = Bodies.AddDefaulted_GetRef();
        B.Bone = Bone;
        B.Next = Next;
        B.Radius = R;
        B.Shift = Shift;
        B.Tip = Tip;
    };
    Capsule(TEXT("head"), TEXT(""), 10.5f, FVector(2, 0, 5), FVector(2, 0, 13));
    Capsule(TEXT("neck_01"), TEXT("head"), 6);
    for (const float Side : {-6.f, 6.f})
    {
        Capsule(TEXT("spine_03"), TEXT("neck_01"), 16, FVector(0, Side, 0));
        Bodies.Last().Cap = 1;
    }
    Capsule(TEXT("spine_01"), TEXT("spine_03"), 15);
    Bodies.Last().Cap = 6;
    Capsule(TEXT("pelvis"), TEXT(""), 15, FVector(0, -5, -2), FVector(0, 5, -2));
    for (const TCHAR* S : {TEXT("_l"), TEXT("_r")})
    {
        auto Name = [S](const TCHAR* N) { return FString(N) + S; };
        Capsule(*Name(TEXT("upperarm")), *Name(TEXT("lowerarm")), 6.5f);
        Capsule(*Name(TEXT("lowerarm")), *Name(TEXT("hand")), 5.5f);
        Capsule(*Name(TEXT("hand")), *Name(TEXT("middle_01")), 5);
        Capsule(*Name(TEXT("thigh")), *Name(TEXT("calf")), 9);
        Capsule(*Name(TEXT("calf")), *Name(TEXT("foot")), 7);
        Capsule(*Name(TEXT("foot")), *Name(TEXT("ball")), 6);
    }
}

EObolonHitZone UObolonHitZones::FindBone(FName Bone) const
{
    if (Bone.IsNone()) return EObolonHitZone::Unknown;
    if (const EObolonHitZone* Z = Bones.Find(Bone)) return *Z;
    // thumb_02_l, twist-кости и прочие: самое длинное совпадение начала имени, сторона та же.
    const FString Name = Bone.ToString();
    EObolonHitZone Best = EObolonHitZone::Unknown;
    int32 Longest = 3;
    for (const auto& P : Bones)
    {
        const FString Key = P.Key.ToString();
        int32 Same = 0;
        while (Same < Key.Len() && Same < Name.Len() && FChar::ToLower(Key[Same]) == FChar::ToLower(Name[Same])) ++Same;
        const bool bSide = Key.EndsWith(TEXT("_l")) == Name.EndsWith(TEXT("_l")) && Key.EndsWith(TEXT("_r")) == Name.EndsWith(TEXT("_r"));
        if (bSide && Same > Longest) { Longest = Same; Best = P.Value; }
    }
    return Best;
}

EObolonHitZone UObolonHitZones::Find(const FHitResult& Hit) const
{
    if (const EObolonHitZone Z = FindBone(Hit.BoneName); Z != EObolonHitZone::Unknown) return Z;
    if (const UPrimitiveComponent* C = Hit.GetComponent()) for (const FName& Tag : C->ComponentTags) if (const EObolonHitZone* Z = Tags.Find(Tag)) return *Z;
    return EObolonHitZone::Unknown;
}

bool UObolonHitZones::Trace(const UObolonRiderFigure& Figure, const FVector& A, const FVector& B, float Radius, FHitResult& Hit) const
{
    const FVector Line = B - A;
    const double Long = Line.Size();
    if (Long < 1e-3) return false;
    const FVector Dir = Line / Long, Middle = Figure.GetPose().Hips;
    // Грубо: шар вокруг человека.
    if (FMath::PointDistToSegment(Middle, A, B) > 130 + Radius) return false;
    double Best = Long + 1;
    for (const FObolonHitBody& Part : Bodies)
    {
        FTransform From, To;
        if (!Figure.FindBone(Part.Bone, From)) continue;
        const FVector P = From.TransformPositionNoScale(Part.Shift);
        const FVector Q = !Part.Next.IsNone() && Figure.FindBone(Part.Next, To) ? To.GetLocation() + From.TransformVectorNoScale(Part.Shift) : From.TransformPositionNoScale(Part.Tip);
        FVector OnLine, OnBone;
        FMath::SegmentDistToSegmentSafe(A, B, P, Q, OnLine, OnBone);
        const double Reach = Part.Radius + Radius, Off = FVector::Dist(OnLine, OnBone);
        if (Off > Reach) continue;
        double At = FMath::Max(0., ((OnLine - A) | Dir) - FMath::Sqrt(FMath::Max(0., Reach * Reach - Off * Off)));
        const FVector Axis = (Q - P).GetSafeNormal();
        const double Over = ((A + Dir * At - P) | Axis) - FVector::Dist(P, Q) - Part.Cap - Radius;
        const bool bFlat = Over > 0;
        if (bFlat)
        {
            // Вошла в срезанную часть: либо проходит над ней, либо сверху вниз через плоскость среза.
            const double Down = -(Dir | Axis);
            if (Down < 1e-4) continue;
            At += Over / Down;
            if (FMath::PointDistToSegment(A + Dir * At, P, Q) > Reach) continue;
        }
        if (At >= Best) continue;
        Best = At;
        Hit = FHitResult(A, B);
        Hit.bBlockingHit = true;
        Hit.Distance = float(At);
        Hit.Time = float(At / Long);
        Hit.BoneName = Part.Bone;
        Hit.Location = A + Dir * At;
        Hit.Normal = Hit.ImpactNormal = bFlat ? Axis : (Hit.Location - OnBone).GetSafeNormal(UE_SMALL_NUMBER, -Dir);
        Hit.ImpactPoint = Hit.Location - Hit.ImpactNormal * (bFlat ? double(Radius) : FMath::Min(double(Radius), FVector::Dist(Hit.Location, OnBone)));
    }
    return Best <= Long;
}

const UObolonHitZones* UObolonHitZones::GetDefaultZones()
{
    static TWeakObjectPtr<UObolonHitZones> Found;
    static bool bAsked = false;
    if (!Found.IsValid() && !bAsked)
    {
        bAsked = true;
        Found = LoadObject<UObolonHitZones>(nullptr, TEXT("/Game/Weapons/Data/DA_HitZones_Rider.DA_HitZones_Rider"), nullptr, LOAD_NoWarn | LOAD_Quiet);
        if (Found.IsValid()) Found->AddToRoot(); // одна на игру
    }
    return Found.IsValid() ? Found.Get() : GetDefault<UObolonHitZones>();
}

// ---------------------------------------------------------------- Получение урона

UObolonCombatComponent::UObolonCombatComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
    using K = EObolonDamageKind;
    BleedChance = {{K::Bullet, .35f}, {K::Pellet, .08f}, {K::Blade, .5f}, {K::Blast, .3f}, {K::Blunt, 0.f}};
}

void UObolonCombatComponent::BeginPlay()
{
    Super::BeginPlay();
    AActor* Owner = GetOwner();
    Stats = Owner->FindComponentByClass<UObolonStats>();
    Gear = Owner->FindComponentByClass<UObolonEquipmentComponent>();
    Effects = Owner->FindComponentByClass<UObolonStatusEffectComponent>();
    Owner->OnTakeAnyDamage.AddDynamic(this, &UObolonCombatComponent::HandleDamage);
    if (auto* All = GetWorld()->GetSubsystem<UObolonCombatSubsystem>()) All->Bodies.Add(this);
}

void UObolonCombatComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    if (auto* All = GetWorld() ? GetWorld()->GetSubsystem<UObolonCombatSubsystem>() : nullptr) All->Bodies.Remove(this);
    Super::EndPlay(Reason);
}

bool UObolonCombatComponent::IsDead() const { return Stats && Stats->IsDead(); }

void UObolonCombatComponent::Expect(const FObolonStrike& Strike, AActor* By)
{
    Expected = Strike;
    Dealt = 0;
}

float UObolonCombatComponent::TakeExpected()
{
    Expected.Reset();
    return Dealt;
}

// Сюда приходит любой урон движка: и свой удар с подробностями (Expected), и посторонний ApplyDamage из блюпринта.
void UObolonCombatComponent::HandleDamage(AActor*, float Amount, const UDamageType* Type, AController* By, AActor* Causer)
{
    FObolonStrike Strike;
    if (Expected.IsSet()) { Strike = Expected.GetValue(); Expected.Reset(); }
    else Strike.Damage = Amount;
    if (Cast<UDamageType_Cigarette>(Type)) Strike.Kind = EObolonDamageKind::Fixed;
    Receive(MoveTemp(Strike), Causer ? Causer : By ? By->GetPawn() : nullptr);
}

void UObolonCombatComponent::Receive(FObolonStrike Strike, AActor* By)
{
    if (!Stats || Stats->IsDead() || Strike.Damage <= 0) return;
    const double Now = GetWorld()->GetTimeSeconds();
    FObolonDamageReport R;
    R.Kind = Strike.Kind;
    R.Base = Strike.Damage;
    R.Direction = Strike.Direction;
    R.SourceID = Strike.SourceID;
    R.By = By;
    R.Time = Now;
    // 1. Блок.
    float Scale = 1;
    const bool bFixed = Strike.Kind == EObolonDamageKind::Fixed; // ровно столько, сколько задано
    R.bBlocked = !bFixed && Guard && Guard(Strike, Scale);
    // 2. Зона и множитель. Взрыв, падение и кровь бьют по всему телу.
    const UObolonHitZones* Table = GetZones();
    const bool bZoned = Strike.Kind != EObolonDamageKind::Blast && Strike.Kind != EObolonDamageKind::Fall && Strike.Kind != EObolonDamageKind::Bleeding;
    R.Zone = Strike.Zone != EObolonHitZone::Unknown || !bZoned ? Strike.Zone : Table->Find(Strike.Hit);
    R.Multiplier = !bZoned || bFixed ? 1 : R.Zone == EObolonHitZone::Head && Strike.HeadMultiplier > 0 ? Strike.HeadMultiplier : Table->GetMultiplier(R.Zone);
    const float Full = Strike.Damage * R.Multiplier * Scale;
    // 3. Броня: только на своей зоне. Она же изнашивается.
    R.Final = Gear && !bFixed && Strike.Kind != EObolonDamageKind::Bleeding ? Gear->Absorb(R.Zone, Strike.Kind, Full) : Full;
    R.Absorbed = Full - R.Final;
    ++Hits;
    // 4. Здоровье.
    const float Before = Stats->GetHealth();
    Stats->Damage(R.Final);
    Dealt = Before - Stats->GetHealth();
    R.bKill = Stats->IsDead();
    // 5. Последствия.
    if (bEffects && Effects && !bFixed && !R.bKill && R.Final > 0)
    {
        const float* Usual = BleedChance.Find(Strike.Kind);
        const float Chance = Strike.Bleed >= 0 ? Strike.Bleed : Usual ? *Usual : 0.f;
        // Броня, удержавшая больше половины, до крови не пропускает.
        if (Chance > 0 && R.Final > 3 && R.Final > Full * .5f && FMath::FRand() < Chance) Effects->Add(R.Final >= HeavyBleedDamage ? ObolonEffect::HeavyBleeding : ObolonEffect::Bleeding, Strike.SourceID);
        if (Strike.Stun > 0) Effects->Add(ObolonEffect::Stun, Strike.SourceID, Strike.Stun);
        if (LimbPenaltyTime > 0 && bZoned)
        {
            if (R.Zone == EObolonHitZone::LeftLeg || R.Zone == EObolonHitZone::RightLeg || R.Zone == EObolonHitZone::Feet) Effects->Add(ObolonEffect::Slow, Strike.SourceID, LimbPenaltyTime);
            if (R.Zone == EObolonHitZone::LeftArm || R.Zone == EObolonHitZone::RightArm || R.Zone == EObolonHitZone::Hands) Effects->Add(ObolonEffect::Unsteady, Strike.SourceID, LimbPenaltyTime);
        }
    }
    // 6. Реакция тела и события.
    if (Strike.Kind != EObolonDamageKind::Bleeding)
    {
        const FVector Way = Strike.Direction.GetSafeNormal2D();
        Flinch = (GetFlinch() + Way * FMath::Clamp(R.Final / 40 * Strike.Push, .15f, 1.f)).GetClampedToMaxSize(1);
        FlinchAt = Now;
        FlinchZone = R.Zone;
        Recent.RemoveAll([Now](const FObolonDamageReport& Old) { return Now - Old.Time > 3; });
        if (Recent.Num() >= 8) Recent.RemoveAt(0);
        Recent.Add(R);
    }
    Last = R;
    OnDamaged.Broadcast(R);
    if (R.bKill) { ++Deaths; OnKilled.Broadcast(R); }
}

FVector UObolonCombatComponent::GetFlinch() const
{
    const double T = GetWorld()->GetTimeSeconds() - FlinchAt;
    if (T > .6) return FVector::ZeroVector;
    // Быстро толкнуло, медленнее вернулось.
    return Flinch * (T < .06 ? T / .06 : FMath::Square(1 - (T - .06) / .54));
}

// ---------------------------------------------------------------- Общие функции

bool ObolonCombat::Trace(const UWorld* World, FHitResult& Hit, const FVector& A, const FVector& B, const AActor* Ignore, float Radius)
{
    FCollisionQueryParams Q(TEXT("ObolonShot"), true, Ignore);
    Q.bReturnPhysicalMaterial = Q.bReturnFaceIndex = true; // стекло и дверь одной модели различаются по треугольнику
    FHitResult Wall;
    const bool bWall = Radius > 0 ? World->SweepSingleByChannel(Wall, A, B, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(Radius), Q) : World->LineTraceSingleByChannel(Wall, A, B, ECC_Visibility, Q);
    if (bWall) Hit = Wall;
    double Best = bWall ? Wall.Distance : MAX_dbl;
    if (const auto* All = World->GetSubsystem<UObolonCombatSubsystem>())
    {
        for (const auto& Weak : All->Bodies)
        {
            const UObolonCombatComponent* C = Weak.Get();
            FHitResult Man;
            if (!C || !C->Body || C->GetOwner() == Ignore || !C->Body(A, B, Radius, Man) || Man.Distance >= Best) continue;
            Best = Man.Distance;
            Hit = Man;
            Hit.HitObjectHandle = FActorInstanceHandle(C->GetOwner());
            Hit.Component = Cast<UPrimitiveComponent>(C->GetOwner()->GetRootComponent());
        }
    }
    return Best < MAX_dbl;
}

float ObolonCombat::Deliver(AActor* Target, const FObolonStrike& Strike, AActor* By)
{
    if (!IsValid(Target) || Strike.Damage <= 0) return 0;
    const APawn* Pawn = Cast<APawn>(By);
    AController* Who = Pawn ? Pawn->GetController() : nullptr;
    if (UObolonCombatComponent* C = UObolonCombatComponent::Of(Target))
    {
        C->Expect(Strike, By);
        UGameplayStatics::ApplyPointDamage(Target, Strike.Damage, Strike.Direction, Strike.Hit, Who, By, Strike.Kind == EObolonDamageKind::Fixed ? UDamageType_Cigarette::StaticClass() : nullptr);
        return C->TakeExpected();
    }
    // Только статы или совсем посторонний актор: множитель головы больше считать некому.
    const bool bHead = GetDefault<UObolonHitZones>()->Find(Strike.Hit) == EObolonHitZone::Head;
    const UObolonStats* Stats = Target->FindComponentByClass<UObolonStats>();
    const float Before = Stats ? Stats->GetHealth() : 0;
    UGameplayStatics::ApplyPointDamage(Target, Strike.Damage * (bHead && Strike.HeadMultiplier > 0 ? Strike.HeadMultiplier : 1), Strike.Direction, Strike.Hit, Who, By, nullptr);
    return Stats ? Before - Stats->GetHealth() : 0;
}

bool ObolonCombat::IsClear(const UWorld* World, const FVector& From, const FVector& To, const AActor* A, const AActor* B)
{
    FCollisionQueryParams Q(TEXT("ObolonClear"), true, A);
    if (B) Q.AddIgnoredActor(B);
    if (const auto* All = World->GetSubsystem<UObolonCombatSubsystem>())
        for (const auto& C : All->Clouds) if (World->GetTimeSeconds() < C.Until && FMath::PointDistToSegment(C.At, From, To) < C.Radius * .8) return false;
    FHitResult Hit;
    return !World->LineTraceSingleByChannel(Hit, From, To, ECC_Visibility, Q);
}

int32 ObolonCombat::Blast(UWorld* World, const FVector& At, float Damage, float Radius, FName SourceID, AActor* By, float Stun)
{
    const auto* All = World->GetSubsystem<UObolonCombatSubsystem>();
    if (!All) return 0;
    int32 N = 0;
    const TArray<TWeakObjectPtr<UObolonCombatComponent>> Bodies = All->Bodies; // цель может погибнуть и исчезнуть по дороге
    for (const auto& Weak : Bodies)
    {
        UObolonCombatComponent* C = Weak.Get();
        AActor* Who = C ? C->GetOwner() : nullptr;
        if (!Who || C->IsDead() || Who->IsHidden()) continue;
        const FBox Box = Who->GetComponentsBoundingBox(false);
        const FVector Middle = Box.IsValid ? Box.GetCenter() : Who->GetActorLocation();
        const double Off = Box.IsValid ? FMath::Sqrt(Box.ComputeSquaredDistanceToPoint(At)) : FVector::Dist(Middle, At);
        if (Off > Radius) continue;
        // Укрытие: достаточно, чтобы был виден низ, середина или верх тела.
        const FVector Up(0, 0, Box.IsValid ? Box.GetExtent().Z * .75 : 60), Eye = At + FVector(0, 0, 12);
        int32 Seen = 0;
        for (const FVector& P : {Middle - Up, Middle, Middle + Up}) Seen += IsClear(World, Eye, P, Who);
        if (!Seen) continue;
        FObolonStrike S;
        S.Damage = Damage * float(FMath::Lerp(1., .15, Off / Radius)) * (Seen == 3 ? 1.f : Seen == 2 ? .8f : .5f);
        S.Kind = EObolonDamageKind::Blast;
        S.Direction = (Middle - At).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
        S.SourceID = SourceID;
        S.Stun = Stun * float(1 - Off / Radius);
        S.Push = 2;
        S.Hit.ImpactPoint = Middle;
        Deliver(Who, S, By);
        ++N;
    }
    // Настоящий взрыв вышибает запертые двери и срывает замки там, где это задумано (Params: Blast).
    if (Damage >= 60)
    {
        for (TActorIterator<AObolonDoor> It(World); It; ++It) It->Blasted(At);
        for (TActorIterator<AObolonLootContainer> It(World); It; ++It) It->Blasted(At);
    }
    return N;
}

FText ObolonCombat::ZoneName(EObolonHitZone Zone)
{
    static const TCHAR* Names[] = {TEXT("Голова"), TEXT("Шея"), TEXT("Грудь"), TEXT("Живот"), TEXT("Таз"), TEXT("Левая рука"), TEXT("Правая рука"), TEXT("Левая нога"), TEXT("Правая нога"), TEXT("Кисти"), TEXT("Стопы"), TEXT("Тело")};
    return FText::FromString(Names[FMath::Min(int32(Zone), int32(UE_ARRAY_COUNT(Names)) - 1)]);
}
