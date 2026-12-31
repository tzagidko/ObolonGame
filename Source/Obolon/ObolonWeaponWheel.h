#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/ActorComponent.h"
#include "InputCoreTypes.h"
#include "ObolonWeaponInstance.h"
#include "ObolonWeaponWheel.generated.h"

class AObolonCharacter;
class UObolonWeapon;
struct FStreamableHandle;
class UObolonWeaponWheelWidget;

/** Одна строка сектора: экземпляр оружия, стопка гранат, кулаки или пачка сигарет. */
USTRUCT()
struct FObolonWheelEntry
{
    GENERATED_BODY()
    UPROPERTY() TObjectPtr<UObolonWeapon> Weapon;
    /** У гранат и кулаков InstanceID пуст. */
    UPROPERTY() FObolonWeaponInstance Item;
    /** Марка сигарет, Weapon тогда пуст. */
    UPROPERTY() FName Pack;
    /** Сигарета уже горит: выбор её тушит. */
    bool bPutOut = false;
    /** Гранат или сигарет в инвентаре, −1 — не считаются. */
    int32 Count = -1;
};

/**
 * Круговое меню оружия. Удержание Tab открывает, движение мыши выбирает сектор, колесо — экземпляр внутри него, отпускание подтверждает.
 * Короткое нажатие Tab, как и раньше, показывает вещи. Клавиши — действие IA_WeaponWheel: [/Script/Obolon.ObolonWeaponWheelComponent] OpenKeys.
 * Описание: Docs/UI/WeaponWheel.md.
 */
UCLASS(Config=Game, DefaultConfig, ClassGroup=(Obolon), meta=(BlueprintSpawnableComponent))
class OBOLON_API UObolonWeaponWheelComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UObolonWeaponWheelComponent();
    static constexpr int32 Sectors = 8;
    /** Нижняя ячейка — сигареты: три марки, колесо мыши перебирает их. */
    static constexpr int32 SmokeSector = 4;
    /** Где на круге категория: гранаты справа внизу от сигарет, устройства — слева вверху, кулаки — вместе с ножами. */
    static int32 SectorFor(EObolonWeaponCategory Kind);
    /** Категория сектора; у сигарет её нет — Fists. */
    static EObolonWeaponCategory KindOf(int32 Index);

    UPROPERTY(Config, EditAnywhere, Category="Obolon") TArray<FKey> OpenKeys = {EKeys::Tab, EKeys::Gamepad_LeftShoulder};
    /** Дольше этого, секунд, — меню; короче — список вещей. */
    UPROPERTY(Config, EditAnywhere, Category="Obolon") float HoldTime = .16f;
    /** Скорость игры, пока меню открыто: 0,15–0,25. */
    UPROPERTY(Config, EditAnywhere, Category="Obolon", meta=(ClampMin=0.05, ClampMax=1)) float TimeScale = .2f;
    /** Середина, в которой выбор не меняется: доля радиуса. */
    UPROPERTY(Config, EditAnywhere, Category="Obolon", meta=(ClampMin=0.05, ClampMax=0.9)) float DeadZone = .32f;
    /** На столько градусов нужно зайти за границу, чтобы сменить сектор. */
    UPROPERTY(Config, EditAnywhere, Category="Obolon", meta=(ClampMin=0, ClampMax=20)) float Hysteresis = 5;
    UPROPERTY(Config, EditAnywhere, Category="Obolon", meta=(ClampMin=0.1)) float Sensitivity = 1;

    // Кнопка
    void Press();
    void Release();
    bool Open();
    /** bConfirm — взять выбранное, иначе остаётся то, что было. */
    void Close(bool bConfirm);
    bool IsOpen() const { return bOpen; }
    /** Движение мыши: вправо и вверх. */
    void Point(const FVector2D& Move);
    /** Отклонение стика или точка в круге единичного радиуса. */
    void PointAt(const FVector2D& At);
    void Scroll(int32 Step);
    /** Цифры 1–8 при открытом меню. */
    void SetSector(int32 Index);

    /** Сектор по направлению: сверху по часовой. Was — прежний: у границы держится он. */
    static int32 SectorOf(const FVector2D& At, int32 Was, float Dead, float Slack);

    int32 GetSector() const { return Sector; }
    const TArray<FObolonWheelEntry>& GetEntries(int32 Index) const { return Entries[Index]; }
    int32 GetChosen(int32 Index) const { return Chosen[Index]; }
    /** Что возьмёт отпускание. nullptr — сектор пуст. */
    const FObolonWheelEntry* GetPick() const { return Entries[Sector].IsValidIndex(Chosen[Sector]) ? &Entries[Sector][Chosen[Sector]] : nullptr; }
    const FVector2D& GetPointer() const { return Pointer; }
    AObolonCharacter* Who() const;
    /** Последняя граната или устройство для клавиши 5. */
    UObolonWeapon* GetThrowable() const;
    /** Коротко нажали: показать или убрать список вещей. */
    FSimpleMulticastDelegate OnTap;

    virtual void TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn) override;

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
    void Gather();
    bool CanStay() const;
    /** Готовит меню и картинки заранее, по одной за раз: иначе всё грузилось бы в кадре первого открытия. */
    void Warm();
    void WarmBag(class UObolonWeaponIcons& Icons);
    TArray<FObolonWheelEntry> Entries[Sectors];
    /** Держит оружие из Entries: сами массивы сборщик мусора не видит. */
    UPROPERTY(Transient) TArray<TObjectPtr<UObolonWeapon>> Held;
    UPROPERTY(Transient) TObjectPtr<UObolonWeaponWheelWidget> Widget;
    TSharedPtr<FStreamableHandle> Looks, Picture;
    FSoftObjectPath Asked;
    FTimerHandle WarmTimer;
    bool bFonts = false;
    int32 Chosen[Sectors] = {};
    int32 Sector = 0;
    FVector2D Pointer = FVector2D::ZeroVector;
    float Since = 0, WasSpeed = 1;
    bool bOpen = false, bDown = false, bHadFocus = false, bSlowed = false;
};

/** Размытый и затемнённый фон. Отдельный: свой рисунок виджет кладёт поверх детей, а фон должен быть под секторами. */
UCLASS()
class OBOLON_API UObolonWheelBackWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    TWeakObjectPtr<const UObolonWeaponWheelWidget> Wheel;
protected:
    virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;
};

/** Один сектор: заливка цвета категории, картинка оружия, патроны, состояние. Блюпринт-наследник: WBP_WeaponWheelSegment. */
UCLASS()
class OBOLON_API UObolonWheelSegmentWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    int32 Index = 0;
    TWeakObjectPtr<const UObolonWeaponWheelWidget> Wheel;
protected:
    virtual void NativeTick(const FGeometry& G, float Dt) override;
    virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;
private:
    /** Насколько выдвинут: плавно. */
    float Lift = 0;
};

/** Середина: имя, «1 из 2», урон, состояние. Блюпринт-наследник: WBP_WeaponWheelCenter. */
UCLASS()
class OBOLON_API UObolonWheelCenterWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    TWeakObjectPtr<const UObolonWeaponWheelWidget> Wheel;
protected:
    virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;
};

/** Меню целиком: затемнение, размытие, восемь секторов и середина. Блюпринт-наследник: /Game/Weapons/UI/WBP_WeaponWheel. */
UCLASS()
class OBOLON_API UObolonWeaponWheelWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    UObolonWeaponWheelWidget(const FObjectInitializer& Init);
    static UObolonWeaponWheelWidget* Make(APlayerController* Owner);
    void Show(const UObolonWeaponWheelComponent* From);
    void Hide() { bShow = false; }
    bool IsShown() const { return bShow; }
    const UObolonWeaponWheelComponent* GetSource() const { return Source.Get(); }
    /** Раскрытие 0–1 в обычном времени, игра в это время замедлена. */
    float GetFade() const { return Fade; }

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") TSubclassOf<UObolonWheelSegmentWidget> SegmentClass;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") TSubclassOf<UObolonWheelCenterWidget> CenterClass;
    /** Радиусы и подписи — точек экрана при высоте 1080. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float Outer = 400;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float Inner = 158;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float OpenTime = .16f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float Darkness = .42f;
    /** 0 — без размытия. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float Blur = 5;
    FSlateBrush ActiveBrush, InactiveBrush;
    /** Масштаб и середина: меню — круг в центре экрана любой формы. */
    static float ScaleOf(const FVector2f& Size) { return FMath::Min(Size.Y / 1080, Size.X / 1000); }

protected:
    virtual void NativeOnInitialized() override;
    virtual void NativeTick(const FGeometry& G, float Dt) override;

private:
    TWeakObjectPtr<const UObolonWeaponWheelComponent> Source;
    UPROPERTY(Transient) TArray<TObjectPtr<UObject>> Looks;
    float Fade = 0;
    bool bShow = false;
};
