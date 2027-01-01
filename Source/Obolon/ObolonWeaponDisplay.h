#pragma once
#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "ObolonWeaponInstance.h"
#include "ObolonWeaponDisplay.generated.h"

class UObolonRiderFigure;
class UObolonSling;
class UStaticMeshComponent;

/**
 * Модель одного экземпляра: корпус, магазин, подвижная часть, модификации и износ. Одна и та же в руках, на спине, в кобуре, на земле,
 * в шкафу, на стойке и на картинке кругового меню. Стрелять не умеет, не тикает, физики и столкновений не имеет.
 * Ноль компонента — середина правой ладони на рукояти, X — вдоль ствола.
 */
UCLASS(ClassGroup=(Obolon), meta=(BlueprintSpawnableComponent))
class OBOLON_API UObolonWeaponDisplayComponent : public USceneComponent
{
    GENERATED_BODY()
public:
    UObolonWeaponDisplayComponent();
    /** Показывает экземпляр. Тот же самый вид второй раз не собирается. */
    void Show(const FObolonWeaponInstance& Item);
    void Clear();
    const FObolonWeaponInstance& GetItem() const { return Item; }
    UObolonWeapon* GetWeapon() const { return Weapon; }
    bool IsEmpty() const { return !Weapon; }

    /** Точка модели относительно этого компонента: Grip_Left, Magazine, Muzzle, Sight, Stock, ShellEject… Модификации сдвигают Muzzle. */
    FTransform GetPoint(FName Name, const FVector& Fallback = FVector::ZeroVector) const;
    bool HasPoint(FName Name) const;
    /** Гнездо магазина. У револьвера и обреза оно ходит вместе с открытой частью: Open 0–1. */
    FTransform GetMagazineHome(float Open = 0) const;
    /** Магазин во время перезарядки, в осях компонента. */
    void MoveMagazine(const FTransform& At);
    /** bLoading — идёт перезарядка: обойма и держатель револьвера видны только в это время. */
    void ShowMagazine(bool bOn, bool bLoading = false);
    /** Магазин, каким он нарисован сейчас, в мире. Не нарисован — nullptr. */
    const UStaticMeshComponent* GetShownMagazine() const { return Magazine && !Magazine->bHiddenInGame ? Magazine.Get() : nullptr; }
    /** Магазин, даже спрятанный. */
    const UStaticMeshComponent* GetMagazine() const { return Magazine; }
    /** Затвор, барабан, стволы обреза. Cycle — ход от выстрела, Open — открыто для перезарядки. */
    void MoveAction(float Cycle, float Open = 0, float Spin = 0);
    /** Она же в осях компонента. Spin — на сколько градусов провёрнут барабан. */
    FTransform GetAction(float Cycle, float Open, float Spin = 0) const;
    /** Что на самом деле заряжено: патроны в окне, стреляные гильзы, пустой магазин (UObolonInspectSettings::Rounds). Видно только при осмотре. */
    void ShowRounds(int32 Ammo, int32 Full, float Open);
    void HideRounds();
    int32 CountRounds() const;
    /** Где ладонь берётся за затвор пистолета: задний верх кожуха. */
    FVector GetRack() const;
    /** Рукоять затвора длинного оружия при таком ходе; ось, на которой у обреза падают стволы. */
    FVector GetKnob(float Open) const;
    FVector GetHinge() const;
    /** Пустая обойма в направляющих: видна, пока затвор её не сбросит. */
    void ShowSpent(bool bOn);
    const UStaticMeshComponent* GetSpent() const { return Spent; }
    /** Фонарик и лазер на оружии. */
    void SetDevice(bool bOn);
    bool HasDevice() const;
    bool IsDeviceOn() const { return bDevice; }
    /** Износ и краска — параметры примитива: новых материалов на выстрел не создаётся. */
    void SetWear(float Durability);
    /** Дальность, с которой мелкие части не рисуются, см. 0 — рисуются всегда. */
    float DetailDistance = 0;
    const TArray<UStaticMeshComponent*> GetParts() const;
    /** Габариты в осях компонента. */
    FBox GetBox() const;
    /** Габариты без модификаций. */
    const FBox& GetBare() const { return Bare; }
    /** Антабки: у ствола и у приклада, в осях компонента. false — ремня у оружия нет. */
    bool FindSling(FTransform& Front, FTransform& Rear) const;
    /** Кладёт ремень на этот кадр, см. UObolonSling::Lay. */
    void LaySling(const UObolonRiderFigure* Man, TConstArrayView<FVector> Worn, float On, float Dt);
    void HideSling();
    const UObolonSling* GetSling() const { return Sling; }

protected:
    virtual void OnComponentDestroyed(bool bDestroyingHierarchy) override;

private:
    FTransform GetMoved(float Cycle, float Open) const;
    UStaticMeshComponent* Add(UStaticMesh* Mesh, const FTransform& At, bool bSmall);
    UPROPERTY(Transient) TObjectPtr<UObolonWeapon> Weapon;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Parts;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Base;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Magazine;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Action;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Spent;
    /** По строке настроек на деталь; места строк — в RoundOf. */
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Rounds;
    TArray<int32> RoundOf;
    UPROPERTY(Transient) TObjectPtr<class USpotLightComponent> Lamp;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Ray;
    FObolonWeaponInstance Item;
    FTransform MagazineAt, ActionAt;
    UPROPERTY(Transient) TObjectPtr<UObolonSling> Sling;
    float MuzzleShift = 0;
    FBox Bare = FBox(ForceInit);
    /** Магазин — отдельная обойма: на готовом оружии её нет. */
    bool bLoose = false;
    bool bDevice = false;
};
