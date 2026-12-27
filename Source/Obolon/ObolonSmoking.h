#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/DataAsset.h"
#include "GameFramework/Actor.h"
#include "GameFramework/DamageType.h"
#include "ObolonFx.h"
#include "ObolonRider.h"
#include "ObolonSmoking.generated.h"

class AObolonCharacter;
class UAudioComponent;
class UMaterialInstanceDynamic;
class UNiagaraComponent;
class UNiagaraSystem;
class UObolonRiderFigure;
class UPointLightComponent;
class UProjectileMovementComponent;
class USphereComponent;
class UStaticMeshComponent;

/**
 * Курение (этап 7.8–7.17). Сигарета — отдельное состояние героя: она живёт рядом с движением, оружием и прицелом и ни одно
 * из них не отменяет. Нужны руки — сигарета уходит в зубы, освободились — возвращается в пальцы. Описание: Docs/Smoking/Smoking.md.
 */
UENUM(BlueprintType)
enum class EObolonCigaretteLocation : uint8 { None, InPack, InRightHand, InLeftHand, InMouth, InFlight, OnGround, Extinguished };

/** Чем заняты руки курильщика. Сигарета в зубах или в опущенной руке — None. */
UENUM(BlueprintType)
enum class EObolonSmokeMove : uint8 { None, LightUp, HandToMouth, MouthToHand, Puff, Throw, PutOut };

/** Ровно один пункт: ни броня, ни голова, ни блок, ни слабости его не меняют. */
UCLASS()
class OBOLON_API UDamageType_Cigarette : public UDamageType
{
    GENERATED_BODY()
};

/** Что бывает с окурком на этом покрытии. */
USTRUCT(BlueprintType)
struct FObolonCigaretteSurface
{
    GENERATED_BODY()
    /** Доля скорости после отскока поперёк поверхности. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon", meta=(ClampMin=0, ClampMax=1)) float Bounce = .28f;
    /** Сколько секунд ещё тлеет. 0 — гаснет сразу. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon", meta=(ClampMin=0)) float Smoulder = 14;
    /** Крупинок пепла при ударе. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon", meta=(ClampMin=0)) int32 Ash = 3;
};

/** Бросок сигареты: /Game/Obolon/Smoking/DA_CigaretteThrowSettings. */
UCLASS(BlueprintType)
class OBOLON_API UObolonCigaretteThrowSettings : public UDataAsset
{
    GENERATED_BODY()
public:
    UObolonCigaretteThrowSettings();
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Damage", meta=(ClampMin=0)) float Damage = 1;
    /** Прицельный бросок, см. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Throw", meta=(ClampMin=100)) float MaxThrowDistance = 600;
    /** Быстрый бросок: дальше первого не долетит, а в пустоту летит на второе, см. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Throw", meta=(ClampMin=50)) float QuickFar = 300;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Throw", meta=(ClampMin=50)) float QuickUsual = 250;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Throw", meta=(ClampMin=50)) float ThrowSpeed = 720;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Throw", meta=(ClampMin=50)) float QuickSpeed = 470;
    /** Дольше этого, с, — прицельный бросок. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Throw") float HoldTime = .2f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Butt") float ButtLifeMin = 30;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Butt") float ButtLifeMax = 60;
    /** Больше окурков на уровне не лежит: первым исчезает самый старый. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Butt") int32 MaxButts = 16;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Butt") TMap<EObolonSurface, FObolonCigaretteSurface> Surfaces;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Butt") FObolonCigaretteSurface Snow;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") TSoftObjectPtr<UNiagaraSystem> Smoke;
    /** BP_CigaretteProjectile. Пусто — класс из кода. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") TSoftClassPtr<class AObolonCigaretteProjectile> Projectile;

    static const UObolonCigaretteThrowSettings& Get();
    const FObolonCigaretteSurface& Of(EObolonSurface Surface) const;
};

/** Брошенная сигарета: летит, бьёт один раз, отскакивает, дотлевает и лежит окурком. */
UCLASS(Blueprintable)
class OBOLON_API AObolonCigaretteProjectile : public AActor
{
    GENERATED_BODY()
public:
    AObolonCigaretteProjectile();
    static AObolonCigaretteProjectile* Launch(AObolonCharacter* By, const FTransform& At, const FVector& Velocity, float Burnt, bool bBurning);

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<USphereComponent> Body;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UStaticMeshComponent> Model;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UStaticMeshComponent> Ember;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UProjectileMovementComponent> Movement;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UNiagaraComponent> Smoke;

    UPROPERTY(BlueprintReadOnly, Category="Obolon") float Damage = 1;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") bool bHasDealtDamage = false;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") bool bIsBurning = true;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") EObolonCigaretteLocation Location = EObolonCigaretteLocation::InFlight;

    /** Гаснет на месте. */
    UFUNCTION(BlueprintCallable, Category="Obolon") void Extinguish();
    /** Сколько здоровья снял этот бросок. */
    float GetDealt() const { return Dealt; }
    AActor* GetStruck() const { return Struck.Get(); }
    EObolonSurface GetSurface() const { return Surface; }
    /** Легла в пепельницу или провалилась в бак. */
    bool IsInside() const { return bInside; }
    bool IsResting() const { return bRest; }
    /** Куда попала в первый раз. */
    const FVector& GetFirst() const { return First; }
    const FVector& GetStart() const { return Start; }
    /** Сколько секунд пролежит окурок. */
    float GetLife() const { return Life; }
    virtual void Tick(float Dt) override;

protected:
    virtual void BeginPlay() override;

private:
    UFUNCTION() void HitThing(UPrimitiveComponent* Mine, AActor* Other, UPrimitiveComponent* Theirs, FVector Impulse, const FHitResult& Hit);
    UFUNCTION() void Bounced(const FHitResult& Hit, const FVector& Before);
    UFUNCTION() void Stopped(const FHitResult& Hit);
    void Strike(AActor* Target, const FHitResult& Hit, const FVector& Velocity);
    /** То же попадание, но с материалом точного треугольника. */
    FHitResult Look(const FHitResult& Hit) const;
    static FString NameOf(const FHitResult& Hit);
    /** Пепельница рядом с местом падения: она стоит на столе без столкновений. Out — её дно. */
    static bool FindAshtray(const FHitResult& Hit, FVector& Out);
    void Settle(const FVector& At, const FVector& Normal);
    TWeakObjectPtr<AObolonCharacter> By;
    TWeakObjectPtr<AActor> Struck;
    FVector Was = FVector::ZeroVector, First = FVector::ZeroVector, Start = FVector::ZeroVector;
    float Dealt = 0, Age = 0, Fire = 1000, Smoked = 0, Spin = 0, Bounce = .3f, Life = 0;
    int32 Knocks = 0;
    bool bRest = false, bInside = false;
    EObolonSurface Surface = EObolonSurface::Concrete;
};

/** Марка: предмет из DA_Items и модель пачки. */
USTRUCT(BlueprintType)
struct FObolonCigaretteBrand
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FName ItemID;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FString Pack;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FColor Color = FColor::White;
    /** Во сколько раз горит быстрее обычной. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float Burn = 1;
};

/** Сигарета героя: где она, сколько осталось, что делают руки, затяжка и бросок. */
UCLASS(ClassGroup=(Obolon), meta=(BlueprintSpawnableComponent))
class OBOLON_API UObolonSmokingComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UObolonSmokingComponent();
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") TArray<FObolonCigaretteBrand> Brands;
    /** За сколько секунд сигарета истлевает сама. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float BurnTime = 260;
    /** Затяжка не короче и не длиннее, с. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float PuffMin = .55f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float PuffMax = 4;
    /** Быстрее этого, см/с, рука с сигаретой не идёт: сигарета в зубах. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float HandSpeed = 260;
    /** Столько секунд руки должны быть свободны, чтобы сигарета вернулась в пальцы. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float CalmTime = .9f;
    /** Скорость, пока закуривает, доля обычной. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float MoveScale = .5f;

    // Состояние: каждое само по себе, ни одно не отменяет другое.
    UPROPERTY(BlueprintReadOnly, Category="Obolon") bool bIsSmoking = false;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") bool bCigaretteInMouth = false;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") bool bCigaretteInHand = false;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") bool bIsTakingPuff = false;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") bool bIsExhaling = false;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") bool bIsAimingCigaretteThrow = false;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") bool bIsThrowingCigarette = false;
    /** Сигарета уже вынута из пачки: второй раз она не спишется. */
    UPROPERTY(BlueprintReadOnly, Category="Obolon") bool bCigaretteAlreadyConsumed = false;
    /** Сколько сгорело, 0–1. */
    UPROPERTY(BlueprintReadOnly, Category="Obolon") float CigaretteBurnProgress = 0;
    /** Сколько длится или длилась затяжка, с. */
    UPROPERTY(BlueprintReadOnly, Category="Obolon") float PuffDuration = 0;
    /** Сила броска, доля наибольшей дальности. */
    UPROPERTY(BlueprintReadOnly, Category="Obolon") float ThrowStrength = 0;

    /** Достаёт сигарету этой марки и закуривает. Нужна зажигалка. */
    UFUNCTION(BlueprintCallable, Category="Obolon") bool LightUp(FName Brand);
    UFUNCTION(BlueprintCallable, Category="Obolon") void MoveCigaretteToMouth();
    UFUNCTION(BlueprintCallable, Category="Obolon") void MoveCigaretteToHand();
    UFUNCTION(BlueprintCallable, Category="Obolon") bool StartPuff();
    UFUNCTION(BlueprintCallable, Category="Obolon") void EndPuff();
    /** Кнопка броска нажата: рука идёт за сигаретой. Держат дольше HoldTime — появляется прицел. */
    UFUNCTION(BlueprintCallable, Category="Obolon") bool StartThrowAim();
    /** Кнопку отпустили: бросок, быстрый или прицельный. */
    UFUNCTION(BlueprintCallable, Category="Obolon") void ReleaseCigaretteThrow();
    /** До того как пальцы разжались: сигарета остаётся в зубах. */
    UFUNCTION(BlueprintCallable, Category="Obolon") void CancelCigaretteThrow();
    /** Выпадает: смерть, падение с лошади, догорела. */
    UFUNCTION(BlueprintCallable, Category="Obolon") void DropCigarette();
    UFUNCTION(BlueprintCallable, Category="Obolon") void ExtinguishCigarette();

    /** Где сигарета. Брошенная — там, где она сейчас на самом деле. */
    UFUNCTION(BlueprintPure, Category="Obolon") EObolonCigaretteLocation GetLocation() const;
    UFUNCTION(BlueprintPure, Category="Obolon") EObolonSmokeMove GetMove() const { return Move; }
    UFUNCTION(BlueprintPure, Category="Obolon") FName GetBrand() const { return Brand; }
    const FObolonCigaretteBrand* FindBrand(FName Id) const { return Brands.FindByPredicate([Id](const FObolonCigaretteBrand& B) { return B.ItemID == Id; }); }
    bool IsLighting() const { return Move == EObolonSmokeMove::LightUp; }
    /** Сигарета у героя: горит, вынута или летит к губам. */
    bool HasCigarette() const { return Location == EObolonCigaretteLocation::InRightHand || Location == EObolonCigaretteLocation::InLeftHand || Location == EObolonCigaretteLocation::InMouth; }

    // Персонажу
    /** Руки нужны другому делу. Возвращает, через сколько секунд правая свободна. */
    float FreeHand();
    /** Двуручное оружие не стреляет: поддерживающая рука занята броском или ещё не вернулась. */
    bool HoldsFire() const { return bLongGun && ((Move == EObolonSmokeMove::Throw && !HasLetGo()) || Arm[0] > .12f); }
    /** Пальцы разжались: бросок уже не отменить. */
    bool HasLetGo() const { return Move == EObolonSmokeMove::Throw && Flick >= .5f; }
    /** Лечение, действие, прыжок: закуривание прерывается, сигарета возвращается в пачку. */
    void Interrupt();
    /** Тело смотрит туда же, куда камера: бросок. */
    bool WantsFacing() const { return Move == EObolonSmokeMove::Throw; }
    /** Руки заняты сигаретой: 0–1. */
    float GetHands() const { return FMath::Max(Arm[0], Arm[1]); }
    /** Поверх позы, которую дали ходьба и оружие. */
    void Pose(FObolonRiderPose& P, float Yaw, float Dt);
    /** Тело поставлено: сигарета ложится в пальцы или в губы. */
    void Place();

    // Интерфейсу и проверкам
    const TArray<FVector>& GetPath() const { return Path; }
    const FHitResult& GetTarget() const { return Target; }
    bool IsOnEnemy() const { return bOnEnemy; }
    float GetGlow() const { return Glow; }
    /** Сколько секунд горит. */
    float GetLitTime() const { return LitTime; }
    /** Опирается спиной о стену: 0–1. */
    float GetWall() const { return WallIn; }
    int32 GetPuffs() const { return Puffs; }
    int32 GetThrows() const { return Throws; }
    AObolonCigaretteProjectile* GetLast() const { return LastThrown.Get(); }
    UStaticMeshComponent* GetModel() const { return Cigarette; }
    /** Губы в мире: конец фильтра и куда смотрит сигарета. */
    bool FindMouth(FTransform& Out) const;
    /** Сохранение: сигарета в зубах с тем же огоньком. */
    void Restore(FName InBrand, float Burnt);

    /** Люди на пути, по костям: капсулы не в счёт. */
    static bool HitsMan(const UWorld* World, const FVector& A, const FVector& B, const AActor* Ignore, FHitResult& Out);

    /** Как затяжка длиной Seconds меняет дым, уголёк и расход: 1,5 с — 60 %, 65 % и 4 %. */
    static float SmokeOf(float Seconds) { return 1 - FMath::Exp(-.611f * Seconds); }
    static float GlowOf(float Seconds) { return 1 - FMath::Exp(-.7f * Seconds); }
    static float BurnOf(float Seconds) { return .04f / 1.5f * Seconds; }

    virtual void TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn) override;

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
    /** Место руки от таза, по курсу тела: где середина кулака, как он повёрнут, насколько сжат. */
    struct FKey { FVector At; FQuat Turn; float Grip; };
    AObolonCharacter* Who() const;
    void Build();
    void Show(UStaticMeshComponent* What, bool bOn) const;
    void Put(EObolonCigaretteLocation To);
    void Begin(EObolonSmokeMove To);
    void Finish();
    void Unstow();
    void StartBreath();
    void EndPuffNow(bool bBreathe);
    void HoldInMouth();
    FVector GetFire() const;
    UObolonRiderFigure* Body() const;
    const UObolonCigaretteThrowSettings& Tune() const { return UObolonCigaretteThrowSettings::Get(); }
    bool NeedsHands() const;
    /** Кончилась: ничего не горит и не лежит в руке. */
    void Clear();
    void TickLight(float Dt);
    void TickThrow(float Dt);
    void TickWall(float Dt);
    void TickSmoke(float Dt);
    /** Куда смотрит герой: точка, до которой рука из From добросит. */
    FVector FindSpot(const FVector& From, bool bQuick) const;
    /** С какой скоростью бросить из From, чтобы попасть в To. */
    FVector Toss(const FVector& From, const FVector& To, bool bQuick);
    void Predict(const FVector& From, const FVector& Velocity);
    void Let();
    FTransform InFingers(int32 S) const;
    UStaticMeshComponent* Part(const TCHAR* Name) const;

    EObolonCigaretteLocation Location = EObolonCigaretteLocation::None;
    EObolonSmokeMove Move = EObolonSmokeMove::None;
    FName Brand;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Cigarette;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Coal;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Pack;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Lighter;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Flame;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Embers;
    UPROPERTY(Transient) TObjectPtr<UAudioComponent> Breathing;
    UPROPERTY(Transient) TObjectPtr<UPointLightComponent> Shine;
    UPROPERTY(Transient) TObjectPtr<UNiagaraComponent> Wisp;
    TWeakObjectPtr<AObolonCigaretteProjectile> LastThrown;
    TArray<FVector> Path;
    FHitResult Target;
    /** Насколько каждая рука занята: лево, право. */
    float Arm[2] = {0, 0};
    float At = 0;              // сколько идёт движение, с
    float ToLips = 0;          // правая рука: 0 — держит перед собой, 1 — у губ
    float Cock = 0, Flick = 0, Held = 0;
    float Calm = 0, Glow = 0, Exhale = 0, ExhaleFull = 0, ExhaleWait = 0, Breath = 0, BreathWait = 0, WallIn = 0, WallGap = 0, Idle = 0, LitTime = 0;
    int32 Side = 1, Puffs = 0, Throws = 0;
    bool bLit = false, bPuffKey = false, bPuffed = false, bThrowKey = false, bQuickThrow = false, bLongGun = false, bOnEnemy = false, bStowed = false, bFlame = false;
    /** Точка под отметкой. После отпускания не меняется: камера от плеча уходит раньше, чем разожмутся пальцы. */
    FVector Spot = FVector::ZeroVector;
    bool bSpot = false;
    FVector LipsAt = FVector::ZeroVector, LipsWay = FVector::ZeroVector; // губы прошлого кадра от таза, по курсу тела
    FVector Tip[2] = {FVector(9, 0, 1), FVector(9, 0, 1)}; // между указательным и средним, от ладони
};
