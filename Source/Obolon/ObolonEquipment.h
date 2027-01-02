#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/DataAsset.h"
#include "ObolonCombat.h"
#include "ObolonWeaponInstance.h"
#include "ObolonEquipment.generated.h"

class UObolonInventory;
class UObolonRiderFigure;
class UObolonStats;
class UObolonWeaponDisplayComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UTexture2D;

/** Места экипировки. Четыре последних занимает оружие: их ведёт UObolonInventory (EObolonWeaponPlace), здесь они нужны только для показа и проверки. */
UENUM(BlueprintType)
enum class EObolonGearSlot : uint8 { Head, Face, Torso, Back, Hands, Legs, PrimaryWeapon, SecondaryWeapon, Sidearm, Melee, Jacket, Rig };

/** Деталь модели на теле. У перчаток и наколенников их две. */
USTRUCT(BlueprintType)
struct FObolonGearPart
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") TSoftObjectPtr<UStaticMesh> Mesh;
    /** Точка тела из UObolonEquipmentComponent::Points: Armor_Chest, Helmet, Backpack… */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FName Point;
};

/** Как герой держится: от этого зависит, где на теле висит оружие. На самокате он стоит, поэтому места там пешие. */
enum class EObolonSeat : uint8 { Foot, Scooter, Horse, Car };

/** Предмет экипировки. Новый — новый файл этого типа в /Game/Weapons/Gear. */
UCLASS(BlueprintType)
class OBOLON_API UObolonArmor : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gear") FName GearID;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gear") FText DisplayName;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gear") EObolonGearSlot Slot = EObolonGearSlot::Torso;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gear") TArray<FObolonGearPart> Parts;
    /** Модель целиком для полки и земли. Пусто — первая из Parts. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gear") TSoftObjectPtr<UStaticMesh> ShelfMesh;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gear") TSoftObjectPtr<UTexture2D> Icon;

    /** 0 — прочности нет: одежда. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Protection", meta=(ClampMin=0)) float MaxDurability = 80;
    /** Доля урона, которую удерживает целая броня. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Protection", meta=(ClampMin=0, ClampMax=1)) float Protection = .3f;
    /** Поправка по виду урона: 0,5 — вдвое хуже. Нет в списке — 1. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Protection") TMap<EObolonDamageKind, float> KindScale;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Protection") TArray<EObolonHitZone> Zones;
    /** Сколько прочности уходит на единицу удержанного урона. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Protection", meta=(ClampMin=0)) float WearRate = 1;

    /** Килограммы, множители скорости и расхода выносливости. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Load") float Mass = 3;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Load", meta=(ClampMin=0.3, ClampMax=1)) float MoveScale = 1;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Load", meta=(ClampMin=1)) float StaminaScale = 1;
    /** Рюкзак, куртка, разгрузка: сколько ячеек внутри. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Load") int32 ExtraSlots = 0;
    /** Сколько ячеек занимает снятая и пустая. С вещами внутри в другой рюкзак не кладётся. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Load", meta=(ClampMin=1)) int32 ItemSize = 2;
    /** Цена у торговца, талоны. 0 — не продаётся. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Load", meta=(ClampMin=0)) int32 Price = 0;
    /** Как с этой вещью носят длинное оружие: Pack — сбоку от рюкзака, Heavy, Vest — поверх жилета. Пусто — вещь этого не меняет. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Load") FName Carry;
    /** Тонкая вещь (куртка, плащ): насколько оружие отодвигается от тела, см. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Load") float Thickness = 0; // меньше нуля — рюкзак уже обычного
    /** Насколько труднее заметить в темноте: маскировка. 1 — без разницы. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Load") float VisibilityScale = 1;
};

/** Конкретный предмет экипировки со своей прочностью. */
USTRUCT(BlueprintType)
struct OBOLON_API FObolonGearItem
{
    GENERATED_BODY()
    UPROPERTY(SaveGame, EditAnywhere, BlueprintReadOnly, Category="Obolon") FGuid InstanceID;
    UPROPERTY(SaveGame, EditAnywhere, BlueprintReadOnly, Category="Obolon") FName GearID;
    UPROPERTY(SaveGame, EditAnywhere, BlueprintReadOnly, Category="Obolon") float Durability = 0;
    /** Что лежит внутри снятой вещи. У надетой пусто: её содержимым распоряжается UObolonInventory. */
    UPROPERTY(SaveGame, EditAnywhere, BlueprintReadOnly, Category="Obolon") TArray<FObolonPacked> Inside;
    /** Где лежит сама вещь, пока она снята. */
    UPROPERTY(SaveGame, EditAnywhere, BlueprintReadOnly, Category="Obolon") EObolonPocket Pocket = EObolonPocket::None;
    static FObolonGearItem Make(const UObolonArmor* Armor);
    UObolonArmor* GetArmor() const;
    bool IsValid() const { return InstanceID.IsValid() && !GearID.IsNone(); }
    /** 0–1; у одежды всегда 1. */
    float GetShare() const;
    /** Цела, повреждена, разбита. */
    EObolonWearLevel GetWear() const;
};

/** Точка крепления на теле: кость и место в осях стоящего человека (X вперёд, Y вправо, Z от земли, см). Скелет не меняется. */
USTRUCT(BlueprintType)
struct FObolonBodyPoint
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FName Bone;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FTransform At;
};

/** Куда герой кладёт длинное оружие и рюкзак, пока сидит в машине. Всё в осях On. */
struct FObolonAside
{
    TWeakObjectPtr<USceneComponent> On;
    /** 0 — на теле, 1 — лежит. */
    float Guns = 0, Pack = 0;
    /** Конец приклада каждого ствола, куда смотрит ствол и где у оружия верх. */
    FVector Butt[2] = {FVector::ZeroVector, FVector::ZeroVector}, Along = FVector::UpVector, Up = FVector::ForwardVector;
    /** Середина низа рюкзака у спинки, куда смотрят лямки. */
    FVector Floor = FVector::ZeroVector, Straps = FVector(-1, 0, 0);
    /** Где всё это проносят: перед открытой дверью и уже внутри; куда там смотрит ствол. */
    FVector Gate = FVector::ZeroVector, Within = FVector::ZeroVector, Level = FVector::RightVector;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FObolonGearChanged);

/** Броня и всё, что видно на теле: предметы экипировки и убранное оружие. Описание: Docs/Combat/Armor.md. */
UCLASS(ClassGroup=(Obolon), meta=(BlueprintSpawnableComponent))
class OBOLON_API UObolonEquipmentComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UObolonEquipmentComponent();
    /** Weapon_Back_Primary, Weapon_Holster_R, Armor_Chest, Helmet… Значения по умолчанию — под SK_Rider. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") TMap<FName, FObolonBodyPoint> Points;
    /** Пояс с кобурами и ножнами: появляется, когда есть что на нём носить. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") TSoftObjectPtr<UStaticMesh> BeltMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Weapons/Meshes/Gear/SM_Gear_Belt.SM_Gear_Belt")));
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") TSoftObjectPtr<UStaticMesh> HolsterMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Weapons/Meshes/Gear/SM_Gear_Holster.SM_Gear_Holster")));
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") TSoftObjectPtr<UStaticMesh> SheathMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Weapons/Meshes/Gear/SM_Gear_Sheath.SM_Gear_Sheath")));
    UPROPERTY(BlueprintAssignable, Category="Obolon") FObolonGearChanged OnChanged;

    /** Что можно надеть, в том порядке, в каком это показывают. */
    static TConstArrayView<EObolonGearSlot> Wearable();
    /** Чьи это ячейки: рюкзак, куртка, разгрузка. None — у вещи карманов нет. */
    static EObolonPocket PocketOf(EObolonGearSlot Slot);
    /** Сумка хозяина: ячейки надетого и его содержимое живут в ней. У охранников её нет. */
    void UseBag(UObolonInventory* To);
    /** Надевает. Что было в этом месте, возвращает в Old вместе с содержимым. */
    bool Wear(const FObolonGearItem& Item, FObolonGearItem* Old = nullptr);
    bool TakeOff(EObolonGearSlot Slot, FObolonGearItem& Out);
    const FObolonGearItem* GetWorn(EObolonGearSlot Slot) const { return Worn.Find(Slot); }
    /** Маска закрывает рот: курить в ней нельзя. */
    bool CoversMouth() const { return Worn.Contains(EObolonGearSlot::Face); }
    /** Шапка, шлем, сварочная маска или капюшон: волосы прижаты. */
    bool CoversHair() const;
    /** Накидка поверх плаща. */
    bool HasCape() const;
    TArray<FObolonGearItem> GetItems() const { TArray<FObolonGearItem> Out; Worn.GenerateValueArray(Out); return Out; }
    void SetItems(const TArray<FObolonGearItem>& In);
    /** Чинит надетое на Amount единиц прочности. false — такого нет или чинить нечего. */
    bool Repair(const FGuid& Id, float Amount);

    /** Урон после брони. Удержанное изнашивает её. */
    float Absorb(EObolonHitZone Zone, EObolonDamageKind Kind, float Damage);
    /** Какую долю удержит броня в этой зоне сейчас. */
    float GetProtection(EObolonHitZone Zone, EObolonDamageKind Kind) const;
    float GetMoveScale() const { return MoveScale; }
    float GetMass() const { return Mass; }
    float GetVisibilityScale() const { return VisibilityScale; }

    /** Фигура, на которой сейчас всё висит: пешая или в седле. На прежней не остаётся ничего. */
    void Dress(UObolonRiderFigure* Figure, EObolonSeat Seat = EObolonSeat::Foot);
    /** Как герой сейчас держится. */
    EObolonSeat GetSeat() const { return Seat; }
    /** Вещи и места для оружия сняты с пальто героя. Тело потоньше притягивает их к себе: доли глубины и ширины. Вызывать до первого Dress. */
    void Fit(float Depth, float Width);
    /** Вещь на голове под чужую голову: сдвиг и масштаб от сустава. */
    void FitHead(const FTransform& Head);
    UObolonRiderFigure* GetFigure() const { return Figure.Get(); }
    /** Убранное оружие по местам. InHand — то, что в руке: на теле его нет. */
    void ShowWeapons(const TArray<FObolonSlot>& Slots, const FGuid& InHand);
    /** Этот экземпляр сейчас лежит на верстаке: с тела он убран. Пустой ID — вернуть. */
    void SetAside(const FGuid& Id);
    /** Какие гранаты есть: первые две висят на поясе спереди. */
    void ShowThrowables(const TArray<UObolonWeapon*>& Kinds);
    /** Место оружия на теле в мире: рукоять и поворот. false — тела нет. */
    bool FindPlace(EObolonWeaponPlace Place, const UObolonWeaponDisplayComponent* Model, FTransform& Out) const;
    /** Висит у левого бока, если стоять ровно. */
    bool HangsLeft(EObolonWeaponPlace Place, const UObolonWeaponDisplayComponent* Model) const;
    /** Как лежит на теле ремень этого оружия, от приклада к стволу, в мире. false — у рюкзака и на поясе он тела не касается. */
    bool FindStrap(EObolonWeaponPlace Place, const UObolonWeaponDisplayComponent* Model, TArray<FVector>& Out) const;
    /** Носят ли так за спиной, а не на поясе. */
    static bool IsBack(EObolonWeaponPlace Place) { return Place == EObolonWeaponPlace::Primary || Place == EObolonWeaponPlace::Secondary; }
    /** Back, Vest, Heavy или Pack: решает надетое. */
    FName GetWay() const { return Way; }
    const TArray<TObjectPtr<UStaticMeshComponent>>& GetModels() const { return Models; }
    /** Держатели оружия: петли, карабины, кобуры. */
    const TArray<TObjectPtr<UStaticMeshComponent>>& GetRig() const { return Rig; }
    bool FindPoint(FName Point, FTransform& Out) const;
    /** Длинное оружие и рюкзак сняты и лежат рядом. По умолчанию — всё снова на теле. */
    void LayAside(const FObolonAside& To) { Laid = To; }
    /** За что держать то, что сейчас перекладывают, в мире. false — нечего. */
    bool FindCarried(bool bPack, FVector& Out) const;
    UObolonWeaponDisplayComponent* GetShown(EObolonWeaponPlace Place) const { return Shown.FindRef(Place); }
    /** На сколько градусов ствол за спиной отведён от таза и ног. */
    float GetRoom(EObolonWeaponPlace Place) const { return IsBack(Place) ? Room[Place == EObolonWeaponPlace::Secondary] : 0; }
    /** Сколько моделей этого экземпляра на теле: 0 или 1. */
    int32 CountShown(const FGuid& Id) const;
    int32 CountGearMeshes() const { return Models.Num(); }
    int32 CountRig() const { return Rig.Num(); }
    static FName PointOf(EObolonWeaponPlace Place);

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn) override;

private:
    void Recount();
    void Rebuild();
    void UpdateWear();
    /** Место точки в осях кости и сама кость. */
    bool Attach(USceneComponent* What, FName Point, const FTransform& Extra = FTransform::Identity) const;
    /** Оружие на теле: за какой костью ходит, где висит в покое и вокруг чего качается. */
    struct FPlaced { TArray<FVector> Strap; FName Bone; FTransform At; FVector Top = FVector::ZeroVector, Away = FVector(-1, 0, 0); float Length = 0, Usual = 0; const struct FObolonMount* Mount = nullptr; bool bSwings = false; };
    bool PlaceOf(EObolonWeaponPlace Place, const UObolonWeaponDisplayComponent* Model, FPlaced& Out) const;
    /** Место для одной посадки; PlaceOf плавно ведёт от прежней к нынешней. */
    bool PlaceFor(EObolonSeat For, EObolonWeaponPlace Place, const UObolonWeaponDisplayComponent* Model, FPlaced& Out) const;
    /** То же с качанием и отступив от ног. */
    FTransform Swung(const FPlaced& P, EObolonWeaponPlace Place) const;
    /** Садится или слезает: на сколько отвести ствол от бедра, которое проходит за спиной, см. */
    float FindLeg(const FPlaced& P, const FTransform& Chest) const;
    /** Крепление этого оружия в этом месте; Key — какое именно. */
    const struct FObolonMount* MountOf(EObolonSeat For, EObolonWeaponPlace Place, const UObolonWeapon* W, FName& Key, bool* bSized = nullptr) const;
    void LaySlings(float Dt);
    /** Переносит модель с тела (OnBack, в мире) на место To в осях Laid.On. */
    void Shift(USceneComponent* What, const FTransform& OnBack, const FTransform& To, const FQuat& Mid, float Part) const;
    void LayPack();
    FObolonAside Laid;
    struct FPackHome { TWeakObjectPtr<USceneComponent> What, Parent; FName Bone; FTransform At; };
    TArray<FPackHome> PackHome;
    void PutModel(EObolonWeaponPlace Place, UObolonWeaponDisplayComponent* Model) const;
    /** На сколько градусов отвести ствол, чтобы он не вошёл в таз и ноги. */
    float FindRoom(const FPlaced& P, const FTransform& Chest) const;
    UPROPERTY(Transient) TMap<EObolonGearSlot, FObolonGearItem> Worn;
    UPROPERTY(Transient) TMap<EObolonWeaponPlace, TObjectPtr<UObolonWeaponDisplayComponent>> Shown;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Models;
    TArray<EObolonGearSlot> ModelSlot;
    TWeakObjectPtr<UObolonRiderFigure> Figure;
    /** Что показывали последним: повторяется на новой фигуре. */
    UPROPERTY(Transient) TArray<FObolonSlot> LastSlots;
    FGuid LastInHand, Aside;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Rig;
    UPROPERTY(Transient) TArray<TObjectPtr<UObolonWeapon>> LastThrown;
    FString RigKey;
    void Strip();
    void ShowRig();
    UStaticMeshComponent* MakePart(UStaticMesh* Mesh) const;
    UPROPERTY(Transient) TObjectPtr<UObolonStats> Stats;
    float MoveScale = 1, Mass = 0, VisibilityScale = 1, Thickness = 0, PackThick = 0;
    UPROPERTY(Transient) TObjectPtr<UObolonInventory> Bag;
    /** Снимает содержимое вещи в неё саму и убирает её ячейки. */
    void Empty(EObolonGearSlot Slot, FObolonGearItem& Item);
    /** Второй автомат или пистолет, для которого больше нет крепления, остаётся на земле. */
    void DropLoose();
    FName Way = TEXT("Back"), HipWay = TEXT("Back_Hip");
    /** Рюкзак не обычного размера: Small или Large. Место, высчитанное под него, кончается этим словом. */
    FString PackSize;
    FVector Build = FVector::OneVector; // тело потоньше: глубина и ширина
    EObolonSeat Seat = EObolonSeat::Foot, SeatWas = EObolonSeat::Foot;
    /** Насколько оружие уже перешло на место для нынешней посадки, 0–1. */
    float Moved = 1;
    /** Качание: вбок вдоль спины и от спины, градусы; Room — отступ от ног у каждого своего места. */
    float Side = 0, SideRate = 0, Lift = 0, LiftRate = 0, Room[2] = {0, 0}, Leg[2] = {0, 0};
    FVector SwingAt = FVector::ZeroVector, SwingRate = FVector::ZeroVector, SwingPush = FVector::ZeroVector;
    bool bSwinging = false;
    float Rested = 0;
};

namespace ObolonGearText
{
    OBOLON_API FText Slot(EObolonGearSlot S);
    OBOLON_API FText Wear(EObolonWearLevel W);
}
