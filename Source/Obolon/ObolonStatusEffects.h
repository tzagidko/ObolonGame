#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TimerManager.h"
#include "ObolonStatusEffects.generated.h"

class UObolonStats;

/** Имена эффектов. Новый эффект — новая строка в UObolonStatusEffectComponent::Table; код нужен, только если он делает что-то небывалое. */
namespace ObolonEffect
{
    OBOLON_API extern const FName Bleeding;       // 0,5 HP/с за ступень: 1 — незначительное, 2 — обычное
    OBOLON_API extern const FName HeavyBleeding;  // 2 HP/с, само не проходит
    OBOLON_API extern const FName Stun;           // не бежит и не стреляет
    OBOLON_API extern const FName Slow;           // скорость
    OBOLON_API extern const FName Exhaustion;     // выносливость тратится быстрее
    OBOLON_API extern const FName Unsteady;       // разброс больше
    OBOLON_API extern const FName Regeneration;   // здоровье возвращается
    OBOLON_API extern const FName Weakness;       // предел выносливости ниже
    OBOLON_API extern const FName Painkiller;     // ослабляет штрафы остальных
    OBOLON_API extern const FName Drunk;          // сила — бутылок в крови, ступень — стадия: UObolonDrunkComponent
    OBOLON_API extern const FName Rush;           // «Ривок»: силы возвращаются быстрее, опьянения не видно
}

/** Действующий эффект. Magnitude: HP/с у крови и лечения, доля у остальных (0,3 — на 30 %). */
USTRUCT(BlueprintType)
struct FObolonStatusEffect
{
    GENERATED_BODY()
    UPROPERTY(SaveGame, EditAnywhere, BlueprintReadOnly, Category="Obolon") FName EffectID;
    /** 0 — пока не снимут. */
    UPROPERTY(SaveGame, EditAnywhere, BlueprintReadOnly, Category="Obolon") float Duration = 0;
    UPROPERTY(SaveGame, BlueprintReadOnly, Category="Obolon") float RemainingDuration = 0;
    /** Секунд между срабатываниями. 0 — эффект ничего не делает по времени. */
    UPROPERTY(SaveGame, EditAnywhere, BlueprintReadOnly, Category="Obolon") float TickInterval = 0;
    UPROPERTY(SaveGame, EditAnywhere, BlueprintReadOnly, Category="Obolon") float Magnitude = 0;
    UPROPERTY(SaveGame, BlueprintReadOnly, Category="Obolon") int32 StackCount = 1;
    UPROPERTY(SaveGame, EditAnywhere, BlueprintReadOnly, Category="Obolon") int32 MaxStacks = 1;
    UPROPERTY(SaveGame, BlueprintReadOnly, Category="Obolon") FName SourceID;
    /** Снимается лекарством. */
    UPROPERTY(SaveGame, EditAnywhere, BlueprintReadOnly, Category="Obolon") bool bCanBeRemoved = true;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FObolonEffectsChanged);

/** Временные и периодические эффекты. Своего Tick нет: у каждого эффекта — таймер срабатывания и таймер конца. */
UCLASS(ClassGroup=(Obolon), meta=(BlueprintSpawnableComponent))
class OBOLON_API UObolonStatusEffectComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UObolonStatusEffectComponent();
    /** Начальные значения эффектов. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") TArray<FObolonStatusEffect> Table;
    UPROPERTY(BlueprintAssignable, Category="Obolon") FObolonEffectsChanged OnChanged;
    /** Столько секунд после удара, от которого потемнело в глазах, следующий такой же уже не берёт. 0 — берёт всегда. Взрыва и вспышки не касается. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float StunRest = 0;

    /** Добавляет ступень или обновляет срок. Seconds и Strength больше нуля заменяют значения из таблицы. */
    UFUNCTION(BlueprintCallable, Category="Obolon") bool Add(FName EffectID, FName SourceID = NAME_None, float Seconds = 0, float Strength = 0);
    /** Снимает эффект. bCure — лекарством: неснимаемые остаются. */
    UFUNCTION(BlueprintCallable, Category="Obolon") bool Remove(FName EffectID, bool bCure = false);
    UFUNCTION(BlueprintCallable, Category="Obolon") void Clear();
    UFUNCTION(BlueprintPure, Category="Obolon") bool Has(FName EffectID) const { return Active.Contains(EffectID); }
    UFUNCTION(BlueprintPure, Category="Obolon") int32 GetStacks(FName EffectID) const { const FRun* R = Active.Find(EffectID); return R ? R->Effect.StackCount : 0; }
    /** Все действующие, срок — на сейчас. */
    UFUNCTION(BlueprintPure, Category="Obolon") TArray<FObolonStatusEffect> GetEffects() const;
    /** Восстанавливает из сохранения с оставшимся сроком. */
    void SetEffects(const TArray<FObolonStatusEffect>& In);

    // Итог для остальных систем: пересчитывается только при изменении эффектов.
    bool IsStunned() const { return bStunned; }
    float GetMoveScale() const { return MoveScale; }
    /** Множитель разброса. У сильно пьяного он ещё и плывёт. */
    float GetSpreadScale() const;
    /** Сила действующего эффекта, 0 — его нет. */
    float GetStrength(FName EffectID) const { const FRun* R = Active.Find(EffectID); return R ? R->Effect.Magnitude : 0; }
    /** Ставит силу и ступень, срок не трогает. Ноль снимает эффект. */
    void SetStrength(FName EffectID, float Strength, int32 Stacks);
    /** Потеря крови, HP/с. */
    float GetBleedRate() const;

    /** Русское имя для интерфейса. */
    static FText NameOf(FName EffectID);

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
    struct FRun { FObolonStatusEffect Effect; FTimerHandle Pulse, End; };
    void Start(const FObolonStatusEffect& E, float Left);
    void Pulse(FName EffectID);
    void Expire(FName EffectID) { Remove(EffectID); }
    void Recount();
    const FObolonStatusEffect* Row(FName EffectID) const { return Table.FindByPredicate([EffectID](const FObolonStatusEffect& E) { return E.EffectID == EffectID; }); }
    TMap<FName, FRun> Active;
    UPROPERTY(Transient) TObjectPtr<UObolonStats> Stats;
    bool bStunned = false;
    double StunFree = 0;
    float MoveScale = 1, SpreadScale = 1;
};
