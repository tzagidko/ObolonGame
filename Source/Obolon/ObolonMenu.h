#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ObolonInteract.h"
#include "ObolonMenu.generated.h"

/**
 * Изображение и звук: сглаживание, масштаб рендера, тушь, громкость окружения. Лежит в Saved/Config/<платформа>/ObolonVideo.ini и действует сразу.
 * Настройки ставятся с приоритетом меню: консоль и командная строка (замеры в Tools) сильнее.
 */
UCLASS(Config=ObolonVideo, ConfigDoNotCheckDefaults)
class OBOLON_API UObolonVideo : public UObject
{
    GENERATED_BODY()
public:
    static UObolonVideo& Get() { return *GetMutableDefault<UObolonVideo>(); }
    /** Как r.AntiAliasingMethod: 1 — FXAA, 2 — TAA, 4 — TSR. */
    UPROPERTY(Config) int32 Smoothing = 4;
    /** Проценты от разрешения окна. */
    UPROPERTY(Config) int32 Scale = 100;
    /** Толщина линий, проценты. 0 — без туши. */
    UPROPERTY(Config) int32 Pen = 100;
    /** Полосы тона и штриховка. */
    UPROPERTY(Config) bool bHatch = true;
    /** Громкость звука города, проценты: UObolonAmbience. */
    UPROPERTY(Config) int32 Ambience = 100;
    /** Покачивание камеры у пьяного героя, проценты. Ноль — видно только по туши и походке. */
    UPROPERTY(Config) int32 Sway = 100;
    void Apply(const UObject* World) const;
    /** Следующее значение строки меню, по кругу. */
    void Next(FName Row);
    FText Say(FName Row) const;
};

/** Меню игры: F10, у геймпада Menu, в собранной игре и Esc. Рисует его общее окно (UObolonPanelWidget), поэтому клавиши те же, что у хранилища. */
UCLASS(NotPlaceable, Transient)
class OBOLON_API AObolonMenu : public AActor, public IObolonPanelSource
{
    GENERATED_BODY()
public:
    static AObolonMenu* Get(UWorld* World);
    virtual void FillPage(FObolonPanelPage& Page) const override;
    virtual bool Pick(int32 Column, FName Row, bool bAll, AActor* User) override;
    virtual void PanelClosed() override;
private:
    /** Титры: Content/Obolon/Runtime/Credits.json. Раздел — строка списка, его люди и ссылки — справа. */
    struct FCredit { FString Head; TArray<FString> Lines; };
    static const TArray<FCredit>& Credits();
    FName At = TEXT("Main");
    int32 Part = 0;
};
