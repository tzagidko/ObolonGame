#include "ObolonEquipment.h"
#include "ObolonCharacter.h"
#include "ObolonInventory.h"
#include "ObolonSling.h"
#include "ObolonMount.h"
#include "ObolonMountComponent.h"
#include "ObolonStats.h"
#include "ObolonWeapon.h"
#include "ObolonWeaponDisplay.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Engine/World.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

FObolonGearItem FObolonGearItem::Make(const UObolonArmor* Armor)
{
    FObolonGearItem I;
    if (!Armor) return I;
    I.InstanceID = FGuid::NewGuid();
    I.GearID = Armor->GearID;
    I.Durability = Armor->MaxDurability;
    return I;
}

UObolonArmor* FObolonGearItem::GetArmor() const { return GearID.IsNone() ? nullptr : UObolonGearLibrary::Get()->FindArmor(GearID); }

float FObolonGearItem::GetShare() const
{
    const UObolonArmor* A = GetArmor();
    return A && A->MaxDurability > 0 ? FMath::Clamp(Durability / A->MaxDurability, 0.f, 1.f) : 1;
}

EObolonWearLevel FObolonGearItem::GetWear() const
{
    const float S = GetShare();
    return S > .75f ? EObolonWearLevel::Fine : S > .45f ? EObolonWearLevel::Used : S > 0 ? EObolonWearLevel::Worn : EObolonWearLevel::Damaged;
}

UObolonEquipmentComponent::UObolonEquipmentComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false; // только пока за спиной что-то висит
    PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
    // Оси: X вперёд, Y вправо, Z вверх от подошв. Суставы SK_Rider: таз 93, грудь 134, шея 145, голова 155 см.
    auto Put = [this](const TCHAR* Name, const TCHAR* Bone, const FVector& At, const FRotator& Turn = FRotator(0.))
    {
        FObolonBodyPoint& P = Points.Add(Name);
        P.Bone = Bone;
        P.At = FTransform(Turn, At);
    };
    // Длинное оружие висит стволом вниз, рукоять у плеча: так за ней удобно тянуться. X — ствол, Z — верх оружия.
    auto Hang = [](const FVector& Barrel, const FVector& Top) { return FRotationMatrix::MakeFromXZ(Barrel, Top).Rotator(); };
    // Поверхность пальто: спина −20 см, бока ±26 (Tools/Weapons/rider_shape.py). Оружие лежит на ней, а не внутри.
    Put(TEXT("Weapon_Back_Primary"), TEXT("spine_03"), FVector(-24.5, 12, 139), Hang(FVector(-.04, -.42, -.91), FVector(0, -.91, .42)));
    Put(TEXT("Weapon_Back_Secondary"), TEXT("spine_03"), FVector(-31, -12, 139), Hang(FVector(-.04, .42, -.91), FVector(0, .91, .42)));
    Put(TEXT("Weapon_Holster_R"), TEXT("pelvis"), FVector(-10.8, 27, 102), Hang(FVector(0, 0, -1), FVector(.876, .48, 0)));
    Put(TEXT("Weapon_Holster_L"), TEXT("pelvis"), FVector(-10.8, -27, 102), Hang(FVector(0, 0, -1), FVector(.876, -.48, 0)));
    Put(TEXT("Weapon_Melee_Hip"), TEXT("pelvis"), FVector(-21.6, -12.4, 108), Hang(FVector(0, 0, -1), FVector(-.3, .953, 0)));
    Put(TEXT("Belt"), TEXT("pelvis"), FVector(0, 0, 101));
    Put(TEXT("Weapon_Hand_R"), TEXT("hand_r"), FVector(-6, 55, 83));
    Put(TEXT("Weapon_Hand_L"), TEXT("hand_l"), FVector(-6, -55, 83));
    Put(TEXT("Grenade_L"), TEXT("pelvis"), FVector(25.4, -12, 99));
    Put(TEXT("Grenade_R"), TEXT("pelvis"), FVector(25.4, 12, 99));
    Put(TEXT("Backpack"), TEXT("spine_03"), FVector(0, 0, 134));
    Put(TEXT("Armor_Chest"), TEXT("spine_03"), FVector(0, 0, 134));
    Put(TEXT("Helmet"), TEXT("head"), FVector(0, 0, 155.3));
    Put(TEXT("Mask"), TEXT("head"), FVector(0, 0, 155.3));
    Put(TEXT("Glove_L"), TEXT("hand_l"), FVector(4.2, -51.6, 89.6));
    Put(TEXT("Glove_R"), TEXT("hand_r"), FVector(4.2, 51.6, 89.6));
    Put(TEXT("Knee_L"), TEXT("calf_l"), FVector(2.1, -13.2, 50.6));
    Put(TEXT("Knee_R"), TEXT("calf_r"), FVector(2.1, 13.2, 50.6));
    Put(TEXT("Shoulder_L"), TEXT("upperarm_l"), FVector(-.4, -18.7, 137.2));
    Put(TEXT("Shoulder_R"), TEXT("upperarm_r"), FVector(-.4, 18.7, 137.2));
}

void UObolonEquipmentComponent::BeginPlay()
{
    Super::BeginPlay();
    Stats = GetOwner()->FindComponentByClass<UObolonStats>();
    Recount();
}

void UObolonEquipmentComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    Strip(); // модели могли висеть на фигуре чужого актора — на лошади
    Super::EndPlay(Reason);
}

void UObolonEquipmentComponent::Strip()
{
    for (UStaticMeshComponent* C : Models) if (IsValid(C)) C->DestroyComponent();
    for (const auto& P : Shown) if (IsValid(P.Value)) P.Value->DestroyComponent();
    Models.Reset();
    ModelSlot.Reset();
    Shown.Reset();
    for (UStaticMeshComponent* C : Rig) if (IsValid(C)) C->DestroyComponent();
    Rig.Reset();
    RigKey.Reset();
}

// ---------------------------------------------------------------- Экипировка

TConstArrayView<EObolonGearSlot> UObolonEquipmentComponent::Wearable()
{
    using S = EObolonGearSlot;
    static const S All[] = {S::Head, S::Face, S::Jacket, S::Torso, S::Rig, S::Back, S::Hands, S::Legs};
    return All;
}

EObolonPocket UObolonEquipmentComponent::PocketOf(EObolonGearSlot S)
{
    return S == EObolonGearSlot::Back ? EObolonPocket::Pack : S == EObolonGearSlot::Jacket ? EObolonPocket::Jacket : S == EObolonGearSlot::Rig ? EObolonPocket::Rig : EObolonPocket::None;
}

void UObolonEquipmentComponent::UseBag(UObolonInventory* To)
{
    if (Bag == To) return;
    Bag = To;
    if (Bag) for (const auto& P : Worn) if (const UObolonArmor* A = P.Value.GetArmor()) Bag->SetCells(PocketOf(P.Key), A->ExtraSlots);
}

void UObolonEquipmentComponent::Empty(EObolonGearSlot Slot, FObolonGearItem& Item)
{
    const EObolonPocket P = PocketOf(Slot);
    if (!Bag || P == EObolonPocket::None) return;
    Bag->PackUp(P, Item.Inside);
    Bag->SetCells(P, 0);
}

void UObolonEquipmentComponent::DropLoose()
{
    if (!Bag) return;
    TArray<FGuid> Loose;
    for (const FObolonSlot& S : Bag->GetWeapons()) if (S.Place != EObolonWeaponPlace::Pack && !Bag->HasMount(S.Place)) Loose.Add(S.Item.InstanceID);
    FObolonWeaponInstance Item;
    for (const FGuid& Id : Loose) if (Bag->RemoveWeapon(Id, Item)) AObolonPickup::Drop(GetOwner(), Item);
}

bool UObolonEquipmentComponent::Wear(const FObolonGearItem& Item, FObolonGearItem* Old)
{
    const UObolonArmor* A = Item.GetArmor();
    if (!A || !Item.IsValid()) return false;
    const EObolonPocket P = PocketOf(A->Slot);
    if (FObolonGearItem* Was = Worn.Find(A->Slot))
    {
        Empty(A->Slot, *Was);
        if (Old) *Old = *Was;
    }
    FObolonGearItem& New = Worn.Add(A->Slot, Item);
    New.Pocket = EObolonPocket::None;
    if (Bag && P != EObolonPocket::None)
    {
        Bag->SetCells(P, A->ExtraSlots);
        Bag->Unpack(P, New.Inside);
        New.Inside.Reset();
        DropLoose();
    }
    Recount();
    Rebuild();
    OnChanged.Broadcast();
    return true;
}

bool UObolonEquipmentComponent::TakeOff(EObolonGearSlot Slot, FObolonGearItem& Out)
{
    if (!Worn.RemoveAndCopyValue(Slot, Out)) return false;
    Empty(Slot, Out);
    DropLoose();
    Recount();
    Rebuild();
    OnChanged.Broadcast();
    return true;
}

bool UObolonEquipmentComponent::Repair(const FGuid& Id, float Amount)
{
    for (auto& P : Worn)
    {
        const UObolonArmor* A = P.Value.InstanceID == Id ? P.Value.GetArmor() : nullptr;
        if (!A || P.Value.Durability >= A->MaxDurability - .5f) continue;
        P.Value.Durability = FMath::Min(A->MaxDurability, P.Value.Durability + Amount);
        UpdateWear();
        OnChanged.Broadcast();
        return true;
    }
    return false;
}

// Капюшон — часть накидки на туловище, поэтому смотрим не на место вещи, а на точки тела, которые она закрывает.
static bool Covers(const FObolonGearItem& G, FName Point)
{
    const UObolonArmor* A = G.GetArmor();
    return A && A->Parts.ContainsByPredicate([Point](const FObolonGearPart& P) { return P.Point == Point; });
}

bool UObolonEquipmentComponent::CoversHair() const
{
    for (const auto& W : Worn) if (Covers(W.Value, TEXT("Helmet"))) return true;
    return false;
}

bool UObolonEquipmentComponent::HasCape() const
{
    const FObolonGearItem* G = Worn.Find(EObolonGearSlot::Torso);
    return G && Covers(*G, TEXT("Helmet"));
}

void UObolonEquipmentComponent::SetItems(const TArray<FObolonGearItem>& In)
{
    // Содержимое карманов здесь не трогается: при загрузке его тут же кладёт сумка.
    Worn.Reset();
    for (const FObolonGearItem& I : In) if (const UObolonArmor* A = I.GetArmor()) Worn.Add(A->Slot, I);
    if (Bag) for (const EObolonGearSlot S : {EObolonGearSlot::Back, EObolonGearSlot::Jacket, EObolonGearSlot::Rig})
    {
        FObolonGearItem* G = Worn.Find(S);
        const UObolonArmor* A = G ? G->GetArmor() : nullptr;
        Bag->SetCells(PocketOf(S), A ? A->ExtraSlots : 0);
        if (G && G->Inside.Num()) { Bag->Unpack(PocketOf(S), G->Inside); G->Inside.Reset(); }
    }
    Recount();
    Rebuild();
    OnChanged.Broadcast();
}

void UObolonEquipmentComponent::Recount()
{
    MoveScale = VisibilityScale = 1;
    Mass = Thickness = PackThick = 0;
    PackSize.Reset();
    float Cost = 1;
    static const FName Ways[] = {TEXT("Back"), TEXT("Vest"), TEXT("Heavy"), TEXT("Pack")}; // дальше в списке — важнее
    int32 Rank = 0, Under = 0;
    for (const auto& P : Worn)
    {
        const UObolonArmor* A = P.Value.GetArmor();
        if (!A) continue;
        MoveScale *= A->MoveScale;
        VisibilityScale *= A->VisibilityScale;
        Cost *= A->StaminaScale;
        Mass += A->Mass;
        Thickness += A->Thickness;
        if (A->Carry == Ways[3] && A->Thickness != 0) { PackThick = A->Thickness; PackSize = PackThick < 0 ? TEXT("_Small") : TEXT("_Large"); }
        for (int32 I = Rank + 1; I < 4; ++I) if (A->Carry == Ways[I]) Rank = I;
        // Поясницу закрывает только большой рюкзак: под малым обрез висит по жилету.
        for (int32 I = Under + 1; I < 4; ++I) if (A->Carry == Ways[I] && (I < 3 || A->Thickness >= 0)) Under = I;
    }
    Way = Ways[Rank];
    HipWay = FName(Ways[Under].ToString() + TEXT("_Hip"));
    if (Stats) Stats->SetCostScale(TEXT("Gear"), Cost);
}

float UObolonEquipmentComponent::GetProtection(EObolonHitZone Zone, EObolonDamageKind Kind) const
{
    float Pass = 1;
    for (const auto& P : Worn)
    {
        const UObolonArmor* A = P.Value.GetArmor();
        if (!A || A->Protection <= 0 || (A->MaxDurability > 0 && P.Value.Durability <= 0)) continue; // разбитая не держит
        // Взрыв приходит со всех сторон: помогает только защита груди и наполовину.
        const bool bBlast = Kind == EObolonDamageKind::Blast;
        if (bBlast ? A->Slot != EObolonGearSlot::Torso : !A->Zones.Contains(Zone)) continue;
        const float* Scale = A->KindScale.Find(Kind);
        // Ниже половины прочности броня держит хуже.
        const float Whole = FMath::Lerp(.5f, 1.f, FMath::Min(1.f, P.Value.GetShare() * 2));
        Pass *= 1 - FMath::Clamp(A->Protection * (Scale ? *Scale : 1) * Whole * (bBlast ? .5f : 1), 0.f, .95f);
    }
    return 1 - Pass;
}

float UObolonEquipmentComponent::Absorb(EObolonHitZone Zone, EObolonDamageKind Kind, float Damage)
{
    const float Share = GetProtection(Zone, Kind);
    if (Share <= 0 || Damage <= 0) return Damage;
    const float Held = Damage * Share;
    bool bChanged = false;
    for (auto& P : Worn)
    {
        const UObolonArmor* A = P.Value.GetArmor();
        if (!A || A->MaxDurability <= 0 || P.Value.Durability <= 0) continue;
        if (Kind == EObolonDamageKind::Blast ? A->Slot != EObolonGearSlot::Torso : !A->Zones.Contains(Zone)) continue;
        P.Value.Durability = FMath::Max(0.f, P.Value.Durability - Held * A->WearRate);
        bChanged = true;
    }
    if (bChanged) { UpdateWear(); OnChanged.Broadcast(); }
    return Damage - Held;
}

// ---------------------------------------------------------------- Что видно на теле

FName UObolonEquipmentComponent::PointOf(EObolonWeaponPlace Place)
{
    static const FName Names[] = {NAME_None, TEXT("Weapon_Back_Primary"), TEXT("Weapon_Back_Secondary"), TEXT("Weapon_Holster_R"), TEXT("Weapon_Holster_L"), TEXT("Weapon_Melee_Hip")};
    return Names[FMath::Min(int32(Place), 5)];
}

const FObolonMount* UObolonEquipmentComponent::MountOf(EObolonSeat For, EObolonWeaponPlace Place, const UObolonWeapon* W, FName& Key, bool* bSized) const
{
    static const FName Hip(TEXT("Hip"));
    if (!W || !IsBack(Place)) return nullptr;
    // Обрез — поперёк поясницы. Другому стволу тогда остаётся левый бок: диагональ прошла бы через обрез.
    bool bHips = false;
    for (const FObolonSlot& S : LastSlots) bHips |= S.Weapon && IsBack(S.Place) && S.Weapon->Mounts.Contains(Hip);
    const bool bHip = W->Mounts.Contains(Hip), bPack = !bHip && Way == TEXT("Pack"), bSecond = Place == EObolonWeaponPlace::Secondary || (bHips && !bHip);
    Key = bHip ? (W->Mounts.Contains(HipWay) ? HipWay : Hip) : FName(Way.ToString() + (bSecond ? TEXT("_Second") : TEXT("_First")));
    // В седле свои места: под стволом круп, а полы пальто лежат на нём.
    const FString Base = Key.ToString(), Saddle = TEXT("Horse_") + Base;
    const FObolonMount* M = nullptr;
    // Место, высчитанное под рюкзак именно этого размера: его толщина уже внутри.
    const bool bOwn = !PackSize.IsEmpty() && Base.StartsWith(TEXT("Pack"));
    auto Sized = [&](const FString& Name) { M = bOwn ? W->Mounts.Find(FName(Name + PackSize)) : nullptr; if (M && bSized) *bSized = true; return M != nullptr; };
    if (For == EObolonSeat::Horse && (Sized(Saddle) || (M = W->Mounts.Find(FName(Saddle))) != nullptr)) return M;
    return Sized(Base) ? M : W->Mounts.Find(Key);
}

bool UObolonEquipmentComponent::PlaceOf(EObolonWeaponPlace Place, const UObolonWeaponDisplayComponent* Model, FPlaced& Out) const
{
    if (!PlaceFor(Seat, Place, Model, Out)) return false;
    FPlaced Old;
    if (Moved >= 1 || !IsBack(Place) || !PlaceFor(SeatWas, Place, Model, Old) || Old.Bone != Out.Bone) return true;
    // Сел или слез: ствол и ремень переходят вместе с ним, а не перескакивают.
    const float S = FMath::SmoothStep(0.f, 1.f, Moved);
    // По дороге чуть дальше от тела: прямой путь срезал бы угол рюкзака.
    Out.At = FTransform(FQuat::Slerp(Old.At.GetRotation(), Out.At.GetRotation(), S), FMath::Lerp(Old.At.GetLocation(), Out.At.GetLocation(), S) + Out.Away * FMath::Sin(PI * S) * (Way == TEXT("Pack") ? 10 + FMath::Max(0.f, PackThick) * .6 : 3));
    Out.Top = FMath::Lerp(Old.Top, Out.Top, S);
    Out.Away = FMath::Lerp(Old.Away, Out.Away, S).GetSafeNormal();
    if (Old.Strap.Num() == Out.Strap.Num()) for (int32 I = 0; I < Out.Strap.Num(); ++I) Out.Strap[I] = FMath::Lerp(Old.Strap[I], Out.Strap[I], S);
    return true;
}

bool UObolonEquipmentComponent::PlaceFor(EObolonSeat For, EObolonWeaponPlace Place, const UObolonWeaponDisplayComponent* Model, FPlaced& Out) const
{
    static const FName Hip(TEXT("Hip")), Pelvis(TEXT("pelvis"));
    const FObolonBodyPoint* P = Points.Find(PointOf(Place));
    const UObolonWeapon* W = Model ? Model->GetWeapon() : nullptr;
    if (!P) return false;
    Out.Bone = P->Bone;
    Out.At = (W ? W->BodyOffset : FTransform::Identity) * P->At;
    if (!W || !IsBack(Place)) return true;

    FName Key;
    bool bSized = false;
    const FObolonMount* M = MountOf(For, Place, W, Key, &bSized);
    if (!M) return true;
    int32 Hips = 0;
    for (const FObolonSlot& S : LastSlots) Hips += S.Weapon && IsBack(S.Place) && S.Weapon->Mounts.Contains(Hip);
    const bool bHip = Key.ToString().EndsWith(TEXT("Hip")), bPack = !bHip && Way == TEXT("Pack"), bSecond = Place == EObolonWeaponPlace::Secondary || (Hips && !bHip);
    Out.Mount = M;
    Out.Strap = M->Strap;
    Out.At = M->At;
    Out.At.ScaleTranslation(Build);
    if (bHip) Out.Bone = Pelvis;
    if (bHip && Hips > 1 && Place == EObolonWeaponPlace::Secondary)
    {
        // Два обреза: второй зеркально и выше.
        const FQuat Q = Out.At.GetRotation();
        const FVector X = Q.GetAxisX() * FVector(1, -1, 1), Z = Q.GetAxisZ() * FVector(1, -1, 1);
        Out.At = FTransform(FRotationMatrix::MakeFromXZ(X, Z).ToQuat(), Out.At.GetLocation() * FVector(1, -1, 1) + FVector(-2, 0, 11));
    }
    const FBox Box = Model->GetBox(), Bare = Model->GetBare();
    if (!Box.IsValid) return true;
    if (bPack) Out.Away = FVector(-.35, bSecond ? -.94 : .94, 0).GetSafeNormal();
    Out.Length = float(Box.Max.X - Box.Min.X);
    Out.Usual = Bare.IsValid ? float(FMath::Min(Bare.Max.X, Box.Max.X) - Box.Min.X) : Out.Length;
    Out.bSwings = !bHip;
    // Обвес, который смотрит в тело, отодвигает оружие ровно на столько, на сколько выступает.
    const FVector In = Out.At.InverseTransformVectorNoScale(-Out.Away);
    auto Reach = [&In](const FBox& B) { double D = 0; for (int32 I = 0; I < 3; ++I) D += FMath::Max(In[I] * B.Min[I], In[I] * B.Max[I]); return D; };
    const float Thick = Thickness - (bSized ? PackThick : 0);
    Out.At.AddToTranslation(Out.Away * ((bHip ? FMath::Max(0.f, Thick) : Thick) + FMath::Clamp(Reach(Box) - Reach(Bare), 0., 9.)));
    // На самокате ствол качается, а у тяжёлого жилета сзади толстая плита: второму нужен зазор.
    if (For == EObolonSeat::Scooter && bSecond && !bHip && Way == TEXT("Heavy")) Out.At.AddToTranslation(Out.Away * 2.4);
    // С глушителем и длинным стволом оружие висит чуть выше, чтобы не доставать до колен.
    const FVector Barrel = Out.At.GetUnitAxis(EAxis::X);
    // Место на лошади уже высчитано по крупу: сдвигает только то, что надели на дуло.
    const double Knees = For == EObolonSeat::Horse ? M->At.TransformPosition(FVector(Bare.IsValid ? Bare.Max.X : Box.Max.X, 0, 0)).Z - 1 : 42;
    if (!bHip) Out.At.AddToTranslation(-Barrel * FMath::Clamp(Knees - Out.At.TransformPosition(FVector(Box.Max.X, 0, 0)).Z, 0., For == EObolonSeat::Horse ? 14. : 6.));
    Out.Top = Out.At.TransformPosition(FVector(Box.Min.X + 8, 0, 0));
    return true;
}

FTransform UObolonEquipmentComponent::Swung(const FPlaced& P, EObolonWeaponPlace Place) const
{
    if (!P.bSwings) return P.At;
    const FVector Clear(-Leg[Place == EObolonWeaponPlace::Secondary], 0, 0);
    // Приклад держит ремень, ходит ствол: вдоль спины в обе стороны, от спины — только наружу.
    const FVector Barrel = P.At.GetUnitAxis(EAxis::X), Out = FVector::CrossProduct(Barrel, P.Away).GetSafeNormal();
    const float Off = FMath::Max(Lift + FMath::Abs(Side) * .35f, Room[Place == EObolonWeaponPlace::Secondary]);
    const FQuat Turn = FQuat(Out, FMath::DegreesToRadians(Off)) * FQuat(P.Away, FMath::DegreesToRadians(Side));
    return FTransform(Turn * P.At.GetRotation(), P.Top + Turn.RotateVector(P.At.GetLocation() - P.Top) + Clear);
}

float UObolonEquipmentComponent::FindLeg(const FPlaced& P, const FTransform& Chest) const
{
    // Нога со штаниной, ствол и запас: она проходит здесь за десятую секунды.
    constexpr double Free = 21;
    double Need = 0;
    const FVector Butt = P.At.TransformPosition(FVector(-P.Usual * .3, 0, 0)), Muzzle = P.At.TransformPosition(FVector(P.Length * .8, 0, 0));
    for (const int32 S : {-1, 1})
    {
        static const FName Thigh[] = {TEXT("thigh_l"), TEXT("thigh_r")}, Calf[] = {TEXT("calf_l"), TEXT("calf_r")};
        FTransform Joint[3];
        if (!Figure->FindBodyPoint(Thigh[S > 0], FTransform(FVector(0, S * 9.5, 88)), Joint[0]) || !Figure->FindBodyPoint(Thigh[S > 0], FTransform(FVector(1, S * 12, 50)), Joint[1])
            || !Figure->FindBodyPoint(Calf[S > 0], FTransform(FVector(0, S * 13, 14)), Joint[2])) return 0;
        for (int32 I = 0; I < 2; ++I)
        {
            FVector On, Near;
            FMath::SegmentDistToSegmentSafe(Chest.InverseTransformPosition(Joint[I].GetLocation()), Chest.InverseTransformPosition(Joint[I + 1].GetLocation()), Butt, Muzzle, On, Near);
            const FVector Off = Near - On;
            // Отходит только назад: сбоку нога, с другой стороны рюкзак.
            if (Off.SizeSquared() < Free * Free) Need = FMath::Max(Need, FMath::Sqrt(FMath::Max(0., Free * Free - Off.Y * Off.Y - Off.Z * Off.Z)) + Off.X);
        }
    }
    return FMath::Clamp(float(Need), 0.f, 18.f);
}

float UObolonEquipmentComponent::FindRoom(const FPlaced& P, const FTransform& Chest) const
{
    // Полы пальто ходят с ногами, и цилиндрами их не заменить. Точки сзади от пояса до колен сняты с модели героя (-Carry -Trace): где они в исходной
    // позе, где у стоящего и за какими костями идут. Ствол отходит ровно на столько, на сколько ткань вышла дальше, чем у стоящего.
    struct FCloth { FVector At, Stand; float Weight[6]; };
    static const FName Bones[] = {TEXT("pelvis"), TEXT("spine_01"), TEXT("thigh_l"), TEXT("thigh_r"), TEXT("calf_l"), TEXT("calf_r")};
    static const TArray<FCloth> Cloth = []
    {
        TArray<FCloth> List;
        TArray<FString> Lines;
        FFileHelper::LoadFileToStringArray(Lines, *(FPaths::ProjectContentDir() / TEXT("Obolon/Runtime/Cloth.txt")));
        for (const FString& L : Lines)
        {
            TArray<FString> N;
            if (L.ParseIntoArray(N, TEXT(" ")) != 12) continue;
            FCloth C;
            for (int32 I = 0; I < 3; ++I) { C.At[I] = FCString::Atod(*N[I]); C.Stand[I] = FCString::Atod(*N[3 + I]); }
            for (int32 I = 0; I < 6; ++I) C.Weight[I] = FCString::Atof(*N[6 + I]);
            List.Add(C);
        }
        return List;
    }();
    FTransform To[UE_ARRAY_COUNT(Bones)];
    for (int32 I = 0; I < UE_ARRAY_COUNT(Bones); ++I)
    {
        if (!Figure->FindBodyPoint(Bones[I], FTransform::Identity, To[I])) return 0;
        To[I] = To[I].GetRelativeTransform(Chest);
    }
    const FVector Barrel = FQuat(P.Away, FMath::DegreesToRadians(Side)).RotateVector(P.At.GetUnitAxis(EAxis::X)), Across = FVector::CrossProduct(Barrel, P.Away).GetSafeNormal(), Up = FVector::CrossProduct(Across, Barrel);
    double Now = 0, Stand = 0;
    // Глушителя в расчёте места не было: под ним и стоящий не в счёт.
    auto Angle = [&](const FVector& At, float Length)
    {
        const FVector Off = At - P.Top;
        const double Far = Off | Barrel, Aside = FMath::Abs(Off | Across);
        if (Far < P.Length * .35 || Far > Length - 4 || Aside > 7) return 0.;
        return FMath::Atan2((Off | Up) + 4 + FMath::Max(0.f, Thickness) - FMath::Max(0., Aside - 3) * .8, Far);
    };
    for (const FCloth& C : Cloth)
    {
        FVector At = FVector::ZeroVector;
        for (int32 I = 0; I < 6; ++I) if (C.Weight[I] > 0) At += To[I].TransformPosition(C.At * Build) * C.Weight[I];
        Now = FMath::Max(Now, Angle(At, P.Length));
        Stand = FMath::Max(Stand, Angle(C.Stand * Build, P.Usual));
    }
    // С запасом: между точками ткань выступает чуть дальше.
    return FMath::Clamp(float(FMath::RadiansToDegrees(Now - Stand)) * 1.15f, 0.f, 60.f);
}

void UObolonEquipmentComponent::PutModel(EObolonWeaponPlace Place, UObolonWeaponDisplayComponent* Model) const
{
    FPlaced P;
    if (Model && Figure.IsValid() && PlaceOf(Place, Model, P)) Figure->Carry(Model, P.Bone, Swung(P, Place));
}

void UObolonEquipmentComponent::TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn)
{
    Super::TickComponent(Dt, Type, Fn);
    if (Figure.IsValid() && (Figure->IsResting() || (Figure->IsFar() && Rested + Dt < .1f))) { Rested += Dt; return; } // тело то же, и оружие на нём там же
    Dt += Rested;
    Rested = 0;
    if (Dt > .06f) bSwinging = false; // после паузы качаться начинает заново, а не рывком за всё пропущенное
    FTransform Chest;
    if (!Figure.IsValid() || Dt <= 0 || !Figure->IsShown() || !Figure->FindBodyPoint(TEXT("spine_03"), FTransform::Identity, Chest)) { bSwinging = false; return; }
    if (const APlayerController* C = GetWorld()->GetFirstPlayerController(); C && C->PlayerCameraManager && FVector::DistSquared(C->PlayerCameraManager->GetCameraLocation(), Chest.GetLocation()) > 3000. * 3000.) { bSwinging = false; return; }
    // Лямка у лопаток: как её дёрнуло, так ствол и отстал.
    const FVector At = Chest.TransformPositionNoScale(FVector(-20, 0, 140));
    Dt = FMath::Min(Dt, .05f);
    if (!bSwinging || FVector::DistSquared(At, SwingAt) > 150 * 150) { SwingRate = SwingPush = FVector::ZeroVector; Side = SideRate = Lift = LiftRate = 0; }
    else
    {
        const FVector Rate = (At - SwingAt) / Dt, Push = (Rate - SwingRate) / Dt;
        SwingRate = FMath::Lerp(SwingRate, Rate, double(FMath::Min(1.f, Dt * 25)));
        SwingPush = FMath::Lerp(SwingPush, Push.GetClampedToMaxSize(4000), double(FMath::Min(1.f, Dt * 14)));
    }
    SwingAt = At;
    bSwinging = true;
    const FVector Pull = Chest.InverseTransformVectorNoScale(-SwingPush);
    // В седле ремень подтянут: ствол почти не ходит, иначе бьёт по крупу.
    const float Loose = Seat != EObolonSeat::Horse ? 1 : Way == TEXT("Pack") ? .02f : .25f;
    const float Stiff = 95, Damp = 7.5f, Give = .085f * Loose;
    SideRate += (float(Pull.Y) * -Give * 60 / 10 - Side * Stiff - SideRate * Damp) * Dt;
    Side = FMath::Clamp(Side + SideRate * Dt, -4.5f * Loose, 4.5f * Loose);
    LiftRate += (float(-Pull.X) * Give * 60 / 10 - Lift * Stiff - LiftRate * Damp) * Dt;
    Lift += LiftRate * Dt;
    if (Lift < 0) { Lift = 0; LiftRate = FMath::Max(0.f, -LiftRate * .25f); } // стукнуло о спину
    if (Lift > 5 * Loose) { Lift = 5 * Loose; LiftRate = FMath::Min(0.f, LiftRate); }
    const bool bMoves = Moved < 1;
    Moved = FMath::Min(1.f, Moved + Dt / .45f);
    Figure->Bars.Reset();
    // Нога уходит назад уже на земле, раньше, чем ствол переходит на своё место в седле.
    const auto* Man = Cast<AObolonCharacter>(GetOwner());
    const bool bClimbs = Seat == EObolonSeat::Horse || (bMoves && SeatWas == EObolonSeat::Horse) || (Man && Man->Mount && !Man->Mount->IsOnFoot() && Seat == EObolonSeat::Foot);
    for (const auto& S : Shown)
    {
        FPlaced P;
        if (!IsBack(S.Key) || !S.Value || !PlaceOf(S.Key, S.Value, P)) continue;
        // Ось ствола и то, что под ней: приклад, рукоятка, магазин. У висящего сбоку они смотрят наружу, под самый локоть.
        auto Bar = [&](const FTransform& Is, int32 Bone)
        {
            const FBox B = S.Value->GetBox();
            if (!B.IsValid) return;
            const FVector Butt = Is.TransformPosition(FVector(B.Min.X + 3, 0, FMath::Max(-9., B.Min.Z + 2))), Grip = Is.TransformPosition(FVector(-2, 0, FMath::Max(-9., B.Min.Z + 2))), Low = Is.TransformPosition(FVector(S.Value->GetPoint(TEXT("Magazine")).GetLocation().X + 3, 0, B.Min.Z + 2));
            Figure->Bars.Add({Is.TransformPosition(FVector(B.Min.X, 0, 0)), Is.TransformPosition(FVector(B.Max.X, 0, 0)), Bone});
            Figure->Bars.Add({Butt, Grip, Bone});
            Figure->Bars.Add({Grip, Low, Bone});
        };
        if (!P.bSwings)
        {
            if (bMoves) Figure->Carry(S.Value, P.Bone, P.At); // обрез не качается, но на лошади у него своё место
            Bar(P.At, FObolonRiderRig::Pelvis);
            continue;
        }
        float& R = Room[S.Key == EObolonWeaponPlace::Secondary];
        const float Need = Seat == EObolonSeat::Horse ? 0 : FindRoom(P, Chest);
        R = Need > R ? Need : FMath::FInterpTo(R, Need, Dt, 9); // нога толкает сразу, назад ствол ложится сам
        float& L = Leg[S.Key == EObolonWeaponPlace::Secondary];
        const float Past = bClimbs ? FindLeg(P, Chest) : 0;
        L = Past > L ? FMath::FInterpTo(L, Past, Dt, 55) : FMath::FInterpTo(L, Past, Dt, 9);
        const FTransform Hung = Swung(P, S.Key);
        if (FTransform OnBack; Laid.Guns > 0 && Laid.On.IsValid() && Figure->FindBodyPoint(P.Bone, Hung, OnBack))
        {
            // Лежит рядом с сиденьем: приклад на полу, ствол вдоль Along.
            const FQuat Turn = FRotationMatrix::MakeFromXZ(Laid.Along, Laid.Up).ToQuat();
            Shift(S.Value, OnBack, FTransform(Turn, Laid.Butt[S.Key == EObolonWeaponPlace::Secondary] - Turn.RotateVector(FVector(S.Value->GetBox().Min.X, 0, 0))), FRotationMatrix::MakeFromXZ(Laid.Level, FVector::UpVector).ToQuat(), Laid.Guns);
            continue;
        }
        Figure->Carry(S.Value, P.Bone, Hung);
        Bar(Hung, FObolonRiderRig::Spine3);
    }
    LaySlings(Dt);
    LayPack();
}

void UObolonEquipmentComponent::Shift(USceneComponent* What, const FTransform& OnBack, const FTransform& To, const FQuat& Mid, float Part) const
{
    USceneComponent* On = Laid.On.Get();
    if (What->GetAttachParent() != On) What->AttachToComponent(On, FAttachmentTransformRules::KeepWorldTransform);
    const FTransform From = OnBack.GetRelativeTransform(FTransform(On->GetComponentQuat(), On->GetComponentLocation()));
    // Гладкая дорога через проём: с плеча, перед дверью, внутри, на место.
    const FVector P[4] = {From.GetLocation(), Laid.Gate, Laid.Within, To.GetLocation()};
    const double S = Part * 3;
    const int32 I = FMath::Min(2, int32(S));
    auto Slope = [&P](int32 K) { return K == 0 ? P[1] - P[0] : K == 3 ? P[3] - P[2] : (P[K + 1] - P[K - 1]) / 2; };
    const FVector At = FMath::CubicInterp(P[I], Slope(I), P[I + 1], Slope(I + 1), S - I);
    const FQuat Turned = FQuat::Slerp(FQuat::Slerp(From.GetRotation(), Mid, FMath::SmoothStep(.05, .36, double(Part))), To.GetRotation(), FMath::SmoothStep(.58, 1., double(Part)));
    What->SetRelativeTransform(FTransform(Turned, At, From.GetScale3D()));
    What->SetVisibility(Figure->IsShown(), true);
}

void UObolonEquipmentComponent::LayPack()
{
    const bool bPut = Laid.Pack > 0 && Laid.On.IsValid();
    if (!bPut && PackHome.IsEmpty()) return;
    if (PackHome.IsEmpty())
        for (int32 I = 0; I < Models.Num(); ++I)
            if (ModelSlot[I] == EObolonGearSlot::Back && Models[I]) PackHome.Add({Models[I].Get(), Models[I]->GetAttachParent(), Models[I]->GetAttachSocketName(), Models[I]->GetRelativeTransform()});
    for (const FPackHome& H : PackHome)
    {
        auto* C = Cast<UStaticMeshComponent>(H.What.Get());
        USceneComponent* Was = H.Parent.Get();
        if (!C || !Was || !C->GetStaticMesh()) continue;
        if (!bPut)
        {
            C->AttachToComponent(Was, FAttachmentTransformRules::KeepRelativeTransform, H.Bone);
            C->SetRelativeTransform(H.At);
            continue;
        }
        // Вещь смоделирована на теле: X вперёд, к лямкам. Ставит дном на сиденье, лямками к спинке.
        const FTransform OnBack = H.At * Was->GetSocketTransform(H.Bone);
        const FQuat Turn = FRotationMatrix::MakeFromXZ(Laid.Straps, FVector::UpVector).ToQuat();
        const FBox B = C->GetStaticMesh()->GetBoundingBox();
        const FVector Foot(B.Max.X, B.GetCenter().Y, B.Min.Z);
        Shift(C, OnBack, FTransform(Turn, Laid.Floor - Turn.RotateVector(Foot * OnBack.GetScale3D())), Turn, Laid.Pack);
    }
    if (!bPut) PackHome.Reset();
}

bool UObolonEquipmentComponent::FindCarried(bool bPack, FVector& Out) const
{
    const UObolonWeaponDisplayComponent* Gun = nullptr;
    if (!bPack) for (const auto& S : Shown) if (IsBack(S.Key) && S.Value && Laid.On.IsValid() && S.Value->GetAttachParent() == Laid.On && !(Gun && S.Key == EObolonWeaponPlace::Secondary)) Gun = S.Value;
    if (Gun) { Out = Gun->GetComponentTransform().TransformPosition(FVector(-11, 0, 2)); return true; } // за шейку приклада: за спиной она у самого плеча
    if (bPack) for (const FPackHome& H : PackHome) if (const auto* C = Cast<UStaticMeshComponent>(H.What.Get()); C && C->GetStaticMesh())
    {
        const FBox B = C->GetStaticMesh()->GetBoundingBox();
        Out = C->GetComponentTransform().TransformPosition(FVector(B.Max.X - 2, B.GetCenter().Y, B.Max.Z - 4)); // за ручку сверху
        return true;
    }
    return false;
}

bool UObolonEquipmentComponent::FindStrap(EObolonWeaponPlace Place, const UObolonWeaponDisplayComponent* Model, TArray<FVector>& Out) const
{
    FPlaced P;
    FTransform Chest, Hips;
    Out.Reset();
    if (!Figure.IsValid() || !PlaceOf(Place, Model, P) || P.Strap.IsEmpty() || !Figure->FindBodyPoint(TEXT("spine_03"), FTransform::Identity, Chest) || !Figure->FindBodyPoint(TEXT("pelvis"), FTransform::Identity, Hips)) return false;
    Out.Reserve(P.Strap.Num());
    for (FVector V : P.Strap)
    {
        V *= Build;
        // Поверх куртки и плаща.
        if (Thickness > 0) V += V.GetSafeNormal2D() * Thickness;
        Out.Add(FMath::Lerp(Hips.TransformPosition(V), Chest.TransformPosition(V), FMath::SmoothStep(92., 116., V.Z)));
    }
    return true;
}

void UObolonEquipmentComponent::LaySlings(float Dt)
{
    TArray<FVector> Strap;
    for (const auto& S : Shown)
    {
        if (!IsBack(S.Key) || !S.Value) continue;
        if (Laid.Guns > .05f && Laid.On.IsValid()) { S.Value->HideSling(); continue; }
        FindStrap(S.Key, S.Value, Strap);
        S.Value->LaySling(nullptr, Strap, 1, Dt);
    }
}

bool UObolonEquipmentComponent::FindPoint(FName Name, FTransform& Out) const
{
    const FObolonBodyPoint* P = Points.Find(Name);
    return P && Figure.IsValid() && Figure->FindBodyPoint(P->Bone, P->At, Out);
}

bool UObolonEquipmentComponent::FindPlace(EObolonWeaponPlace Place, const UObolonWeaponDisplayComponent* Model, FTransform& Out) const
{
    FPlaced P;
    return Figure.IsValid() && PlaceOf(Place, Model, P) && Figure->FindBodyPoint(P.Bone, Swung(P, Place), Out);
}

bool UObolonEquipmentComponent::HangsLeft(EObolonWeaponPlace Place, const UObolonWeaponDisplayComponent* Model) const
{
    FPlaced P;
    return PlaceOf(Place, Model, P) && P.bSwings && P.At.GetLocation().Y < -4;
}

bool UObolonEquipmentComponent::Attach(USceneComponent* What, FName Name, const FTransform& Extra) const
{
    const FObolonBodyPoint* P = Points.Find(Name);
    return P && Figure.IsValid() && Figure->Carry(What, P->Bone, Extra * P->At);
}

void UObolonEquipmentComponent::Dress(UObolonRiderFigure* To, EObolonSeat NewSeat)
{
    if (Figure.Get() == To) return;
    if (Figure.IsValid()) RemoveTickPrerequisiteComponent(Figure.Get());
    if (To) AddTickPrerequisiteComponent(To); // сначала поза, потом то, что на ней качается
    // Первое надевание — сразу на место.
    Moved = Figure.IsValid() && NewSeat != Seat ? 0 : 1;
    SeatWas = Seat;
    Seat = NewSeat;
    bSwinging = false;
    Room[0] = Room[1] = Leg[0] = Leg[1] = 0;
    // Скрытый актор не рисует своих компонентов, даже прикреплённых к видимому: на лошади модели принадлежат лошади.
    Strip();
    Figure = To;
    Rebuild();
    ShowWeapons(TArray<FObolonSlot>(LastSlots), LastInHand);
}

void UObolonEquipmentComponent::Fit(float Depth, float Width)
{
    Build = FVector(Depth, Width, 1);
    for (auto& P : Points)
    {
        if (P.Value.Bone != TEXT("spine_03") && P.Value.Bone != TEXT("pelvis")) continue;
        P.Value.At.ScaleTranslation(FVector(Depth, Width, 1));
        if (P.Key == TEXT("Armor_Chest") || P.Key == TEXT("Backpack") || P.Key == TEXT("Belt")) P.Value.At.SetScale3D(FVector(Depth, Width, 1));
    }
}

void UObolonEquipmentComponent::FitHead(const FTransform& Head)
{
    if (FObolonBodyPoint* P = Points.Find(TEXT("Helmet"))) P->At = Head * P->At;
}

void UObolonEquipmentComponent::Rebuild()
{
    for (UStaticMeshComponent* C : Models) if (IsValid(C)) C->DestroyComponent();
    Models.Reset();
    ModelSlot.Reset();
    if (!Figure.IsValid() || !GetWorld() || GetNetMode() == NM_DedicatedServer) return;
    const FObolonGearItem* Torso = Worn.Find(EObolonGearSlot::Torso);
    const UObolonArmor* Vest = Torso ? Torso->GetArmor() : nullptr;
    const bool bOver = Vest && Vest->Parts.Num();
    for (const auto& P : Worn)
    {
        const UObolonArmor* A = P.Value.GetArmor();
        if (!A) continue;
        for (const FObolonGearPart& Part : A->Parts)
        {
            // Под бронежилетом вставок куртки не видно, а разгрузка надета поверх него.
            if (bOver && P.Key == EObolonGearSlot::Jacket && Part.Point == TEXT("Armor_Chest")) continue;
            FTransform Extra = FTransform::Identity;
            if (bOver && P.Key == EObolonGearSlot::Rig) Extra.SetScale3D(FVector(1 + Vest->Thickness / 17, 1 + Vest->Thickness / 26, 1));
            UStaticMesh* Mesh = Part.Mesh.LoadSynchronous();
            if (!Mesh) continue;
            UStaticMeshComponent* C = MakePart(Mesh);
            if (!Attach(C, Part.Point, Extra)) { C->DestroyComponent(); continue; }
            C->RegisterComponent();
            Models.Add(C);
            ModelSlot.Add(P.Key);
        }
    }
    UpdateWear();
    // Толщина брони могла измениться: оружие на спине переезжает.
    for (const auto& P : Shown) PutModel(P.Key, P.Value);
}

void UObolonEquipmentComponent::UpdateWear()
{
    for (int32 I = 0; I < Models.Num(); ++I)
    {
        const FObolonGearItem* G = Worn.Find(ModelSlot[I]);
        if (!G || !Models[I]) continue;
        Models[I]->SetCustomPrimitiveDataFloat(0, 1 - G->GetShare());
        Models[I]->SetCustomPrimitiveDataFloat(1, float(GetTypeHash(G->InstanceID) % 997) / 997);
        Models[I]->SetCustomPrimitiveDataVector4(2, FVector4(1, 1, 1, 0));
    }
}

void UObolonEquipmentComponent::ShowWeapons(const TArray<FObolonSlot>& Slots, const FGuid& InHand)
{
    if (GetNetMode() == NM_DedicatedServer) return;
    LastSlots = Slots;
    LastInHand = InHand;
    TMap<EObolonWeaponPlace, const FObolonSlot*> Want;
    for (const FObolonSlot& S : Slots) if (S.Weapon && S.Place != EObolonWeaponPlace::Pack && S.Item.InstanceID != InHand && S.Item.InstanceID != Aside) Want.Add(S.Place, &S);
    for (auto It = Shown.CreateIterator(); It; ++It)
        if (!Want.Contains(It.Key())) { if (IsValid(It.Value())) It.Value()->DestroyComponent(); It.RemoveCurrent(); }
    if (!Figure.IsValid()) return;
    for (const auto& W : Want)
    {
        TObjectPtr<UObolonWeaponDisplayComponent>& C = Shown.FindOrAdd(W.Key);
        if (!IsValid(C))
        {
            C = NewObject<UObolonWeaponDisplayComponent>(Figure->GetOwner(), NAME_None, RF_Transient);
            C->DetailDistance = 2500;
            C->RegisterComponent();
        }
        C->Show(W.Value->Item);
    }
    // Место одного зависит от того, есть ли второй, поэтому ставятся все вместе.
    bool bAny = false;
    for (const auto& P : Shown) { PutModel(P.Key, P.Value); bAny |= IsBack(P.Key); }
    SetComponentTickEnabled(bAny);
    if (!bAny) Figure->Bars.Reset();
    ShowRig();
}

void UObolonEquipmentComponent::SetAside(const FGuid& Id)
{
    if (Aside == Id) return;
    Aside = Id;
    ShowWeapons(TArray<FObolonSlot>(LastSlots), LastInHand);
}

void UObolonEquipmentComponent::ShowThrowables(const TArray<UObolonWeapon*>& Kinds)
{
    LastThrown.Reset();
    for (UObolonWeapon* W : Kinds) LastThrown.Add(W);
    ShowRig();
}

// Кобура остаётся на поясе и тогда, когда пистолет в руке: у неё есть хозяин, пока он в инвентаре.
void UObolonEquipmentComponent::ShowRig()
{
    if (!Figure.IsValid() || GetNetMode() == NM_DedicatedServer) return;
    bool bPlace[6] = {};
    for (const FObolonSlot& S : LastSlots) if (S.Weapon) bPlace[FMath::Min(int32(S.Place), 5)] = true;
    const bool bRight = bPlace[int32(EObolonWeaponPlace::HolsterRight)], bLeft = bPlace[int32(EObolonWeaponPlace::HolsterLeft)], bKnife = bPlace[int32(EObolonWeaponPlace::Melee)];
    FString Key = FString::Printf(TEXT("%d%d%d%d"), bRight, bLeft, bKnife, int32(Seat)) + Way.ToString();
    for (const FObolonSlot& S : LastSlots) if (S.Weapon && S.Place != EObolonWeaponPlace::Pack) Key += FString::Printf(TEXT("|%d%d"), int32(S.Place), Shown.Contains(S.Place)) + S.Weapon->GetName();
    for (const UObolonWeapon* W : LastThrown) if (W) Key += W->GetName();
    if (Key == RigKey) return;
    RigKey = Key;
    for (UStaticMeshComponent* C : Rig) if (IsValid(C)) C->DestroyComponent();
    Rig.Reset();
    auto Put = [this](UStaticMeshComponent* C, bool bAttached)
    {
        if (!bAttached) { C->DestroyComponent(); return; }
        C->SetCullDistance(4000);
        C->RegisterComponent();
        C->SetCustomPrimitiveDataFloat(0, .25f);
        C->SetCustomPrimitiveDataFloat(1, .4f);
        C->SetCustomPrimitiveDataVector4(2, FVector4(1, 1, 1, 0));
        Rig.Add(C);
    };
    auto Hook = [this, &Put](UStaticMesh* Mesh, FName Point, bool bMirror = false)
    {
        if (!Mesh) return;
        UStaticMeshComponent* C = MakePart(Mesh);
        Put(C, Attach(C, Point, FTransform(FQuat::Identity, FVector::ZeroVector, FVector(1, bMirror ? -1 : 1, 1))));
    };
    // Держатели остаются на теле, когда оружие в руках: карабин на жилете, гнездо обреза на поясе. Петля у рюкзака — только вместе со стволом:
    // она охватывает цевьё ниже дна рюкзака, и пустая висела бы в воздухе.
    int32 Hips = 0;
    for (const FObolonSlot& S : LastSlots)
    {
        FName Kind;
        const FObolonMount* M = MountOf(Seat, S.Place, S.Weapon, Kind);
        if (!M) continue;
        const bool bHip = Kind.ToString().EndsWith(TEXT("Hip")), bPack = Kind.ToString().StartsWith(TEXT("Pack")) && !bHip, bVest = !bHip && !bPack && !Kind.ToString().StartsWith(TEXT("Back"));
        if ((bHip && Hips++) || (!bHip && !bPack && !bVest)) continue;
        UObolonWeaponDisplayComponent* Gun = bPack ? Shown.FindRef(S.Place).Get() : nullptr;
        if (bPack && !IsValid(Gun)) continue;
        static const TCHAR* Models_[] = {TEXT("/Game/Weapons/Meshes/Gear/SM_Gear_Frog.SM_Gear_Frog"), TEXT("/Game/Weapons/Meshes/Gear/SM_Gear_Loop.SM_Gear_Loop"), TEXT("/Game/Weapons/Meshes/Gear/SM_Gear_Clip.SM_Gear_Clip")};
        UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, Models_[bHip ? 0 : bPack ? 1 : 2], nullptr, LOAD_NoWarn | LOAD_Quiet);
        if (!Mesh) continue;
        FTransform At = M->At;
        if (bVest)
        {
            // Карабин там, где у висящего оружия задняя антабка.
            if (M->Strap.IsEmpty()) continue;
            At = FTransform(FRotator(0, 90, 0), M->Strap[0]);
        }
        else
        {
            // Крепление смотрит на тело: модель сделана для левого бока оружия.
            const FVector In(bHip ? 1 : 0, bHip ? 0 : M->At.GetLocation().Y > 0 ? -1 : 1, 0);
            At.SetScale3D(FVector(1, (In | At.GetUnitAxis(EAxis::Y)) > 0 ? -1 : 1, 1));
        }
        if (bPack)
        {
            // Петля едет на самом стволе: с ним отодвигается под размер рюкзака, качается и переходит в седло.
            UStaticMeshComponent* C = MakePart(Mesh);
            C->SetupAttachment(Gun);
            C->SetRelativeTransform(FTransform(FQuat::Identity, FVector(Gun->GetPoint(TEXT("Grip_Left")).GetLocation().X, 0, 1.5), At.GetScale3D()));
            C->SetVisibility(Gun->IsVisible());
            Put(C, true);
            continue;
        }
        At.ScaleTranslation(Build);
        UStaticMeshComponent* C = MakePart(Mesh);
        Put(C, Figure->Carry(C, bHip ? TEXT("pelvis") : TEXT("spine_03"), At));
    }
    if (bRight || bLeft || bKnife || Hips || LastThrown.Num()) Hook(BeltMesh.LoadSynchronous(), TEXT("Belt"));
    auto Holster = [this](EObolonWeaponPlace Place)
    {
        for (const FObolonSlot& S : LastSlots) if (S.Weapon && S.Place == Place) if (UStaticMesh* Own = S.Weapon->HolsterMesh.LoadSynchronous()) return Own;
        return HolsterMesh.LoadSynchronous();
    };
    if (bRight) Hook(Holster(EObolonWeaponPlace::HolsterRight), TEXT("Weapon_Holster_R"));
    if (bLeft) Hook(Holster(EObolonWeaponPlace::HolsterLeft), TEXT("Weapon_Holster_L"), true);
    if (bKnife) Hook(SheathMesh.LoadSynchronous(), TEXT("Weapon_Melee_Hip"));
    for (int32 I = 0; I < FMath::Min(2, LastThrown.Num()); ++I) if (LastThrown[I]) Hook(LastThrown[I]->WeaponMesh.LoadSynchronous(), I ? TEXT("Grenade_L") : TEXT("Grenade_R"));
}

UStaticMeshComponent* UObolonEquipmentComponent::MakePart(UStaticMesh* Mesh) const
{
    UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Figure->GetOwner(), NAME_None, RF_Transient);
    C->SetMobility(EComponentMobility::Movable);
    C->SetStaticMesh(Mesh);
    C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    C->SetCanEverAffectNavigation(false);
    C->bReceivesDecals = false;
    return C;
}

int32 UObolonEquipmentComponent::CountShown(const FGuid& Id) const
{
    int32 N = 0;
    for (const auto& P : Shown) N += P.Value && P.Value->GetItem().InstanceID == Id;
    return N;
}

FText ObolonGearText::Slot(EObolonGearSlot S)
{
    static const TCHAR* Names[] = {TEXT("Голова"), TEXT("Лицо"), TEXT("Туловище"), TEXT("Спина"), TEXT("Руки"), TEXT("Ноги"), TEXT("Основное оружие"), TEXT("Второе оружие"), TEXT("Кобура"), TEXT("Нож"), TEXT("Куртка"), TEXT("Разгрузка")};
    return FText::FromString(Names[FMath::Min(int32(S), 11)]);
}

FText ObolonGearText::Wear(EObolonWearLevel W)
{
    static const TCHAR* Names[] = {TEXT("Цела"), TEXT("Потёрта"), TEXT("Повреждена"), TEXT("Разбита")};
    return FText::FromString(Names[FMath::Min(int32(W), 3)]);
}
