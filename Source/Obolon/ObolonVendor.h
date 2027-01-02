#pragma once
#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "ObolonEquipment.h"
#include "ObolonInteract.h"
#include "ObolonStash.h"
#include "ObolonVendor.generated.h"

class AObolonCharacter;
class UCapsuleComponent;
class UObolonRiderFigure;
class UObolonWeaponDisplayComponent;
class USkeletalMesh;

/** Раздел прилавка. */
UENUM(BlueprintType)
enum class EObolonGoodsKind : uint8 { Weapon, Ammo, Medicine, Cigarettes, Backpack, Gear, Mods, Food, Tools, Drinks, Feed };

/** Одна строка ассортимента. */
USTRUCT(BlueprintType)
struct OBOLON_API FObolonStockRow
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") EObolonGoodsKind Kind = EObolonGoodsKind::Tools;
    /** WeaponID, GearID или ItemID из DA_Items — смотря по разделу. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FName ID;
    /** Сколько раз можно купить. 0 — всегда есть. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon", meta=(ClampMin=0)) int32 Count = 0;
    /** Через столько суток после покупки запас снова полон. 0 — распродано насовсем. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon", meta=(ClampMin=0)) int32 Restock = 0;
    /** Сколько штук продаётся за раз: 30 патронов, пачка из 20 сигарет. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon", meta=(ClampMin=1)) int32 Pack = 1;
    /** Состояние оружия и экипировки, %. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon", meta=(ClampMin=1, ClampMax=100)) float Durability = 90;
    /** Где этот товар лежит и висит на самом деле, от ног торговца: X — к покупателям. Продано — с прилавка пропадает. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") TArray<FTransform> Places;
};

/** Ассортимент: DA_Stock_MinskyMarket. */
UCLASS(BlueprintType)
class OBOLON_API UObolonVendorStock : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") TArray<FObolonStockRow> Rows;
};

/** Цены: DA_Prices_MinskyMarket. Постоянные, от спроса не меняются. */
UCLASS(BlueprintType)
class OBOLON_API UObolonVendorPrices : public UDataAsset
{
    GENERATED_BODY()
public:
    /** Талонов за штуку. Чего здесь нет — по Price из DA_Items или экипировки. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") TMap<FName, float> Prices;
    /** Какую долю цены он платит сам. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon", meta=(ClampMin=0, ClampMax=1)) float Share = .4f;
    /** То же для отдельных видов вещей (Category в DA_Items): за ценности платит больше. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") TMap<FName, float> ShareOf;
    /** Чего не берёт: виды вещей. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") TArray<FName> Refuses;

    /** За одну штуку, 0 — не торгует. */
    float PriceOf(FName ID) const;
    /** Сколько просит. */
    int32 Ask(FName ID, int32 Count = 1) const { return FMath::CeilToInt32(PriceOf(ID) * Count - .001f); }
    /** Сколько даёт. 0 — не берёт. Больше собственной цены не заплатит никогда. */
    int32 Pay(FName Item, int32 Count) const;
    int32 Pay(const FObolonWeaponInstance& Weapon) const;
    int32 Pay(const FObolonGearItem& Gear) const;
};

/** Что торговец говорит по одному поводу: каждый раз другая строка. */
USTRUCT(BlueprintType)
struct OBOLON_API FObolonVendorLines
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon", meta=(MultiLine=true)) TArray<FText> Lines;
};

/** Торговец: DA_Vendor_MinskyMarket, DA_Vendor_Kiosk. */
UCLASS(BlueprintType)
class OBOLON_API UObolonVendorProfile : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FText Title;
    /** Что написано в окне, пока ничего не куплено. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FText Hello;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UObolonVendorStock> Stock;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UObolonVendorPrices> Prices;
    /** Кто это: модель на SK_Rider_Skeleton, позы у неё те же. Пусто — модель героя. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") TSoftObjectPtr<USkeletalMesh> Body;
    /** Во что одет: экипировка по GearID и отдельные модели на точках тела (UObolonEquipmentComponent::Points). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") TArray<FName> Wears;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") TArray<FObolonGearPart> Look;
    /** Край прилавка от ног торговца, см: X — вперёд, Z — вверх. На него он опирается, пока никого нет. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") FVector Counter = FVector(46, 0, 100);
    /**
     * Реплики по поводам: Hello, Night, Mounted, Drunk — подошёл; Armed — достал оружие, Calm — убрал; Dark — нет тока, Light — ток появился;
     * Buy, Bulk, Sell, Poor, Full — торговля. Чего нет, о том он молчит: в окне остаются обычные слова.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") TMap<FName, FObolonVendorLines> Lines;
    /** Генератор, без которого он не торгует (ObjectId). Пусто — ток не нужен. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FName Power;
    /** Ставня окошка: опускается, когда у покупателя оружие в руках. Место — верхний край от ног торговца, вниз модель вытягивается сама. Пусто — окошка нет. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") TSoftObjectPtr<UStaticMesh> Hatch;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") FTransform HatchAt;
};

USTRUCT()
struct FObolonVendorSaveState
{
    GENERATED_BODY()
    UPROPERTY() FName VendorID;
    /** Сколько осталось того, что кончается. */
    UPROPERTY() TMap<FName, int32> Left;
    /** День последней покупки того, что пополняется. */
    UPROPERTY() TMap<FName, int32> SoldOn;
    /** Что ему продали: можно выкупить за те же деньги. */
    UPROPERTY() FObolonStashState Bought;
};

/**
 * Торговец: Минский рынок и ларёк во дворе. Настоящий человек за прилавком, а не окно в стене: своя модель (SK_Vendor) на скелете героя, смотрит на подошедшего.
 * Товар лежит на прилавке и висит на стене моделями из ассортимента. Чем и почём торгует — в данных (BP_Vendor_MinskyMarket → DA_Vendor → DA_Stock, DA_Prices).
 * Убить его нельзя: торговцев в игре два. Описание: Docs/Market/Vendor.md.
 */
UCLASS(Blueprintable)
class OBOLON_API AObolonVendor : public AActor, public IObolonUsable, public IObolonCellActor, public IObolonPanelSource
{
    GENERATED_BODY()
public:
    AObolonVendor();
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UObolonVendorProfile> Profile;

    virtual void Setup(const FObolonCellObject& Object) override;
    virtual void LoadCellState(const FObolonCellObjectState& State) override;
    virtual void SaveCellState(FObolonCellObjectState& State) const override;
    virtual void OnUsed_Implementation(AActor* User) override;
    virtual void GetInteractionData(const AActor* User, FObolonInteractionData& Data) const override;
    virtual void GetHighlightParts(TArray<UMeshComponent*>& Parts) const override {}
    virtual void FillPage(FObolonPanelPage& Page) const override;
    virtual bool Pick(int32 Column, FName Row, bool bAll, AActor* User) override;
    virtual void Shift(int32 Column, FName Row, AActor* User) override { SetTab((Tab + 1) % FMath::Max(1, GetTabs().Num())); }
    virtual void SetTab(int32 To) override;
    virtual void PanelClosed() override;
    virtual void Tick(float Dt) override;

    static const FName Money;
    const FObolonStockRow* FindRow(FName ID) const;
    /** Сколько ещё можно купить; −1 — сколько угодно. */
    int32 GetLeft(const FObolonStockRow& Row) const;
    /** Купить Times раз. Деньги и товар меняются вместе или никак. */
    bool Buy(FName ID, int32 Times, AActor* User);
    /** Строка окна «С собой»: стопка, оружие или экипировка. bAll — вся стопка. */
    bool Sell(FName Row, bool bAll, AActor* User);
    const FObolonStashState& GetBought() const { return Bought; }
    /** Моделей товара на виду. */
    int32 CountShown() const { return Goods.Num(); }
    UObolonRiderFigure* GetFigure() const { return Figure; }
    static FText NameOf(EObolonGoodsKind Kind);
    /** Нет тока: темно, холодильники стоят, торговли нет. */
    bool IsDark() const { return bDark; }
    /** Окошко: 0 — открыто, 1 — закрыто. */
    float GetShut() const { return Shut; }
    /** Почему сейчас не торгует; пусто — торгует. */
    FText WhyClosed() const;
    /** Последняя реплика вслух и её повод. Для проверок. */
    FName GetSpoken() const { return Spoken; }

protected:
    virtual void BeginPlay() override;

private:
    /** Номера разделов: виды товара по порядку, −1 — проданное ему. */
    TArray<int32> GetTabs() const;
    bool BuyBack(FName Row, AActor* User);
    bool Give(const FObolonStockRow& Row, AObolonCharacter& Who);
    bool Deny(const FText& Why) const;
    void Done(const FText& Text);
    void ShowGoods();
    /** Герой подходит: картинки окна снимаются заранее, по одной за кадр. */
    void Warm();
    int32 WarmRow = 0, WarmWait = 0;
    bool PoseBody(struct FObolonRiderPose& P) const;
    /** Строка на этот повод, не та же, что в прошлый раз. */
    FText Line(FName What);
    /** Сказать вслух: субтитром с именем, как охрана. */
    void Talk(FName What);
    /** С чем подошли: от этого и слова. */
    FName MoodOf(const AObolonCharacter* Who) const;
    void Watch(const AObolonCharacter* Who, float Off, float Dt);
    UPROPERTY() TObjectPtr<UCapsuleComponent> Body;
    UPROPERTY(Transient) TObjectPtr<UObolonRiderFigure> Figure;
    UPROPERTY(Transient) TArray<TObjectPtr<USceneComponent>> Goods;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Hatch;
    TMap<FName, int32> LastLine;
    FName Spoken;
    float Shut = 0, PowerIn = 0, Away = 1e3f, Calm = 0, Silent = 0;
    int32 Bulk = 0;
    bool bDark = false, bArmed = false, bGreeted = false;
    FName VendorID;
    TMap<FName, int32> Left, SoldOn;
    int32 Today() const;
    int32 ShownDay = 0;
    FObolonStashState Bought;
    FText Said;
    int32 Tab = 0;
    float Time = 0, Lean = 1, Hand = 0, HandTime = 0;
    FRotator Look = FRotator::ZeroRotator;
    bool bTouched = false, bTrading = false;
};
