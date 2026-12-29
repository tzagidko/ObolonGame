#pragma once
#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "ObolonDaylight.generated.h"

/**
 * Ход времени, свет по часам и пределы экспозиции. Правится в Config/DefaultGame.ini, [/Script/Obolon.ObolonDaylight]; Docs/World/Daylight.md.
 * День — от 5:30 до 21:00, остальное ночь: 8,5 часа из 24. Уличные фонари не горят никогда: электричества в городе нет.
 */
UCLASS(Config=Game, DefaultConfig)
class OBOLON_API UObolonDaylight : public UObject
{
    GENERATED_BODY()
public:
    static const UObolonDaylight& Get() { return *GetDefault<UObolonDaylight>(); }

    /** Настоящих минут на игровые сутки и час, с которого начинается новая игра. */
    UPROPERTY(Config) float DayMinutes = 48;
    UPROPERTY(Config) float StartHour = 18.5f;
    /** На сколько градусов солнце и луна сдвигаются за один шаг: меньше шаг — чаще пересчёт теней. */
    UPROPERTY(Config) float SunStep = .02f;

    /** Середина пределов экспозиции, EV100: чем больше, тем темнее кадр. Полдень, закат, ночь; то же в помещении. */
    UPROPERTY(Config) float DayEv = 1.6f;
    UPROPERTY(Config) float DuskEv = .1f;
    UPROPERTY(Config) float NightEv = -3.2f;
    UPROPERTY(Config) float RoomDayEv = -.9f;
    UPROPERTY(Config) float RoomNightEv = -1.9f;
    /** Насколько глаз отходит от середины в каждую сторону, ступени. */
    UPROPERTY(Config) float DaySpan = .2f;
    UPROPERTY(Config) float NightSpan = .12f;
    UPROPERTY(Config) float RoomSpan = 1.4f;
    /** За сколько секунд глаз привыкает к помещению и к улице. */
    UPROPERTY(Config) float RoomSeconds = 1.25f;

    /** Луна: сила света и цвет. */
    UPROPERTY(Config) float MoonPower = .115f;
    UPROPERTY(Config) FLinearColor MoonColor = FLinearColor(.42f, .55f, 1);
    /** Свет неба в тени: полдень, закат, ночь. Меньше — чернее тень. */
    UPROPERTY(Config) float DayFill = 3.f;
    UPROPERTY(Config) float DuskFill = 5.2f;
    UPROPERTY(Config) float NightFill = 14;
    /** Каким видно ночное небо: доля его настоящей яркости. Тень оно тоже освещает, поэтому NightFill подобран вместе с этим числом. */
    UPROPERTY(Config) FLinearColor NightSky = FLinearColor(.26f, .3f, .4f);

};

/** Свет в заданный час: всё — непрерывные функции времени. */
struct OBOLON_API FObolonHour
{
    /** Синус высоты солнца: 1 в 13:15, 0 на восходе и закате, ниже нуля ночью. Тот же, что был до раздела 2. */
    static float Angle(float Hours);
    /** Доля ночи 0–1: 0 днём, 1 в темноте; между ними сумерки. */
    static float Night(float Hours);
    /** Gloom — сколько света забирают облака, Mist — насколько густ туман, 0–1: их даёт погода (UObolonSky). */
    FObolonHour(float Hours, float Gloom, float Mist);
    FRotator Sun, Moon;
    float SunPower = 0, MoonPower = 0, Fog = 0, Ev = 0, EvRoom = 0, Span = 0, Fill = 0;
    FLinearColor SunColor, MoonColor, FogColor;
};
