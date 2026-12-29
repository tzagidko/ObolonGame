#pragma once
#include "CoreMinimal.h"
#include "Async/Future.h"
#include "Components/ActorComponent.h"
#include "ObolonWays.h"
#include "ObolonGuide.generated.h"

/** Виды мест карты. Порядок — как в списке фильтров. */
enum class EObolonPlace : uint8 { Home, Trader, Outpost, Metro, Landmark, Workbench, Armory, Hitch, Dock, Num };

/** Место карты: Content/Obolon/Runtime/MapPlaces.json, собирает Tools/Env/map_places.py. */
struct FObolonPlace
{
    FName Id, Zone;
    EObolonPlace Kind = EObolonPlace::Landmark;
    FString Name;
    FVector2D At = FVector2D::ZeroVector;
    /** С какого расстояния место узнаётся, м. Ноль — известно с начала. */
    float Near = 0;
    /** Только на большой карте вблизи: коновязи и парковки. */
    bool bClose = false;
};

/** Замеченный человек: последнее известное место. */
struct FObolonSeen
{
    enum class ETone : uint8 { Calm, Warns, Enemy };
    FVector2D At = FVector2D::ZeroVector;
    double Time = 0;
    ETone Tone = ETone::Calm;
};

/** Карта в сохранении: цель, узнанные места и выключенные фильтры. В старых сохранениях поля нет: цели нет, места узнаются заново. */
USTRUCT()
struct FObolonGuideState
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) bool bGoal = false;
    UPROPERTY(SaveGame) FVector2D Goal = FVector2D::ZeroVector;
    UPROPERTY(SaveGame) FName Place;
    UPROPERTY(SaveGame) TArray<FName> Known;
    UPROPERTY(SaveGame) int32 Hidden = 0;
};

/** Что игрок знает о городе: места, замеченные люди, цель и путь к ней. Рисует это FObolonMap. Числа — [/Script/Obolon.ObolonGuide] в DefaultGame.ini; Docs/World/Map.md. */
UCLASS(Config=Game, DefaultConfig)
class OBOLON_API UObolonGuide : public UActorComponent
{
    GENERATED_BODY()
public:
    UObolonGuide();
    static UObolonGuide* Get(const UObject* Context);
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Function) override;

    /** Режим разработки: контрольные точки тестовой трассы и места 1–9. Консоль Obolon.Dev 1 или ключ -ObolonDev. */
    static bool IsDevelop();

    // ---- Места
    const TArray<FObolonPlace>& GetPlaces() const { return Places; }
    const FObolonPlace* FindPlace(FName Id) const { return Places.FindByPredicate([Id](const FObolonPlace& P) { return P.Id == Id; }); }
    bool Knows(const FObolonPlace& P) const { return P.Near <= 0 || State.Known.Contains(P.Id); }
    /** Застава зачищена. */
    bool IsCleared(const FObolonPlace& P) const { return Cleared.Contains(P.Id); }
    /** Ближайшая известная застава, где ещё есть охрана. */
    const FObolonPlace* NearestOutpost(const FVector2D& From) const;
    /** Фильтры большой карты: бит на вид места, за ними люди и транспорт. */
    enum { People = int32(EObolonPlace::Num), Rides, Rows };
    bool Shows(int32 Row) const { return !(State.Hidden & (1 << Row)); }
    void Toggle(int32 Row) { State.Hidden ^= 1 << Row; }

    // ---- Люди
    const TMap<TWeakObjectPtr<const AActor>, FObolonSeen>& GetSeen() const { return Seen; }
    /** Насколько метка ещё видна, 0–1: гаснет за время ForgetSeconds. */
    float GetFade(const FObolonSeen& S) const;
    /** Докуда герой сейчас замечает людей, м: ночью ближе, с биноклем и в прицел дальше. */
    float GetSight() const;

    // ---- Цель и путь
    void SetGoal(const FVector2D& At, FName Place = NAME_None);
    void ClearGoal();
    bool HasGoal() const { return State.bGoal; }
    FVector2D GetGoal() const { return State.Goal; }
    FString GetGoalName() const;
    const FObolonRoute& GetRoute() const { return Route; }
    /** Где игрок на линии: номер отрезка и точка на нём. Пройденное не рисуется. */
    int32 GetLeg() const { return Leg; }
    FVector2D GetOn() const { return On; }
    /** Сколько осталось по линии, м. Пути нет — по прямой. */
    double GetLeft() const { return Left; }
    bool IsSearching() const { return Search.IsValid(); }
    int32 GetSearches() const { return Searches; }
    EObolonWayMode GetMode() const { return Mode; }
    const TSharedPtr<const FObolonWays>& GetWays() const { return Ways; }

    const FObolonGuideState& GetState() const { return State; }
    void SetState(const FObolonGuideState& To);

    /** Дальность, на которой герой замечает людей, м: днём и ночью; во сколько раз дальше с биноклем. */
    UPROPERTY(Config) float SightDay = 70;
    UPROPERTY(Config) float SightNight = 30;
    UPROPERTY(Config) float BinocularScale = 2.5f;
    /** Выстрел слышно и вне взгляда, м. */
    UPROPERTY(Config) float ShotRange = 140;
    /** Через сколько секунд без контакта метка гаснет. */
    UPROPERTY(Config) float ForgetSeconds = 10;
    /** Сошёл с линии дальше этого — путь строится заново; ближе этого к цели она снята, м. */
    UPROPERTY(Config) float OffRoute = 25;
    UPROPERTY(Config) float ArriveRange = 8;

private:
    void LoadPlaces();
    void Look();
    void Learn(const FVector2D& Me);
    void Lead(const FVector2D& Me);
    /** Ближайшая точка линии: рядом с прежним местом или на всей линии. */
    double Project(const FVector2D& Me, bool bAll);

    FObolonGuideState State;
    TArray<FObolonPlace> Places;
    TSet<FName> Cleared;
    TMap<TWeakObjectPtr<const AActor>, FObolonSeen> Seen;
    TSharedPtr<const FObolonWays> Ways;
    TFuture<TSharedPtr<const FObolonWays>> Loading;
    TFuture<FObolonRoute> Search;
    FObolonRoute Route;
    /** Длина линии от точки до конца. */
    TArray<double> Tail;
    FVector2D On = FVector2D::ZeroVector, Asked = FVector2D::ZeroVector;
    double Left = 0, NextSearch = 0, NextLook = 0, NextLearn = 0;
    int32 Leg = 0, Searches = 0;
    EObolonWayMode Mode = EObolonWayMode::Foot, AskedMode = EObolonWayMode::Foot;
    bool bStale = false;
};
