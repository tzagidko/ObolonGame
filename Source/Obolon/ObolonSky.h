#pragma once
#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "ObolonSky.generated.h"

/** Одно состояние погоды. Все числа — в Config/DefaultGame.ini, [/Script/Obolon.ObolonWeather]; Docs/World/Sky.md. */
USTRUCT()
struct FObolonWeatherState
{
    GENERATED_BODY()
    UPROPERTY() FName Name;
    /** Доля неба под кучевыми облаками и под перистыми, 0–1. */
    UPROPERTY() float Cover = .3f;
    UPROPERTY() float High = .3f;
    /** Насколько темны животы облаков, 0–1. */
    UPROPERTY() float Dense = .4f;
    /** Ветер: 1 — облако проходит небо примерно за четверть часа. */
    UPROPERTY() float Wind = 1;
    /** Сколько солнца и луны забирают облака, насколько густ туман и мокро ли на земле, 0–1; у дождя везде единица. */
    UPROPERTY() float Gloom = 0;
    UPROPERTY() float Mist = 0;
    UPROPERTY() float Wet = 0;
    UPROPERTY() FLinearColor Tint = FLinearColor::White;
    /** Как часто выпадает само; 0 — только по клавише. */
    UPROPERTY() float Chance = 1;
};

UCLASS(Config=Game, DefaultConfig)
class OBOLON_API UObolonWeather : public UObject
{
    GENERATED_BODY()
public:
    static const UObolonWeather& Get() { return *GetDefault<UObolonWeather>(); }
    UPROPERTY(Config) TArray<FObolonWeatherState> States;
    /** Через сколько игровых часов погода меняется сама и сколько настоящих секунд идёт смена. */
    UPROPERTY(Config) float HoursMin = 3;
    UPROPERTY(Config) float HoursMax = 6;
    UPROPERTY(Config) float ChangeSeconds = 40;
    /** Сила света облаков, звёзд и луны на небе. */
    UPROPERTY(Config) float CloudLight = .3f;
    UPROPERTY(Config) float StarLight = .4f;
    UPROPERTY(Config) float MoonLight = 1.6f;
};

/** То, что хранит сохранение: с ним после загрузки небо то же самое. */
USTRUCT()
struct FObolonSkyState
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) int32 Seed = 0;
    UPROPERTY(SaveGame) FName Now;
    /** Какая погода была до неё и насколько пройден переход, 0–1. */
    UPROPERTY(SaveGame) FName Was;
    UPROPERTY(SaveGame) float Share = 1;
    /** Какая погода вернётся после дождя. */
    UPROPERTY(SaveGame) FName Dry;
    /** Сколько игровых часов осталось до смены и сколько смен уже было. */
    UPROPERTY(SaveGame) float Left = 4;
    UPROPERTY(SaveGame) int32 Changes = 0;
    /** Полных суток с начала игры: от них фаза луны. */
    UPROPERTY(SaveGame) int32 Days = 0;
    UPROPERTY(SaveGame) FVector2D Low = FVector2D::ZeroVector;
    UPROPERTY(SaveGame) FVector2D High = FVector2D::ZeroVector;
};

/** Рисованное небо: купол вокруг камеры, облака, звёзды, луна и погода. Живёт в AObolonCity. */
UCLASS()
class OBOLON_API UObolonSky : public UObject
{
    GENERATED_BODY()
public:
    UObolonSky();
    /** bStaged — съёмка, замер или проверка: небо всегда одно и то же и само не меняется. */
    void Start(AActor* City, class USceneComponent* Base, bool bStaged);
    /** Идёт время: GameHours прошло на часах, Seconds — настоящих. Правда — погода сейчас меняется. */
    bool Advance(float GameHours, float Seconds);
    /** Дождь по клавише: начать или кончить. */
    void ToggleRain();
    /** Перекрасить купол по часам. */
    void Draw(const struct FObolonHour& H, float Hours);
    /** Купол стоит вокруг камеры. */
    void Follow(const FVector& Eye);
    /** Погода сразу, без перехода: загрузка, съёмка, проверки. */
    void Set(FName State);
    const FObolonSkyState& GetState() const { return State; }
    void SetState(const FObolonSkyState& To);
    /** Нынешняя смесь двух состояний. */
    const FObolonWeatherState& Look() const { return Mix; }
    void NextDay() { ++State.Days; }
    /** Замер без купола. */
    void Hide();

private:
    const FObolonWeatherState& Of(FName Name) const;
    void Go(FName To);
    void Next();
    void Blend();
    /** Купол движка. Ссылка из конструктора: иначе сборка игры его не берёт, и неба в ней нет. */
    UPROPERTY() TObjectPtr<class UStaticMesh> Ball;
    UPROPERTY() TObjectPtr<class UStaticMeshComponent> Dome;
    UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> Paint;
    FObolonSkyState State;
    FObolonWeatherState From, Mix;
    bool bFixed = false;
};
