#pragma once
#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "ObolonInteriorTypes.h"
#include "ObolonMountable.h"
#include "ObolonWorldTypes.h"
#include "ObolonMount.generated.h"

class UMaterialInterface;
class UStaticMesh;
class UStaticMeshComponent;

/** Почему транспорту сюда нельзя. */
enum class EObolonMountBar : uint8
{
    None,
    Edge, // край района, вода, спуск в переход, ещё не построенная ячейка: мягкая остановка
    Wall  // здание или помещение: удар
};

/** Состояние транспорта в сохранении. Лежит в Values["State"] записи реестра, место — в её Transform. */
USTRUCT(BlueprintType)
struct OBOLON_API FObolonMountSaveState
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) EObolonMountKind Kind = EObolonMountKind::Other;
    /** По нему восстанавливается транспорт, которого нет в списке мест (например, созданный в игре). */
    UPROPERTY(SaveGame) FSoftClassPath Class;
    UPROPERTY(SaveGame) bool bOccupied = false;
    /** Кто сидел. Игрок в проекте один. */
    UPROPERTY(SaveGame) FName Rider;
    /** Самокат лежит на боку после падения. */
    UPROPERTY(SaveGame) bool bToppled = false;
};

/** Временные модели из стандартных примитивов: 0 — куб, 1 — цилиндр, 2 — шар. Размер в сантиметрах. */
namespace ObolonShape
{
    OBOLON_API UStaticMeshComponent* Add(AActor* Owner, USceneComponent* Parent, int32 Type, const FVector& At, const FVector& Size, uint32 RGB, const FRotator& Turn = FRotator::ZeroRotator);
}

/** Временное тело всадника из примитивов: стоит на платформе, держит руль, сидит в седле. Пропадёт само, когда у персонажа появится скелетная модель. */
UCLASS()
class OBOLON_API UObolonRiderFigure : public USceneComponent
{
    GENERATED_BODY()
public:
    void Build();
    void Show(bool bOn);
    void Pose(const FObolonRiderPose& P);
private:
    void Limb(int32 First, const FVector& A, const FVector& B, float Upper, float Lower, const FVector& Bend);
    void Bone(int32 Index, const FVector& A, const FVector& B, float Width);
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Parts;
};

/** Камера транспорта: смотрит туда же, куда игрок, не проходит сквозь стены, догоняет плавно и покачивается. */
UCLASS(ClassGroup=(Obolon), meta=(BlueprintSpawnableComponent))
class OBOLON_API UObolonMountArm : public USpringArmComponent
{
    GENERATED_BODY()
public:
    UObolonMountArm();
    /** Сила покачивания камеры, 0 выключает. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon", meta=(ClampMin=0, ClampMax=3)) float BobIntensity = 1;
    /** Покачивание этого кадра, см. Задаёт транспорт. */
    float Bob = 0;
    void Follow(AObolonCharacter* Rider);
    virtual void TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn) override;
protected:
    virtual void BeginPlay() override;
private:
    TWeakObjectPtr<AObolonCharacter> Whom;
    float Shoulder = 0;
};

/**
 * Место седока и всё, что у видов транспорта общее: занятость, подсказка, размеры, поиск пола, запретные места,
 * место в реестре мира и в сохранении. Компонент стоит там, куда садится персонаж.
 */
UCLASS(ClassGroup=(Obolon), meta=(BlueprintSpawnableComponent))
class OBOLON_API UObolonMountSeat : public USceneComponent
{
    GENERATED_BODY()
public:
    UObolonMountSeat();
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FText MountName;
    /** Слова подсказки: сесть и сойти. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FText EnterText;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FText ExitText;
    /** false — сломан или закрыт. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon") bool bUsable = true;
    /** Половина длины, ширины и высоты, см. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FVector HalfSize = FVector(60, 25, 55);
    /** От точки актора вниз до земли, см. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float FootOffset = 0;
    /** Быстрее этого сойти нельзя, см/с. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float DismountSpeed = 150;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon", meta=(ShowOnlyInnerProperties)) FObolonMountSetup Saddle;

    // ---------------------------------------------------------------- Седок
    FObolonMountSetup GetSetup() const;
    /** Сажать на сокет скелетной модели вместо самого компонента. */
    void SeatOn(USceneComponent* Model, FName Socket) { Carrier = Model; CarrierSocket = Socket; }
    EObolonMountFail CheckMount(const AObolonCharacter* Who) const;
    EObolonMountFail CheckDismount() const;
    /** Занимает место в начале посадки. false, если его уже заняли. */
    bool Reserve(AObolonCharacter* Who);
    void Release(AObolonCharacter* Who);
    UFUNCTION(BlueprintPure, Category="Obolon") AObolonCharacter* GetRider() const { return Rider; }
    /** Подсказка пешему: «Сесть» или почему нельзя. */
    void Describe(const AActor* User, FObolonInteractionData& Data) const;
    /** Подсказка седоку: «Сойти». Пусто, пока едет слишком быстро. */
    void DescribeExit(FObolonInteractionData& Data) const;
    /** Временная фигура всадника. */
    void ShowFigure(bool bOn);
    void PoseFigure(const FObolonRiderPose& Pose) { if (Figure) Figure->Pose(Pose); }

    // ---------------------------------------------------------------- Земля
    FVector GetGround() const;
    FTransform GetGroundTransform() const;
    /** Пол под точкой At (её высота — земля): выше не больше Up, ниже не больше Down. false — пола нет или он круче 50°. */
    bool FindFloor(const FVector& At, float Up, float Down, double& Z) const;
    /** Можно ли сюда въехать. P — сантиметры, Z — высота земли. */
    EObolonMountBar CheckPlace(const FVector2D& P, double Z) const;
    /** Не для трассировок: сам транспорт и седок. */
    FCollisionQueryParams Query(const TCHAR* Name) const;
    /** Перенос вместе с седоком; P — метры на плоскости города. Встанет на пол, когда ячейка построится. */
    void MoveTo(FVector2D P, float Yaw);
    /** Ставит на пол и на свободное место. false, пока под транспортом нет земли: ехать рано. Зовите каждый кадр, после успеха ничего не стоит. */
    bool Settle();

    // ---------------------------------------------------------------- Реестр мира и сохранение
    void SetObjectId(FName Id) { ObjectId = Id; }
    FName GetObjectId() const { return ObjectId; }
    /** Транспорт сдвинулся: сообщает реестру, когда сменилась ячейка. */
    void Track(bool bAlways);
    void Save(FObolonCellObjectState& State, FObolonMountSaveState Own) const;
    void Load(const FObolonCellObjectState& State, FObolonMountSaveState& Own);

private:
    UPROPERTY(Transient) TObjectPtr<AObolonCharacter> Rider;
    UPROPERTY(Transient) TObjectPtr<UObolonRiderFigure> Figure;
    UPROPERTY(Transient) TObjectPtr<USceneComponent> Carrier;
    FName CarrierSocket, ObjectId;
    FIntPoint Cell = FIntPoint(-1, -1);
    bool bMoved = false, bSettled = false;
    double TriedAt = 0, GiveUpAt = 0;
    FTimerHandle Recheck;
    FString TakenBy(const FVector& At, double Z) const;
    void CheckClear();
};
