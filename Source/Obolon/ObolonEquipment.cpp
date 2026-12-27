#include "ObolonEquipment.h"
#include "ObolonInventory.h"
#include "ObolonMount.h"
#include "ObolonStats.h"
#include "ObolonWeapon.h"
#include "ObolonWeaponDisplay.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"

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
    PrimaryComponentTick.bCanEverTick = false;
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
    Mass = Thickness = 0;
    float Cost = 1;
    for (const auto& P : Worn)
    {
        const UObolonArmor* A = P.Value.GetArmor();
        if (!A) continue;
        MoveScale *= A->MoveScale;
        VisibilityScale *= A->VisibilityScale;
        Cost *= A->StaminaScale;
        Mass += A->Mass;
        Thickness += A->Thickness;
    }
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

FTransform UObolonEquipmentComponent::PlaceOffset(EObolonWeaponPlace Place, const UObolonWeapon* Weapon) const
{
    const bool bBack = Place == EObolonWeaponPlace::Primary || Place == EObolonWeaponPlace::Secondary;
    // Смещение модели — в её осях; толщина рюкзака и брони — назад от спины, то есть вдоль боковой оси оружия.
    FTransform T = Weapon ? Weapon->BodyOffset : FTransform::Identity;
    if (bBack && Thickness > 0) T.AddToTranslation(FVector(0, Place == EObolonWeaponPlace::Primary ? -Thickness : Thickness, 0));
    return T;
}

bool UObolonEquipmentComponent::FindPoint(FName Name, FTransform& Out) const
{
    const FObolonBodyPoint* P = Points.Find(Name);
    return P && Figure.IsValid() && Figure->FindBodyPoint(P->Bone, P->At, Out);
}

bool UObolonEquipmentComponent::FindPlace(EObolonWeaponPlace Place, const UObolonWeapon* Weapon, FTransform& Out) const
{
    if (!FindPoint(PointOf(Place), Out)) return false;
    Out = PlaceOffset(Place, Weapon) * Out;
    return true;
}

bool UObolonEquipmentComponent::Attach(USceneComponent* What, FName Name, const FTransform& Extra) const
{
    const FObolonBodyPoint* P = Points.Find(Name);
    return P && Figure.IsValid() && Figure->Carry(What, P->Bone, Extra * P->At);
}

void UObolonEquipmentComponent::Dress(UObolonRiderFigure* To)
{
    if (Figure.Get() == To) return;
    // Скрытый актор не рисует своих компонентов, даже прикреплённых к видимому: на лошади модели принадлежат лошади.
    Strip();
    Figure = To;
    Rebuild();
    ShowWeapons(TArray<FObolonSlot>(LastSlots), LastInHand);
}

void UObolonEquipmentComponent::Rebuild()
{
    for (UStaticMeshComponent* C : Models) if (IsValid(C)) C->DestroyComponent();
    Models.Reset();
    ModelSlot.Reset();
    if (!Figure.IsValid() || !GetWorld() || GetNetMode() == NM_DedicatedServer) return;
    for (const auto& P : Worn)
    {
        const UObolonArmor* A = P.Value.GetArmor();
        if (!A) continue;
        const UObolonArmor* Vest = Worn.Contains(EObolonGearSlot::Torso) ? Worn[EObolonGearSlot::Torso].GetArmor() : nullptr;
        const bool bOver = Vest && Vest->Parts.Num();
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
    for (const auto& P : Shown) if (P.Value) Attach(P.Value, PointOf(P.Key), PlaceOffset(P.Key, P.Value->GetWeapon()));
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
        Attach(C, PointOf(W.Key), PlaceOffset(W.Key, W.Value->Weapon));
    }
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
    FString Key = FString::Printf(TEXT("%d%d%d"), bRight, bLeft, bKnife);
    for (const UObolonWeapon* W : LastThrown) if (W) Key += W->GetName();
    if (Key == RigKey) return;
    RigKey = Key;
    for (UStaticMeshComponent* C : Rig) if (IsValid(C)) C->DestroyComponent();
    Rig.Reset();
    auto Hook = [this](UStaticMesh* Mesh, FName Point, bool bMirror = false)
    {
        if (!Mesh) return;
        UStaticMeshComponent* C = MakePart(Mesh);
        if (!Attach(C, Point, FTransform(FQuat::Identity, FVector::ZeroVector, FVector(1, bMirror ? -1 : 1, 1)))) { C->DestroyComponent(); return; }
        C->SetCullDistance(4000);
        C->RegisterComponent();
        C->SetCustomPrimitiveDataFloat(0, .25f);
        C->SetCustomPrimitiveDataFloat(1, .4f);
        C->SetCustomPrimitiveDataVector4(2, FVector4(1, 1, 1, 0));
        Rig.Add(C);
    };
    if (bRight || bLeft || bKnife || LastThrown.Num()) Hook(BeltMesh.LoadSynchronous(), TEXT("Belt"));
    if (bRight) Hook(HolsterMesh.LoadSynchronous(), TEXT("Weapon_Holster_R"));
    if (bLeft) Hook(HolsterMesh.LoadSynchronous(), TEXT("Weapon_Holster_L"), true);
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
