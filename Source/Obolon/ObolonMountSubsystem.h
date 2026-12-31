#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "ObolonWorldTypes.h"
#include "ObolonMountSubsystem.generated.h"

/** Где в городе стоит транспорт в начале игры. */
USTRUCT()
struct OBOLON_API FObolonMountSpot
{
    GENERATED_BODY()
    /** Постоянный: по нему транспорт находится в сохранении. Не меняйте у выпущенной игры. */
    UPROPERTY(Config) FName Id;
    /** Класс C++ или Blueprint-наследник с готовыми моделями. */
    UPROPERTY(Config) FSoftClassPath Class;
    /** Метры на плоскости города, как в Content/Obolon/Runtime/Places.txt. */
    UPROPERTY(Config) double X = 0;
    UPROPERTY(Config) double Y = 0;
    UPROPERTY(Config) float Yaw = 0;
    /** Стоит с начала игры на парковке или у коновязи (ID из Content/Obolon/Runtime/Stands.json) на этом месте. X, Y, Yaw — если такой стойки нет. */
    UPROPERTY(Config) FName Stand;
    UPROPERTY(Config) int32 Slot = 0;
    /** Лошадь: масть из Coats, рост (0,92–1,08) и белые отметины — морда, передние ноги, задние ноги, доли от 0 до 1. */
    UPROPERTY(Config) FName Coat;
    UPROPERTY(Config) float Size = 1;
    UPROPERTY(Config) FVector Marks = FVector::ZeroVector;
    /** Лошадь: кличка и порода. Пусто — подберутся по ID и росту. */
    UPROPERTY(Config) FString Name;
    UPROPERTY(Config) FString Breed;
};

/** Масть: цвета тела, гривы с хвостом, тёмных ног и белых отметин. Patch — доля белых пятен у пегой. Маски: Tools/Mounts/horse_coats.py. */
USTRUCT()
struct OBOLON_API FObolonHorseCoat
{
    GENERATED_BODY()
    UPROPERTY(Config) FName Name;
    /** Как масть называют: рыжая, гнедая. */
    UPROPERTY(Config) FText Title;
    UPROPERTY(Config) FLinearColor Body = FLinearColor(.4f, .115f, .035f);
    UPROPERTY(Config) FLinearColor Hair = FLinearColor(.3f, .085f, .03f);
    UPROPERTY(Config) FLinearColor Points = FLinearColor(.24f, .07f, .03f);
    UPROPERTY(Config) FLinearColor White = FLinearColor(.8f, .7f, .55f);
    UPROPERTY(Config) float Patch = 0;
};

/**
 * Транспорт города. Список мест — Config/DefaultGame.ini, раздел [/Script/Obolon.ObolonMountSubsystem].
 * Акторов создаёт и убирает реестр мира вместе с ячейками, здесь только регистрация: один ID — один транспорт.
 */
UCLASS(Config=Game)
class OBOLON_API UObolonMountSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()
public:
    /** Категория записей реестра. По ней карта находит транспорт, даже когда его ячейка выгружена. */
    static const FName Category;
    static UObolonMountSubsystem* Get(const UObject* Context);

    UPROPERTY(Config) TArray<FObolonMountSpot> Spots;
    UPROPERTY(Config) TArray<FObolonHorseCoat> Coats;
    /** Масть по имени; нет такой — первая. */
    const FObolonHorseCoat* FindCoat(FName Name) const;
    using FLook = TMap<FName, FString>;
    /** Масть, рост и отметины словами записи реестра. */
    static FLook LookOf(const FObolonMountSpot& Spot);
    /** То же для лошади, которой нет в списке мест: всегда одинаково по её ID. */
    FLook LookOf(FName Id) const;

    virtual void OnWorldBeginPlay(UWorld& InWorld) override;
    /** Ставит транспорт в городе. false, если такой ID уже есть или точка вне города. */
    bool Put(FName Id, UClass* Class, FVector2D Metres, float Yaw, FName Stand = NAME_None, int32 Slot = 0, const FLook& Look = {});
    /** Кто записан за местом Slot стойки Stand: живой транспорт отвечает сам, за выгруженный отвечает его запись. Except — кроме этого. */
    FName FindAt(FName Stand, int32 Slot, FName Except = NAME_None) const;
    /** Коновязи и парковки: Content/Obolon/Runtime/Stands.json. */
    int32 PlaceStands();
    static const FName StandCategory;
    /** После загрузки: транспорт из сохранения, которого нет в списке мест. */
    void Restore(const TArray<FObolonCellObjectState>& Saved);
    /** В чехле у этой лошади лежит оружие: отметка на карте. Выгруженная отвечает своей записью. */
    bool IsArmed(FName Id) const;
    /** В каком-то чехле что-то изменилось. */
    void Forget() const { ArmedAt = -100; }

private:
    mutable TSet<FName> Armed;
    mutable double ArmedAt = -100;

protected:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
};
