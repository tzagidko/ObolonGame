#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Subsystems/WorldSubsystem.h"
#include "ObolonInteract.h"
#include "ObolonCheckpoint.generated.h"

class AObolonPlayer;
class UObolonDeathWidget;
class USphereComponent;

/**
 * Контрольные точки и то, что происходит после смерти.
 * Точка — это полное сохранение игры (UObolonSave) в отдельной ячейке: положение, здоровье, выносливость, эффекты, экипировка, каждый экземпляр оружия,
 * патроны, вещи, стойки и весь мир. Загрузка возвращает всё это вместе, поэтому оружие не может оказаться и на стойке, и в руках.
 * Описание: Docs/Combat/CombatArchitecture.md.
 */
UCLASS()
class OBOLON_API UObolonCheckpointSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()
public:
    static UObolonCheckpointSubsystem* Get(const UObject* Context);
    /** Записывает точку. bQuiet — на ходу, без остановки кадра на записи файла. false — сейчас нельзя: перенос, посадка, смерть. */
    bool Reach(FName Id, const FText& Title, bool bQuiet);
    UFUNCTION(BlueprintPure, Category="Obolon") bool Has() const;
    /** Загружает последнюю точку. Погибший персонаж заменяется новым. */
    UFUNCTION(BlueprintCallable, Category="Obolon") bool Load();
    /** Последняя точка этого запуска и сколько их записано. */
    FName GetLast() const { return Last; }
    const FText& GetTitle() const { return Name; }
    int32 GetCount() const { return Count; }
    static FString SlotName();

    /** Персонаж погиб: показать экран и ждать решения. false — экрана здесь нет, пусть возрождается сам. */
    bool PlayerDied(AObolonPlayer* Player);
    bool IsWaiting() const { return bWaiting; }
    /** Каждый кадр от контроллера, пока экран открыт. */
    void Run(AObolonPlayer* Player);
    /** Очнуться у места старта со всеми своими вещами. */
    void Restart(AObolonPlayer* Player);

    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;

private:
    void Finish();
    UPROPERTY(Transient) TObjectPtr<UObolonDeathWidget> Screen;
    FName Last;
    FText Name;
    double At = -1000, DiedAt = 0;
    int32 Count = 0;
    bool bWaiting = false;
};

/**
 * Контрольная точка в мире: фонарь, у которого можно остановиться. Срабатывает сама, когда игрок подходит, и по кнопке.
 * В тревогу не срабатывает: сохраниться посреди боя значило бы навсегда остаться в нём.
 * Params: Mesh, Name, Radius (см, 0 — только кнопкой), LightAt.
 */
UCLASS(NotPlaceable)
class OBOLON_API AObolonCheckpoint : public AActor, public IObolonUsable, public IObolonCellActor
{
    GENERATED_BODY()
public:
    AObolonCheckpoint();
    virtual void Setup(const FObolonCellObject& Object) override;
    virtual void OnUsed_Implementation(AActor* User) override;
    virtual void GetInteractionData(const AActor* User, FObolonInteractionData& Data) const override;
    virtual void GetHighlightParts(TArray<UMeshComponent*>& Parts) const override;
    virtual void BeginPlay() override;
    FName GetId() const { return PointID; }

private:
    UFUNCTION() void Near(UPrimitiveComponent* Mine, AActor* Other, UPrimitiveComponent* Theirs, int32 Body, bool bSweep, const FHitResult& Hit);
    /** Подошёл, но сейчас нельзя: попробовать ещё раз, пока он рядом. */
    void Try();
    bool Save(bool bQuiet);
    void Show();
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Body;
    UPROPERTY() TObjectPtr<UPointLightComponent> Light;
    UPROPERTY() TObjectPtr<USphereComponent> Zone;
    FTimerHandle Timer;
    FName PointID;
    FText Title;
    double SavedAt = -1000;
};

/** Экран смерти: что случилось и что можно сделать. */
UCLASS()
class OBOLON_API UObolonDeathWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    static UObolonDeathWidget* Make(APlayerController* Owner);
    struct FRow { FString Key, Text; };
    TArray<FRow> Rows;
    FString Reason;
    bool bShow = false;
protected:
    virtual void NativeTick(const FGeometry& G, float Dt) override;
    virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;
private:
    float Fade = 0;
};
