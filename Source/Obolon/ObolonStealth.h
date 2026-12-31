#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Subsystems/WorldSubsystem.h"
#include "ObolonStealth.generated.h"

class AObolonCharacter;
class UObolonArsenal;
class ULightComponent;

/** Насколько встревожен наблюдатель. */
UENUM(BlueprintType)
enum class EObolonAlert : uint8 { Calm, Curious, Searching, Alarmed };

/** Что у игрока с оружием: по этому NPC и будущие фракции решают, как к нему относиться. */
UENUM(BlueprintType)
enum class EObolonArmsState : uint8 { Away, OnBody, InHands, Aiming, Firing, Melee };

/** Игровой шум. Громкость — условные единицы: присед 10, ходьба 35, спринт 85, выстрел 100, взрыв 150. */
namespace ObolonNoise
{
    /** Сообщает о шуме всем, кто слышит (AI Perception). Громкость меньше единицы пропускается. */
    OBOLON_API void Make(AActor* By, const FVector& At, float Loudness, FName Tag = NAME_None);
    /** Докуда слышно на открытом месте, см. */
    OBOLON_API float RangeOf(float Loudness);
    /** Поправка покрытия к шагам: ковёр тише, металл и осколки громче. */
    OBOLON_API float SurfaceScale(FName Surface);
}

struct FObolonNoiseEvent { FVector At = FVector::ZeroVector; float Loudness = 0; FName Tag; double Time = -100; TWeakObjectPtr<AActor> By; };

/** Последние шумы и встревоженные наблюдатели уровня: для интерфейса и проверок. */
UCLASS()
class OBOLON_API UObolonStealthSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()
public:
    using FNoise = FObolonNoiseEvent;
    /** Каждый шум: лошади пугаются выстрелов. */
    TMulticastDelegate<void(const FObolonNoiseEvent&)> OnNoise;
    const FNoise& GetLast() const { return Last; }
    int32 GetCount() const { return Count; }
    void Add(const FNoise& N) { Last = N; ++Count; OnNoise.Broadcast(N); }

    /** Наблюдатель сообщает, насколько уверен, что видит игрока: 0–100. */
    void Report(const AActor* Watcher, float Awareness, EObolonAlert Alert);
    void Forget(const AActor* Watcher) { Watchers.Remove(Watcher); }
    /** Самый уверенный из них. */
    float GetDetection() const;
    EObolonAlert GetAlert() const;
    /** Рядом кто-то поднял тревогу и дерётся с игроком: ближе Radius, см. */
    bool IsFight(const FVector& At, float Radius) const;
    const AActor* GetNoticer() const;
    /** Лампы рядом с точкой. Список обновляется раз в секунду. */
    const TArray<TWeakObjectPtr<ULightComponent>>& GetLamps(const FVector& At);
private:
    struct FWatch { float Awareness = 0; EObolonAlert Alert = EObolonAlert::Calm; };
    TMap<TWeakObjectPtr<const AActor>, FWatch> Watchers;
    TArray<TWeakObjectPtr<ULightComponent>> Lamps;
    double LampsAt = -10;
    FVector LampsFor = FVector::ZeroVector; // место, для которого собран список ламп
    FNoise Last;
    int32 Count = 0;
};

/**
 * Заметность персонажа: свет на нём, поза, скорость, оружие, экипировка и сколько точек тела открыто наблюдателю.
 * Изображение сцены не снимается: свет считается по солнцу, крыше над головой и ближайшим лампам десять раз в секунду.
 * Описание: Docs/AI/Stealth.md.
 */
UCLASS(ClassGroup=(Obolon), meta=(BlueprintSpawnableComponent))
class OBOLON_API UObolonStealthComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UObolonStealthComponent();
    /** Самое тёмное место: совсем невидимым темнота не делает. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float DarkLight = .12f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float CrouchScale = .6f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float StillScale = .8f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float RunScale = 1.35f;

    /** 0–100. Без препятствий: их каждый наблюдатель проверяет сам (SeenFrom). */
    UFUNCTION(BlueprintPure, Category="Obolon") float GetVisibility() const { return Visibility; }
    /** Свет на теле, 0–1. */
    UFUNCTION(BlueprintPure, Category="Obolon") float GetLight() const { return Light; }
    /** Последний шум игрока, затухает за секунду, 0–150. */
    UFUNCTION(BlueprintPure, Category="Obolon") float GetNoise() const;
    UFUNCTION(BlueprintPure, Category="Obolon") EObolonArmsState GetArms() const;
    /** Голова, грудь, таз и плечи в нынешней позе. */
    void GetPoints(TArray<FVector, TInlineAllocator<5>>& Out) const;
    /** Какая доля тела видна из этой точки, 0–1. Seen — первая видимая точка, Traces — сколько лучей ушло. */
    float SeenFrom(const FVector& Eye, const AActor* Watcher, FVector& Seen, int32& Traces) const;
    /** Шаг: громкость по скорости, позе и покрытию. */
    void Step(FName Surface);
    static float NoiseOfSpeed(float Speed, bool bCrouched);

    virtual void TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn) override;

protected:
    virtual void BeginPlay() override;

private:
    float MeasureLight() const;
    void OnShot();
    UPROPERTY(Transient) TObjectPtr<AObolonCharacter> Who;
    UPROPERTY(Transient) TObjectPtr<UObolonArsenal> Arsenal;
    float Visibility = 100, Light = 1;
};
