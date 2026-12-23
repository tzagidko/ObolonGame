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

    virtual void OnWorldBeginPlay(UWorld& InWorld) override;
    /** Ставит транспорт в городе. false, если такой ID уже есть или точка вне города. */
    bool Put(FName Id, UClass* Class, FVector2D Metres, float Yaw);
    /** После загрузки: транспорт из сохранения, которого нет в списке мест. */
    void Restore(const TArray<FObolonCellObjectState>& Saved);

protected:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
};
