#pragma once
#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "ObolonInteriorTypes.h"
#include "ObolonMountable.h"
#include "ObolonRagdoll.h"
#include "ObolonWorldTypes.h"
#include "ObolonMount.generated.h"

class UMaterialInterface;
class UObolonMountComponent;
class UPoseableMeshComponent;
class USkeletalMesh;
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
    /** Износ самоката от ударов: 0 — целый, 1 — заглох. */
    UPROPERTY(SaveGame) float Wear = 0;
};

namespace ObolonFall
{
    /** Путь шара по миру для FObolonRagdoll. */
    OBOLON_API bool Sweep(const UWorld* World, const FCollisionQueryParams& Query, const FVector& From, const FVector& To, float Size, FVector& Hit, FVector& Normal);
}

/** Временные модели из стандартных примитивов: 0 — куб, 1 — цилиндр, 2 — шар. Размер в сантиметрах. */
namespace ObolonShape
{
    OBOLON_API UStaticMeshComponent* Add(AActor* Owner, USceneComponent* Parent, int32 Type, const FVector& At, const FVector& Size, uint32 RGB, const FRotator& Turn = FRotator::ZeroRotator);
}

/**
 * Тело всадника: модель со скелетом, а пока её не импортировали — примитивы. Позу спрашивает у UObolonMountComponent в конце кадра,
 * когда транспорт уже сдвинулся и поставил свои кости, поэтому от седла и руля не отстаёт.
 */
UCLASS()
class OBOLON_API UObolonRiderFigure : public USceneComponent
{
    GENERATED_BODY()
public:
    UObolonRiderFigure();
    void Build(USkeletalMesh* Model);
    void Show(const UObolonMountComponent* From);
    void Pose(const FObolonRiderPose& P);
    bool IsSkinned() const { return Body != nullptr; }
    /** Наибольший промах ладоней и подошв мимо целей в этом кадре, см. */
    float GetMiss() const { return Miss; }
    FVector GetHead() const;
    /** Дальше телом управляет физика: вылетает со скоростью Velocity, вращаясь на Spin радиан в секунду. Safe — точка, где стены точно нет. */
    bool StartFall(const FVector& Velocity, const FVector& Spin, const FVector& Safe, const AActor* Rider);
    bool IsFalling() const { return Rag.IsActive(); }
    const FObolonRiderBody& GetFall() const { return Rag; }
    /** Встаёт: дальше поза снова из UObolonMountComponent, переход занимает Seconds. */
    void EndFall(float Seconds);
    virtual void TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn) override;
private:
    bool Bind(USkeletalMesh* Model);
    void Reveal(bool bOn);
    void Tumble(float Dt);
    /** Кости модели — по Rig. */
    void Skin(const FVector& Origin);
    void Limb(int32 First, const FVector& A, const FVector& B, float Upper, float Lower, const FVector& Bend);
    void Bone(int32 Index, const FVector& A, const FVector& B, float Width);
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Parts;
    UPROPERTY(Transient) TObjectPtr<UPoseableMeshComponent> Body;
    TWeakObjectPtr<const UObolonMountComponent> Driver;
    FObolonRiderRig Rig, Before; // Before — поза, от которой идёт переход
    FObolonRiderBody Rag;
    FVector BeforeAt = FVector::ZeroVector;
    TWeakObjectPtr<const AActor> Whose;
    float Blend = 1, BlendTime = 1, Ache = 0;
    TArray<int32> Parents, Driven;  // родитель кости; её номер в Rig или INDEX_NONE
    TArray<FTransform> RestLocal, RestWhole;
    FObolonRiderPose Last;
    float Miss = 0, NextBlink = 2;
    bool bShown = true;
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
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FText MountName;
    /** false — сломан или закрыт. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon") bool bUsable = true;
    /** Половина длины, ширины и высоты, см. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FVector HalfSize = FVector(60, 25, 55);
    /** От точки актора вниз до земли, см. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float FootOffset = 0;
    /** Быстрее этого сойти нельзя, см/с. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float DismountSpeed = 150;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon", meta=(ShowOnlyInnerProperties)) FObolonMountSetup Saddle;
    /** Модель всадника. Скелет узнаётся по именам костей: pelvis, spine_01, upperarm_l… */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") TSoftObjectPtr<USkeletalMesh> RiderMesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(TEXT("/Game/Obolon/Mounts/Rider/SK_Rider.SK_Rider")));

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
    EObolonPrompt GetPrompt(FText& Name) const;
    /** Показывает тело всадника; позу даёт From. nullptr — прячет. */
    void ShowFigure(const UObolonMountComponent* From);
    UObolonRiderFigure* GetFigure() const { return Figure; }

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
};
