#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ObolonDummy.h"
#include "ObolonInteriorTypes.h"
#include "ObolonWorldTypes.h"
#include "ObolonInteract.generated.h"

class AObolonCharacter;
class UArrowComponent;
class UBoxComponent;
class USoundBase;
class UStaticMeshComponent;

/** Состояния объектов лежат в реестре строкой: запись структуры сохранения целиком, одно поле Values["State"]. */
namespace ObolonState
{
    template<class T> void Pack(const T& S, FObolonCellObjectState& To)
    {
        FString Text;
        T::StaticStruct()->ExportText(Text, &S, nullptr, nullptr, PPF_None, nullptr);
        To.Values.Add(TEXT("State"), Text);
    }
    template<class T> bool Unpack(const FObolonCellObjectState& From, T& S)
    {
        const FString* Text = From.Values.Find(TEXT("State"));
        return Text && T::StaticStruct()->ImportText(**Text, &S, nullptr, PPF_None, nullptr, TEXT("State"));
    }
    OBOLON_API USoundBase* Sound(const FString& Name);
    OBOLON_API void Play(const AActor* At, const FString& Name, float Volume = 1);
}

/**
 * Дверь: створка на петлях, двойная, раздвижная или рольставни. Tick включён только во время движения.
 * Точка актора — середина проёма на полу, X — наружу, створка перекрывает проём вдоль Y.
 * Params: Mesh, Kind (Swing, Double, Slide, SlideDouble, Shutter), Width, Height, State, Key, Power, Entrance, Name, Sound, Swing (1, -1, 0 — от игрока), Angle, OneSide.
 */
UCLASS(NotPlaceable)
class OBOLON_API AObolonDoor : public AActor, public IObolonUsable, public IObolonCellActor
{
    GENERATED_BODY()
public:
    AObolonDoor();
    virtual void Setup(const FObolonCellObject& Object) override;
    virtual void LoadCellState(const FObolonCellObjectState& State) override;
    virtual void SaveCellState(FObolonCellObjectState& State) const override;
    virtual void OnUsed_Implementation(AActor* User) override;
    virtual EObolonPrompt GetPrompt(const AActor* User, FText& Name) const override;
    virtual void Tick(float Dt) override;
    virtual void BeginPlay() override;

    UFUNCTION(BlueprintPure, Category="Obolon") EObolonDoorState GetState() const { return State; }
    /** Открывает, даже если дверь ведёт в помещение, которое ещё не готово: вызывает вход, когда всё загружено. */
    void OpenFor(const AActor* User);
    void Shut();
    FName GetId() const { return DoorID; }
    int32 GetPauses() const { return Pauses; }

private:
    void Pose();
    bool Blocks(float At) const;
    void SetState(EObolonDoorState To);
    FBox LeafBox(int32 I) const;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Leaves;
    FName DoorID, Key, Power, Entrance;
    FString Kind, SoundName;
    FText Title;
    EObolonDoorState State = EObolonDoorState::Closed;
    float Width = 90, Height = 210, Angle = 95, Alpha = 0, Waited = 0, MeshZ = 210, Speed = 1.6f;
    int32 Side = 1, FixedSide = 0, Pauses = 0;
    bool bUnlocked = false, bOneSide = false, bTouched = false;
};

/**
 * Вход в помещение. Помещения стоят на своих местах, поэтому обычно вход непрерывный: E просит загрузку и, когда пол, стены и коллизия готовы, открывает дверь (Door).
 * Лестницы на крышу и люки переносят игрока (Transfer): место проверяется капсулой, запасное — последний безопасный выход.
 */
UCLASS(NotPlaceable)
class OBOLON_API AObolonInteriorEntrance : public AActor, public IObolonUsable, public IObolonCellActor
{
    GENERATED_BODY()
public:
    AObolonInteriorEntrance();
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<USceneComponent> Root;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UBoxComponent> Trigger;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UArrowComponent> Arrow;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UStaticMeshComponent> Mesh;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FName EntranceID;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FName BuildingID;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FName InteriorID;
    /** Парный вход: другая дверь этого помещения или верх лестницы. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FName ExitID;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") EObolonBuildingAccess AccessType = EObolonBuildingAccess::Full;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float InteractionDistance = 220;
    /** Где игрок окажется внутри и снаружи: точка на полу и куда смотреть. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FTransform InteriorTransform;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FTransform ExteriorTransform;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") bool bLocked = false;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") bool bBlocked = false;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") bool bEnabled = true;
    /** Помещение отдельным уровнем. В городе не используется: все помещения собираются на месте (Docs/Interiors/InteriorStreaming.md). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") TSoftObjectPtr<UWorld> InteriorLevel;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FText InteractionText;

    virtual void Setup(const FObolonCellObject& Object) override;
    virtual void OnUsed_Implementation(AActor* User) override;
    virtual EObolonPrompt GetPrompt(const AActor* User, FText& Name) const override;
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    /** Начинает вход или выход. Door — дверь, которую открыть, когда помещение готово. false, если вход занят или закрыт. */
    bool TryUse(AObolonCharacter* Who, AObolonDoor* Door);
    bool IsBusy() const { return bBusy; }

private:
    void Check();
    void Finish(const FText& Message);
    UPROPERTY() TObjectPtr<AObolonCharacter> User;
    TWeakObjectPtr<AObolonDoor> Waiting;
    bool bBusy = false, bTransfer = false, bGoingOut = false, bFaded = false;
    double Until = 0;
    FName Key;
    EObolonPrompt Verb = EObolonPrompt::Enter;
    FTimerHandle Timer;
};

/** Шкаф, холодильник, ящик, сейф… Содержимое выбирается один раз по таблице и постоянному Seed. Params: Mesh, Lid, LidAt, LidTurn, LidMove, Table, Items, Key, State, Name, Cache, Sound. */
UCLASS(NotPlaceable)
class OBOLON_API AObolonLootContainer : public AActor, public IObolonUsable, public IObolonCellActor
{
    GENERATED_BODY()
public:
    AObolonLootContainer();
    virtual void Setup(const FObolonCellObject& Object) override;
    virtual void LoadCellState(const FObolonCellObjectState& State) override;
    virtual void SaveCellState(FObolonCellObjectState& State) const override;
    virtual void OnUsed_Implementation(AActor* User) override;
    virtual EObolonPrompt GetPrompt(const AActor* User, FText& Name) const override;
    virtual void Tick(float Dt) override;

    EObolonContainerState GetState() const { return State; }
    const TMap<FName, int32>& GetItems() const { return Items; }
    FName GetId() const { return ContainerID; }

private:
    void Pose();
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Body;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Lid;
    FName ContainerID, Table, Key;
    TMap<FName, int32> Items, Fixed;
    FText Title;
    FString SoundName;
    FVector LidAt = FVector::ZeroVector, LidMove = FVector::ZeroVector;
    FRotator LidTurn = FRotator::ZeroRotator;
    EObolonContainerState State = EObolonContainerState::Closed;
    float Alpha = 0;
    bool bUnlocked = false, bCache = false, bTouched = false;
};

/** Рубильник или щиток: включает группу света своего помещения и двери с параметром Power. Params: Mesh, On, Needs (предмет), Name. */
UCLASS(NotPlaceable)
class OBOLON_API AObolonSwitch : public AActor, public IObolonUsable, public IObolonCellActor
{
    GENERATED_BODY()
public:
    AObolonSwitch();
    bool IsOn() const { return bOn; }
    virtual void Setup(const FObolonCellObject& Object) override;
    virtual void LoadCellState(const FObolonCellObjectState& State) override;
    virtual void SaveCellState(FObolonCellObjectState& State) const override;
    virtual void OnUsed_Implementation(AActor* User) override;
    virtual EObolonPrompt GetPrompt(const AActor* User, FText& Name) const override;
private:
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Body;
    FName SwitchID, Needs;
    FText Title;
    bool bOn = false, bTouched = false;
};
