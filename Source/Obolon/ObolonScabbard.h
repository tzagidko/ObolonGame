#pragma once
#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "ObolonWeaponInstance.h"
#include "ObolonScabbard.generated.h"

class AObolonCharacter;
class UObolonWeapon;
class UObolonWeaponDisplayComponent;
class UStaticMeshComponent;
struct FObolonInteractionData;
struct FObolonRiderPose;

/**
 * Чехол у седла: одно длинное оружие. Висит справа за ногой всадника, едет с костью седла и растёт вместе с лошадью, а само оружие — всегда своего размера.
 * Экземпляр лежит либо в сумке героя, либо здесь: из сумки он уходит, когда рука донесла его до чехла, и возвращается в неё в начале обратного движения.
 * Место каждого оружия в чехле — крепление Scabbard в его файле, его считает Tools/Weapons/mounts.py. Описание: Docs/Architecture/MountSystem.md.
 */
UCLASS(ClassGroup=(Obolon))
class OBOLON_API UObolonScabbard : public USceneComponent
{
    GENERATED_BODY()
public:
    UObolonScabbard();
    /** Вешает на кость седла. Turn — от осей кости к осям лошади, Size — рост лошади. */
    void Hang(USceneComponent* Model, FName Saddle, const FQuat& Turn, float Size);

    const FObolonWeaponInstance& GetItem() const { return Item; }
    bool IsEmpty() const { return !Item.IsValid(); }
    /** Загрузка игры: кладёт без движения. */
    void SetItem(const FObolonWeaponInstance& In);
    /** Есть ли у этого оружия место в чехле. */
    static bool Fits(const UObolonWeapon* Weapon);
    /** Рукоять и поворот этого оружия в чехле, в мире. */
    bool FindPlace(const UObolonWeapon* Weapon, FTransform& Out) const;

    /** Идёт движение: рука несёт оружие в чехол или из него. */
    bool IsBusy() const { return Phase != EPhase::None; }
    /** Что можно сделать сейчас: «Убрать АК-47 в чехол», «Достать АК-47 из чехла». Пусто — нечего. */
    FText GetAction(const AObolonCharacter* Who) const;
    /** Почему нельзя, хотя есть что доставать: некуда повесить. */
    FText WhyNot(const AObolonCharacter* Who) const;
    /** Стоит справа от лошади и дотягивается до чехла. */
    bool IsBeside(const AObolonCharacter* Who) const;
    /** Стоит справа от лошади, дотягивается до чехла и смотрит на него. */
    bool IsReached(const AActor* User) const;
    void Describe(const AActor* User, FObolonInteractionData& Data) const;
    /** Стоя рядом, сначала лицом к чехлу: убирает то, что в руках (или снимает со спины и убирает), либо достаёт в руки. */
    bool UseBeside(AObolonCharacter* Who);
    /** Из седла: со спины в чехол или обратно. bAuto — посадка: убирается только второе оружие. */
    bool UseMounted(AObolonCharacter* Who, bool bAuto = false);
    /** Доводит движение до конца сразу: всадник сходит или падает. */
    void Finish();
    /** Рука всадника в этом кадре. Зовёт UObolonMountComponent, когда поза езды уже есть. */
    void Pose(FObolonRiderPose& P);
    /** Доля движения из седла, 0–1. */
    float GetProgress() const { return Time > 0 && Full > 0 ? FMath::Clamp(Time / Full, 0.f, 1.f) : 0; }
    const UObolonWeaponDisplayComponent* GetGun() const { return Gun; }

    FSimpleMulticastDelegate OnChanged;

    virtual void TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn) override;

protected:
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
    enum class EPhase : uint8 { None, RideIn, RideOut, Turn, Fetch, In, Out };
    const FObolonWeaponInstance* Choose(const AObolonCharacter* Who, bool bAuto) const;
    void Begin(EPhase To, AObolonCharacter* Who, const FGuid& Id);
    void End();
    /** Герой уже лицом к чехлу: само движение. false — не вышло. */
    bool Start(AObolonCharacter* Who);
    /** Поворачивает героя к устью чехла. true — стоит лицом. */
    bool Faces(AObolonCharacter* Who) const;
    /** Рука дошла до чехла: экземпляр переходит из сумки сюда. */
    void Accept();
    void Rest();
    void Knock() const;
    void Holds(bool bOn);
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Leather;
    UPROPERTY(Transient) TObjectPtr<UObolonWeaponDisplayComponent> Gun;
    UPROPERTY(Transient) FObolonWeaponInstance Item;
    TWeakObjectPtr<AObolonCharacter> Hero;
    FGuid Moving;
    EPhase Phase = EPhase::None;
    float Time = 0, Full = 0;
    bool bLeft = false, bHolds = false, bKnocked = false;
};
