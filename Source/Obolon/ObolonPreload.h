#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "ObolonPreload.generated.h"

struct FStreamableHandle;

/**
 * Модели, звуки и эффекты, которые нужны вдруг: выстрел, перезарядка, дверь, находка. Раньше каждый такой ассет грузился в том кадре,
 * где понадобился впервые, и кадр выходил долгим. Теперь папки из Config/DefaultGame.ini, [/Script/Obolon.ObolonPreload], читаются в фоне сразу
 * после старта и остаются в памяти. Новая папка с такими ассетами — новая строка Folders. Какой кадр что грузил, пишет Tools\Hitches.ps1.
 */
UCLASS(Config=Game, DefaultConfig)
class OBOLON_API UObolonPreload : public UWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool DoesSupportWorldType(const EWorldType::Type Type) const override { return Type == EWorldType::Game || Type == EWorldType::PIE; }
    virtual void OnWorldBeginPlay(UWorld& World) override;
    virtual void Deinitialize() override;

    /** Всё прочитано. */
    bool IsReady() const;
    int32 Num() const { return Count; }
    /** Прежнее поведение ради замера «до»: -ObolonOld=preload,garbage,vendor,bag,spawn — та же сборка, без этих правок. */
    static bool IsOld(const TCHAR* What);

    UPROPERTY(Config) TArray<FString> Folders;
    /** Отдельные ассеты из папок, которые целиком в память не нужны. */
    UPROPERTY(Config) TArray<FSoftObjectPath> Assets;
private:
    TSharedPtr<FStreamableHandle> Handle;
    int32 Count = 0;
};
