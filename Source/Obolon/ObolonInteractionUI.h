#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "ObolonInteract.h"
#include "ObolonInteraction.h"
#include "ObolonInteractionUI.generated.h"

/**
 * Окна взаимодействия: Docs/Interaction/InteractionUI.md. Рисуются кодом (NativePaint): рваная рамка, контур и пиктограммы — векторные,
 * поэтому одинаково чёткие при любом разрешении. Один экземпляр каждого окна на игрока, при наведении ничего не создаётся.
 */

/** Подсказка у прицела. Блюпринт-наследник: /Game/Obolon/Interaction/UI/WBP_InteractionPrompt. Живёт на событиях компонента. */
UCLASS()
class OBOLON_API UObolonInteractionWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    static UObolonInteractionWidget* Make(APlayerController* Owner);
    /** Чьи события показывать. nullptr — ничьи. */
    void Watch(UObolonInteractionComponent* To);
    /** Подсказка без компонента: «Выйти из машины». Пустые данные убирают её. */
    void ShowNote(const FObolonInteractionData& Data);
    UFUNCTION(BlueprintPure, Category="Obolon") bool IsShown() const { return bShow; }
    UFUNCTION(BlueprintPure, Category="Obolon") float GetFade() const { return Fade; }
    const FObolonInteractionData& GetData() const { return Data; }
    /** Точек экрана от прицела до верха подсказки, при высоте 1080. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float Below = 74;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float FadeTime = .14f;
    /** Расстояние до объекта рядом с именем. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") bool bShowDistance = false;

    // Палитра.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon|Colors") FColor Text = FColor(0xF2, 0xE7, 0xCE);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon|Colors") FColor Ink = FColor(0x18, 0x19, 0x1D);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon|Colors") FColor Ready = FColor(0xEF, 0xB6, 0x38);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon|Colors") FColor Active = FColor(0x4D, 0xBB, 0xA9);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon|Colors") FColor Shut = FColor(0xC7, 0x55, 0x38);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon|Colors") FColor Quiet = FColor(0x85, 0x85, 0x7C);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon|Colors") FColor Done = FColor(0x8E, 0xBE, 0x59);

protected:
    virtual void NativeTick(const FGeometry& G, float Dt) override;
    virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;
    virtual void NativeDestruct() override;

private:
    UFUNCTION() void Changed(AActor* Target, const FObolonInteractionData& New);
    UFUNCTION() void Started(AActor* Target, float Duration);
    UFUNCTION() void Progressed(AActor* Target, float Value);
    UFUNCTION() void Completed(AActor* Target, FName ObjectID);
    UFUNCTION() void Cancelled(AActor* Target, EObolonInteractionCancel Why);
    UFUNCTION() void Failed(AActor* Target, const FText& Reason);
    void Set(const FObolonInteractionData& New, bool bOn);

    TWeakObjectPtr<UObolonInteractionComponent> Source;
    FObolonInteractionData Data;
    float Fade = 0, Grow = 0, Progress = 0, Flash = 0, Shake = 0;
    bool bShow = false, bNote = false, bHolding = false;
};

/** Панель на ПКМ справа от героя: имя, состояние и до пяти действий. Содержимое — UObolonInteractionComponent::GetCard. */
UCLASS()
class OBOLON_API UObolonCardWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    static UObolonCardWidget* Make(APlayerController* Owner);
    void Watch(UObolonInteractionComponent* To) { Source = To; }
    float GetFade() const { return Fade; }
    /** Где панель нарисована, точки экрана при высоте 1080. */
    const FBox2f& GetPlace() const { return Place; }
    /** От середины экрана до левого края панели, при высоте 1080. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float Aside = 190;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float FadeTime = .12f;

protected:
    virtual void NativeTick(const FGeometry& G, float Dt) override;
    virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;

private:
    TWeakObjectPtr<UObolonInteractionComponent> Source;
    /** Гаснет с прежним текстом. */
    FObolonCard Card;
    int32 Row = 0;
    float Fade = 0, Mark = 0; // Mark — где сейчас выделение, в строках: переезжает, а не прыгает
    mutable FBox2f Place;
};

/** Окно хранилища, прилавка, отдыха, содержимого ящика и объявления. О самих объектах не знает ничего, кроме IObolonPanelSource. */
UCLASS()
class OBOLON_API UObolonPanelWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    static UObolonPanelWidget* Make(APlayerController* Owner);
    void Open(const FObolonPanelPage& InPage);
    void Close() { bShow = false; }
    bool IsOpen() const { return bShow; }
    void SetPage(const FObolonPanelPage& InPage);
    void Move(int32 DX, int32 DY);
    /** Для проверок: с какой стрелки начинать путь к строке (0, 0 — она уже выбрана) и до скольких строк стрелками не дойти. false — пути нет. */
    bool FindWay(int32 ToColumn, FName Id, FIntPoint& Key, int32& Lost) const;
    /** Строка под мышью (точки окна) становится выбранной. false — под ней ничего нет. */
    bool Point(const FVector2D& At);
    /** Раздел под мышью или −1. */
    int32 PointTab(const FVector2D& At) const;
    int32 GetColumn() const { return Column; }
    FName GetRow() const { return Page.Rows[Column].IsValidIndex(Row) ? Page.Rows[Column][Row].Id : NAME_None; }
    const FObolonPanelPage& GetPage() const { return Page; }

protected:
    virtual void NativeTick(const FGeometry& G, float Dt) override;
    virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;

private:
    struct FSpot { FBox2D Box; int32 Column, Row; };
    mutable TArray<FSpot> Spots;
    mutable TArray<FBox2D> TabSpots;
    /** Во сколько раз окно уменьшено, чтобы поместиться на экран. */
    mutable float Shrink = 1;
    /** Столбец с разделами: сетка ячеек или строки. Возвращает высоту; без пера только меряет. */
    float PaintGroups(struct FObolonPanelPen* Pen, int32 Side, FVector2f At, float Wide) const;
    /** Картинка вещи. Снимается заранее, по одной за кадр, а не во время рисования. */
    const FSlateBrush* FindIcon(const FObolonPanelRow& Item, bool bMake) const;
    /** Один шаг стрелкой от данной ячейки. */
    void Step(int32& InColumn, int32& InRow, int32 DX, int32 DY) const;
    FObolonPanelPage Page;
    int32 Column = 0, Row = 0;
    float Fade = 0;
    bool bShow = false;
};
