#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ObolonMedicine.generated.h"

class AObolonCharacter;
struct FObolonDamageReport;

/** Что делает лекарство. Предмет с тем же ID лежит в DA_Items. */
USTRUCT(BlueprintType)
struct FObolonMedicine
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FName ItemID;
    /** Секунд до результата. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float Seconds = 2;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float Heal = 0;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") bool bStopsBleeding = false;
    /** Сильное кровотечение: без этого бинт только ослабляет его до обычного. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") bool bStopsHeavyBleeding = false;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") bool bEasesPain = false;
    /** Напиток: сколько бутылок добавляет в кровь. Вода — минус. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float Bottles = 0;
    /** «Ривок»: силы и трезвый вид на минуту. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") bool bRush = false;
    /** Что остаётся в руке: пустая бутылка. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FName Leaves;
    bool IsDrink() const { return Bottles != 0 || bRush; }
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FObolonTreated, FName, ItemID, bool, bDone);

/**
 * Лечение: предмет из инвентаря, время, поза и отмена. Оружие на это время убирается, предмет тратится только в конце.
 * Клавиша V — то, что нужнее; из окна снаряжения — выбранное. Описание: Docs/Combat/Healing.md.
 */
UCLASS(ClassGroup=(Obolon), meta=(BlueprintSpawnableComponent))
class OBOLON_API UObolonMedicineComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UObolonMedicineComponent();
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") TArray<FObolonMedicine> Table;
    /** Скорость во время лечения, доля от ходьбы. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float MoveScale = .5f;
    /** Попадание сильнее этого прерывает. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float InterruptDamage = 12;
    UPROPERTY(BlueprintAssignable, Category="Obolon") FObolonTreated OnFinished;

    UFUNCTION(BlueprintCallable, Category="Obolon") bool Use(FName ItemID);
    /** Кровь — бинт, мало здоровья — набор или аптечка, штрафы — обезболивающее. */
    UFUNCTION(BlueprintCallable, Category="Obolon") bool UseBest();
    UFUNCTION(BlueprintCallable, Category="Obolon") void Cancel();
    UFUNCTION(BlueprintPure, Category="Obolon") bool IsBusy() const { return !Current.IsNone(); }
    UFUNCTION(BlueprintPure, Category="Obolon") FName GetCurrent() const { return Current; }
    UFUNCTION(BlueprintPure, Category="Obolon") float GetProgress() const { return Full > 0 ? FMath::Clamp(Time / Full, 0.f, 1.f) : 0; }
    /** Насколько руки уже заняты, 0–1: для позы. */
    float GetWeight() const { return Weight; }
    float GetTime() const { return Time; }
    float GetFull() const { return Full; }
    /** Что в руках, в том числе пока они опускаются. */
    FName GetLast() const { return Last; }
    bool IsDrinking() const { const FObolonMedicine* M = Find(Last); return Weight > 0 && M && M->IsDrink(); }
    /** Есть ли от него сейчас польза; Why — почему нет. */
    bool Helps(FName ItemID, FText* Why = nullptr) const;
    const FObolonMedicine* Find(FName ItemID) const { return Table.FindByPredicate([=](const FObolonMedicine& M) { return M.ItemID == ItemID; }); }

    virtual void TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn) override;

protected:
    virtual void BeginPlay() override;

private:
    UFUNCTION() void Hurt(const FObolonDamageReport& Report);
    void Finish();
    void Stop(bool bDone);
    AObolonCharacter* Who() const;
    FName Current, Last;
    float Time = 0, Full = 0, Weight = 0;
};
