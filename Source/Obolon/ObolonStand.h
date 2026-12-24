#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ObolonInteract.h"
#include "ObolonMountable.h"
#include "ObolonStand.generated.h"

class UObolonMountSeat;
class UProceduralMeshComponent;
class UStaticMeshComponent;

/** Место у коновязи или на парковке. Сантиметры от начала модели: X — от стойки к лошади (у парковки — вперёд по ходу самоката). */
USTRUCT(BlueprintType)
struct OBOLON_API FObolonStandSlot
{
    GENERATED_BODY()
    /** Точка под серединой транспорта и куда он смотрит. */
    UPROPERTY(BlueprintReadOnly, Category="Obolon") FTransform Place;
    /** Кольцо верёвки или фиксатор колеса: на него смотрит игрок. */
    UPROPERTY(BlueprintReadOnly, Category="Obolon") FVector Tie = FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") bool bBroken = false;
};

/** Верёвка: труба по кривой с провисанием. Столкновений нет, физики тоже: форма считается из двух концов. */
UCLASS(ClassGroup=(Obolon))
class OBOLON_API UObolonRopeComponent : public USceneComponent
{
    GENERATED_BODY()
public:
    /** Длина, если её вытянуть, см. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon", meta=(ClampMin=20)) float Length = 175;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon", meta=(ClampMin=0.5)) float Radius = 1.25f;
    /** От A до B. Floor — ниже не провисает; Body — тело лошади, сквозь которое не идёт; Rings — подробность. */
    void Lay(const FVector& A, const FVector& B, double Floor, const FTransform& Body, int32 Rings, float Sway);
    void Hide();
    bool IsLaid() const { return bLaid; }
    /** Насколько середина ниже прямой между концами, см. */
    float GetSag() const { return Sag; }
    const TArray<FVector>& GetLine() const { return Line; }
    uint32 Colour = 0xb79a6a;
private:
    UPROPERTY(Transient) TObjectPtr<UProceduralMeshComponent> Tube;
    TArray<FVector> Line;
    int32 Built = 0;
    float Sag = 0;
    bool bLaid = false;
};

/** Что сделает кнопка у стойки. */
enum class EObolonStandAct : uint8 { None, Put, Take, Busy, Broken, NoMount, Fallen, NoWay };

/**
 * Место, где оставляют транспорт: общее у коновязи и парковки самокатов. Сама стойка ничего не хранит: кто где стоит, помнит транспорт
 * (FObolonMountSaveState), поэтому два самоката не окажутся в одном месте и ни один не удвоится. Записи — Content/Obolon/Runtime/Stands.json,
 * их делает Tools/Env/parking.py из Geo/Authoring/HorseHitchingPosts.csv и ScooterParking.csv.
 * Params: Mesh, Name, Slots («x y yaw; …»), Ties («x y z; …»), Bad (номера сломанных мест с нуля), Damaged=1 (сломано всё), Reach (откуда берётся транспорт, см).
 */
UCLASS(Abstract, NotPlaceable)
class OBOLON_API AObolonMountStand : public AActor, public IObolonUsable, public IObolonCellActor, public IObolonMechanism
{
    GENERATED_BODY()
public:
    AObolonMountStand();
    /** Дальше стойка не действует, см. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float InteractionDistance = 260;
    /** Из какого круга вокруг места берётся лошадь или самокат, см. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float Reach = 900;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") bool bUsable = true;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") bool bDamaged = false;

    virtual EObolonMountKind GetKind() const { return EObolonMountKind::Other; }
    FName GetId() const { return StandID; }
    UFUNCTION(BlueprintPure, Category="Obolon") FIntPoint GetCell() const { return Cell; }
    UFUNCTION(BlueprintPure, Category="Obolon") int32 GetSlotCount() const { return Slots.Num(); }
    const FObolonStandSlot* GetSlot(int32 I) const { return Slots.IsValidIndex(I) ? &Slots[I] : nullptr; }
    /** Место на земле: сантиметры мира. */
    FTransform GetPlace(int32 I) const;
    /** То же по записи реестра, пока актора нет. */
    static bool PlaceOf(const FObolonCellObject& Object, int32 I, FTransform& Out);
    FVector GetTie(int32 I) const;
    /** Кто записан за местом: и загруженный транспорт, и тот, что в выгруженной ячейке. */
    FName GetOccupant(int32 I) const;
    TArray<int32> GetOccupiedSlots() const;
    /** Свободное целое место, ближайшее к Near. INDEX_NONE — нет. */
    int32 FindFree(int32 Near) const;
    /** Лошадь или самокат, который можно поставить: рядом, стоит, без седока, ни к чему не приставлен. */
    AActor* FindMount(int32 Slot, bool& bFallen) const;
    /** Ставит транспорт на место I плавно, по проверенному пути. false — занято, сломано или не пройти. */
    bool Put(AActor* Mount, int32 I, AActor* User);
    /** Освобождает место. */
    bool Take(int32 I, AActor* User);

    virtual void Setup(const FObolonCellObject& Object) override;
    virtual void OnUsed_Implementation(AActor* User) override;
    virtual void GetInteractionData(const AActor* User, FObolonInteractionData& Data) const override;
    virtual void GetHighlightParts(TArray<UMeshComponent*>& Parts) const override;
    /** Транспорт встал на место или ушёл с него. */
    virtual void SlotChanged(int32 I) {}

protected:
    struct FPlan { EObolonStandAct Act = EObolonStandAct::None; int32 Slot = INDEX_NONE; TWeakObjectPtr<AActor> Mount; };
    FPlan Plan(const AActor* User) const;
    /** Место, на которое смотрит игрок. */
    int32 Aimed(const AActor* User) const;
    /** Слова: поставить, снять, занято, сломано, нет рядом, не пройти. */
    virtual FText Words(EObolonStandAct Act) const { return FText(); }
    virtual void Detail(FObolonInteractionData& Data, const FPlan& P) const {}
    virtual float HoldTime() const { return 0; }
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Body;
    TArray<FObolonStandSlot> Slots;
    FName StandID;
    FIntPoint Cell = FIntPoint(-1, -1);
    FText Title;
private:
    mutable FPlan Seen;
    mutable double SeenAt = -1; // путь к месту проверяется не чаще двух раз в секунду
};

/** Коновязь: старая велопарковка, к которой привязывают лошадей. Params: ещё Rope (длина верёвки, см), Tint (цвета верёвок, RGB через пробел). */
UCLASS()
class OBOLON_API AObolonHitchingPost : public AObolonMountStand
{
    GENERATED_BODY()
public:
    AObolonHitchingPost();
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float RopeLength = 175;
    /** Дальше верёвка считается реже, ещё дальше не видна, см. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float RopeNear = 2500;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float RopeFar = 9000;
    virtual EObolonMountKind GetKind() const override { return EObolonMountKind::Horse; }
    const UObolonRopeComponent* GetRope(int32 I) const { return Ropes.IsValidIndex(I) ? Ropes[I].Get() : nullptr; }
    virtual void Setup(const FObolonCellObject& Object) override;
    virtual void BeginPlay() override;
    virtual void Tick(float Dt) override;
    virtual void SlotChanged(int32 I) override;
    int32 GetRopeUpdates() const { return Updates; }
protected:
    virtual FText Words(EObolonStandAct Act) const override;
    virtual float HoldTime() const override { return .8f; }
private:
    void Look();
    UPROPERTY(Transient) TArray<TObjectPtr<UObolonRopeComponent>> Ropes;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Knots;
    TArray<uint32> Tints;
    FTimerHandle Timer;
    int32 Updates = 0;
};

/**
 * Парковка самокатов. С питанием (Power — ID генератора или щита, как у ламп и ворот) и Charge=1 заряжает то, что в ней стоит.
 * Params: ещё Power, Charge, Rate (процентов в минуту), Lamps («x y z; …» — огоньки мест), Light («x y z» — свет под навесом).
 */
UCLASS()
class OBOLON_API AObolonScooterParking : public AObolonMountStand
{
    GENERATED_BODY()
public:
    AObolonScooterParking();
    /** Процентов батареи в секунду. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float ChargeRate = .5f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") bool bChargingSupported = false;
    virtual EObolonMountKind GetKind() const override { return EObolonMountKind::Scooter; }
    UFUNCTION(BlueprintPure, Category="Obolon") bool IsPowerAvailable() const;
    UFUNCTION(BlueprintPure, Category="Obolon") bool CanCharge() const { return bChargingSupported && IsPowerAvailable(); }
    virtual void Setup(const FObolonCellObject& Object) override;
    virtual void BeginPlay() override;
    virtual void SlotChanged(int32 I) override { Show(); }
    virtual void PowerChanged() override { Show(); }
    /** Огонёк места: 0 заряжается, 1 свободно или заряжен, 2 нет питания. */
    int32 GetLamp(int32 I) const;
protected:
    virtual FText Words(EObolonStandAct Act) const override;
    virtual void Detail(FObolonInteractionData& Data, const FPlan& P) const override;
private:
    void Show();
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Lamps;
    UPROPERTY(Transient) TObjectPtr<class UPointLightComponent> Light;
    TArray<FVector> LampAt;
    TOptional<FVector> LightAt;
    FName Power;
    FTimerHandle Timer;
};
