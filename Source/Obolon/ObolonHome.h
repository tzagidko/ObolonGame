#pragma once
#include "CoreMinimal.h"
#include "ObolonInteract.h"
#include "ObolonHome.generated.h"

class UBoxComponent;

/**
 * Где начинается новая игра: квартира героя на шестом этаже, Прирічна, 19 (Docs/Home/Pryrichna19.md). Правится в
 * Config/DefaultGame.ini, [/Script/Obolon.ObolonHomeSettings]. Места считает Tools/Interiors/pryrichna.py.
 */
UCLASS(Config=Game, DefaultConfig)
class OBOLON_API UObolonHomeSettings : public UObject
{
    GENERATED_BODY()
public:
    static const UObolonHomeSettings& Get() { return *GetDefault<UObolonHomeSettings>(); }
    /** Выключено — игра начинается у метро с автоматом в руках, как до этапа 7. */
    UPROPERTY(Config, EditAnywhere, Category="Obolon") bool bStartAtHome = true;
    /** Ступни у кровати, см. */
    UPROPERTY(Config, EditAnywhere, Category="Obolon") FVector Feet = FVector(78371.5, -46353.4, 1992);
    UPROPERTY(Config, EditAnywhere, Category="Obolon") float Yaw = 90.19f;
    /** Машина ждёт во дворе, метры. */
    UPROPERTY(Config, EditAnywhere, Category="Obolon") FVector2D CarAt = FVector2D(804.6, -466.2);
    UPROPERTY(Config, EditAnywhere, Category="Obolon") float CarYaw = 210;
    /** С чем в карманах герой просыпается: предмет и сколько. */
    UPROPERTY(Config, EditAnywhere, Category="Obolon") TMap<FName, int32> Pockets = {{TEXT("Lighter"), 1}, {TEXT("CigKashtan"), 17}};
    /** Затемнение, из которого герой просыпается, с. */
    UPROPERTY(Config, EditAnywhere, Category="Obolon") float WakeTime = 2.6f;

    /** Новая игра начинается дома. Проверки (любой ключ -Obolon…) начинают у метро; -ObolonStart=Home или Metro решает прямо. */
    static bool StartsHere(const UObject* Context);
};

/**
 * Подоконник или перила, на которые можно облокотиться: лоджия героя. X объекта смотрит наружу, начало — на верхнем крае.
 * Стоит герой, пока его не позовут кнопки: шаг, прыжок, оружие, повторное действие. Params: Name, Seat (1 — лавка), Stand — на сколько стоять от края, см.
 */
UCLASS(NotPlaceable)
class OBOLON_API AObolonRail : public AActor, public IObolonUsable, public IObolonCellActor
{
    GENERATED_BODY()
public:
    AObolonRail();
    virtual void Setup(const FObolonCellObject& Object) override;
    virtual void OnUsed_Implementation(AActor* User) override;
    virtual void GetInteractionData(const AActor* User, FObolonInteractionData& Data) const override;
    virtual bool WantsFacing(const AActor* User, FName Action) const override { return false; } // к краю поворачивает LeanOn
    /** Край: место и направление наружу. */
    FTransform GetEdge() const { return GetActorTransform(); }
    float GetStand() const { return Stand; }
    /** Лавка: на неё садятся лицом по X. */
    bool IsSeat() const { return bSeat; }
    /** Насколько можно сместиться вдоль края от середины, см. */
    float GetHalf() const { return Half; }
private:
    UPROPERTY() TObjectPtr<UBoxComponent> Trigger;
    FName RailID;
    FText Title;
    float Stand = 44;
    float Half = 6;
    bool bSeat = false;
};
