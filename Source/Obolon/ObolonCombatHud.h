#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "ObolonCombatHud.generated.h"

class AObolonCharacter;
struct FSlateBrush;

/**
 * Боевой интерфейс: здоровье, выносливость, броня и эффекты слева; оружие, патроны и состояние справа; обнаружение сверху;
 * в середине прицел, отметка попадания, направление удара, перезарядка и лечение.
 * Рисуется кодом в стиле подсказок и кругового меню; блюпринт-наследник /Game/Weapons/UI/WBP_CombatHud, если он есть, подхватится сам.
 * Описание: Docs/UI/CombatHUD.md.
 */
UCLASS()
class OBOLON_API UObolonCombatHudWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    static UObolonCombatHudWidget* Make(APlayerController* Owner);
    /** Чьё состояние показывать. nullptr — ничьё. */
    void Watch(const AObolonCharacter* Who);

    /** Коротко под прицелом: «Магазин пуст», «Бронежилет повреждён». */
    void Notice(const FString& Text, FLinearColor Color, float Seconds = 2.2f);
    const FString& GetNotice() const { return NoteText; }
    /** Ствол упёрся: пуля уйдёт не туда, куда смотрит прицел. */
    bool IsMuzzleBlocked() const { return bBlocked; }
    /** Сколько стрелок «откуда попали» видно сейчас. */
    int32 CountHurtMarks() const;

    /** Сколько секунд держится стрелка направления. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float HurtTime = 1.4f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float VignetteStrength = .55f;

protected:
    virtual void NativeTick(const FGeometry& G, float Dt) override;
    virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;

private:
    void Compare(const AObolonCharacter& P);
    TWeakObjectPtr<const AObolonCharacter> Source;
    /** Прежнее здоровье догоняет нынешнее: видно, сколько сняли. */
    float Trail = -1, Hurt = 0, WasHealth = -1;
    FString NoteText;
    FLinearColor NoteColor = FLinearColor::White;
    double NoteUntil = 0, NoteFrom = 0;
    /** Сигналы к глазу: мягкий — насторожились, резкий — обнаружен. */
    void Warn();
    uint8 WasAlert = 0;
    double SoftAt = -100, SharpAt = -100;
    int32 WasAmmo = -1, WasWear = -1;
    FGuid WasItem;
    TMap<FGuid, int32> GearWear;
    TMap<FName, double> Seen;
    int32 Tipsy = 0; // стадия, которая уже подписана
    bool bBlocked = false;
    FVector2f BlockedAt = FVector2f::ZeroVector;
    const FSlateBrush* Icon = nullptr;
    const FSlateBrush* ThrownIcon = nullptr;
    int32 ThrownCount = 0;
};
