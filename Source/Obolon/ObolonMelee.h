#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ObolonRider.h"
#include "ObolonMelee.generated.h"

class UObolonArsenal;
class UObolonStats;
class UObolonWeapon;
struct FObolonDamageReport;
struct FObolonStrike;

/**
 * Ближний бой: нож и кулаки. Попадание — не луч из камеры, а путь самого клинка или кулака между двумя кадрами: в момент проводки,
 * по одному разу на цель. Числа лежат в файле оружия (Melee), движение — в ObolonRider::BlowOf. Описание: Docs/Combat/Melee.md.
 */
UCLASS(ClassGroup=(Obolon), meta=(BlueprintSpawnableComponent))
class OBOLON_API UObolonMeleeComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UObolonMeleeComponent();
    /** Кнопку держат дольше — удар тяжёлый, секунд. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float HoldTime = .26f;
    /** Столько после удара следующий ещё продолжает серию. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float ComboTime = .45f;
    /** Попадание сильнее этого сбивает замах. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float InterruptDamage = 12;
    /** Шаг к цели: если она впереди и не дальше этого, см, удар делает к ней полшага. 0 — не делает. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float StepRange = 185;
    /** Ближе этого шагать незачем. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float StepStop = 82;

    /** Удар прикладом: урон, сколько длится, на сколько оглушает, с. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float ButtDamage = 18;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float ButtTime = .74f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float ButtStun = .35f;
    /** Каким толчком отбрасывает, см/с. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float ButtPush = 520;
    /** Какую долю удара рукой или ножом спереди принимает на себя огнестрельное оружие в руках. У героя 0: он закрывается сам. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float GunParry = 0;

    /** Кнопка атаки: короткое нажатие — лёгкий удар, удержание — тяжёлый. */
    void Press();
    void Release();
    UFUNCTION(BlueprintCallable, Category="Obolon") bool Strike(bool bHeavy);
    /** Прикладом, не выпуская длинное оружие из рук. */
    UFUNCTION(BlueprintCallable, Category="Obolon") bool Butt();
    UFUNCTION(BlueprintCallable, Category="Obolon") void SetBlock(bool bOn);
    UFUNCTION(BlueprintCallable, Category="Obolon") void Cancel();
    UFUNCTION(BlueprintPure, Category="Obolon") bool IsStriking() const { return Blow != ObolonRider::EBlow::None; }
    UFUNCTION(BlueprintPure, Category="Obolon") bool IsBlocking() const;
    /** Стойка: руки подняты для блока, удара или сразу после него. */
    bool IsReady() const;
    ObolonRider::EBlow GetBlow() const { return Blow; }
    float GetBlowAt() const { return Full > 0 ? FMath::Clamp(Time / Full, 0.f, 1.f) : 0; }
    int32 GetStrikes() const { return Strikes; }
    int32 GetHits() const { return Hits; }
    int32 GetCombo() const { return Combo; }

    /** Поза кадра готова: клинок From–To (рукоять и остриё) прошёл сюда с прошлого раза. Вызывает владелец фигуры. */
    void Sweep(const FVector& From, const FVector& To);

    virtual void TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn) override;

protected:
    virtual void BeginPlay() override;

private:
    UFUNCTION() void Hurt(const FObolonDamageReport& Report);
    bool Block(FObolonStrike& Strike, float& Scale);
    UPROPERTY(Transient) TObjectPtr<UObolonArsenal> Arsenal;
    UPROPERTY(Transient) TObjectPtr<UObolonStats> Stats;
    UPROPERTY(Transient) TObjectPtr<UObolonWeapon> Weapon;
    ObolonRider::EBlow Blow = ObolonRider::EBlow::None;
    float Time = 0, Full = 0, Power = 1, HeldFor = 0;
    bool bHeavy = false, bHeld = false, bSpent = false, bBlock = false, bSwept = false, bWall = false;
    int32 Queue = 0, Combo = 0, Strikes = 0, Hits = 0;
    double EndedAt = -10;
    FVector Was[2];
    TArray<TWeakObjectPtr<AActor>> Done;
    /** К кому шагает этот удар. */
    TWeakObjectPtr<AActor> Aim;
    AActor* FindAim() const;
};
