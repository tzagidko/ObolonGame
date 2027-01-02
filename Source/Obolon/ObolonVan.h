#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "ObolonMountable.h"
#include "ObolonStash.h"
#include "ObolonVan.generated.h"

class UBoxComponent;
class UCameraComponent;
class UMaterialInstanceDynamic;
class UDecalComponent;
class UObolonMountArm;
class UObolonVanCare;
class UObolonVanMovementComponent;
class UObolonVanSound;
class UPointLightComponent;
class UPoseableMeshComponent;
class USpotLightComponent;

/** Вмятина или царапина на кузове: место и наружу — в осях машины. */
USTRUCT()
struct OBOLON_API FObolonVanDent
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) FVector At = FVector::ZeroVector;
    UPROPERTY(SaveGame) FVector Out = FVector::ForwardVector;
    /** Картинка листа T_VanMarks: 0–3 царапины, 4–7 вмятины; размер, см; поворот, градусов. */
    UPROPERTY(SaveGame) int32 Cell = 0;
    UPROPERTY(SaveGame) float Size = 40;
    UPROPERTY(SaveGame) float Turn = 0;
};

/** Что хранит сохранение о «Буханке», кроме места. Без записи — целая, в баке десять литров, багажник пуст. */
USTRUCT(BlueprintType)
struct OBOLON_API FObolonVanState
{
    GENERATED_BODY()
    /** Вид из салона выбран клавишей C. */
    UPROPERTY(SaveGame) bool bCabView = false;
    /** Литры в баке. */
    UPROPERTY(SaveGame) float Fuel = 10;
    /** Мотор и кузов, 0–100 %. */
    UPROPERTY(SaveGame) float Engine = 100;
    UPROPERTY(SaveGame) float Body = 100;
    /** Разбитые фары: левая, правая. */
    UPROPERTY(SaveGame) bool bLeftOut = false;
    UPROPERTY(SaveGame) bool bRightOut = false;
    UPROPERTY(SaveGame) TArray<FObolonVanDent> Dents;
    /** Багажник: едет вместе с машиной. */
    UPROPERTY(SaveGame) FObolonStashState Trunk;
};

/**
 * «Буханка» героя: одна на весь город. Едет UObolonVanMovementComponent, поза водителя и посадка — ObolonDriver, место — UObolonMountSeat.
 * Двери, колёса, руль и дворники — кости модели, их поворачивает Turn(). Числа — UObolonVanSettings. Описание: Docs/Mounts/Van.md.
 */
UCLASS()
class OBOLON_API AObolonVan : public APawn, public IObolonUsable, public IObolonMountable, public IObolonPanelSource
{
    GENERATED_BODY()
public:
    AObolonVan();

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UObolonVanMovementComponent> Movement;
    /** Всё видимое: наклон земли и качание на рессорах. Начало на земле. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<USceneComponent> Model;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UPoseableMeshComponent> Body;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UObolonMountSeat> Seat;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UObolonMountArm> Arm;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UCameraComponent> Camera;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UCameraComponent> CabCamera;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UObolonVanSound> Sound;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UObolonVanCare> Care;

    /** Под этим именем машину знают сохранение и подсказка. */
    static const FName CarId;

    enum EDoor { CabLeft, CabRight, Saloon, BarnLeft, BarnRight, Doors };
    /** Насколько распахнуты, градусов. */
    static constexpr float DoorAngle[Doors] = {62, 62, 72, 86, 86};

    virtual void Tick(float Dt) override;
    virtual float TakeDamage(float Damage, const struct FDamageEvent& Event, AController* By, AActor* With) override;

    // ---------------------------------------------------------------- Мотор, бензин, поломки
    bool IsRunning() const { return bMotor; }
    /** Бензин есть и мотор не разбит. */
    bool CanRun() const { return State.Fuel > 0 && State.Engine > 0; }
    /** Доля тяги: 1, 0,8 или 0,5. */
    float GetPull() const { return State.Engine >= 60 ? 1 : State.Engine >= 30 ? .8f : .5f; }
    /** Удар на такой скорости: сколько он снимет с кузова и мотора, %. */
    static FVector2D LossOf(float Kmh);
    void Wound(float Body, float Engine, const FVector& At);
    /** Сколько такой вещи у героя и в багажнике. */
    int32 CountPart(FName Item) const;
    /** Почему нельзя заправить или починить; пусто — можно. */
    FText WhyNotFuel() const;
    FText WhyNotMend(bool bBody) const;
    /** Льёт канистру в бак: сначала из рук героя, потом из багажника. Пустая остаётся у него. */
    bool Refuel(AObolonCharacter* Who);
    bool Mend(bool bBody);
    virtual float GetFuelShare() const override;
    virtual void Honk(bool bOn) override;

    // ---------------------------------------------------------------- Багажник
    virtual void FillPage(FObolonPanelPage& Page) const override;
    virtual bool Pick(int32 Column, FName Row, bool bAll, AActor* User) override;
    virtual void PanelClosed() override;
    /** Что видно на полу: 0 — пусто, 1 — немного, 2 — полно. */
    int32 GetCargoLook() const;

    // ---------------------------------------------------------------- Кнопка «взаимодействие»
    virtual void OnUsed_Implementation(AActor* User) override;
    virtual void GetInteractionData(const AActor* User, FObolonInteractionData& Data) const override;
    virtual void FillCard(const AActor* User, FObolonCard& Card) const override;
    virtual void GetHighlightParts(TArray<UMeshComponent*>& Parts) const override {} // пять метров сплошной подсветки мешают смотреть
    virtual void PickAction(AActor* User, FName Id) override;
    virtual bool BeginInteraction(AActor* User) override;
    virtual void CancelInteraction(AActor* User, EObolonInteractionCancel Why) override;
    virtual bool WantsFacing(const AActor* User, FName Action) const override { return Action == TEXT("Push"); } // к двери, баку и колесу подходит и поворачивается сам
    /** Подходит к ближней двери и садится. */
    virtual bool EnterVehicle(AObolonCharacter* Who) override;

    // ---------------------------------------------------------------- Транспорт
    virtual UObolonMountSeat* GetSeat() const override { return Seat; }
    virtual EObolonMountKind GetKind() const override { return EObolonMountKind::Car; }
    virtual float GetMountSpeed() const override;
    virtual void DriveMount(const FObolonMountInput& In) override;
    virtual void HaltMount() override;
    virtual FText GetMountStatus() const override;
    virtual FObolonRiderPose GetRiderPose() const override;
    virtual float GetGripRadius() const override { return 1.7f; }
    virtual void OnRiderChanged(AObolonCharacter* Rider) override;
    virtual bool IsStaged() const override { return true; }
    virtual void Board(FObolonRiderPose& P, const FObolonRiderPose& Beside, bool bOut, float Clock) const override;
    virtual float GetStageYaw() const override { return bRight ? -38.f : 38.f; }
    virtual void FindExits(TArray<FVector>& Out) const override;
    virtual float Leave(const FVector& Feet) override;
    virtual bool LimitView(FRotator& Turn, float& Rest) const override;
    virtual void SwitchView() override;

    // ---------------------------------------------------------------- Для города, карты и проверок
    /** P — метры на плоскости города, NearZ — с какой из дорог друг над другом. */
    void SetAt(FVector2D P, float Yaw, double NearZ = 1e9);
    FVector2D GetXY() const { return FVector2D(GetActorLocation()) / 100; }
    float GetYaw() const { return float(GetActorRotation().Yaw); }
    double GetLevel() const { return GetActorLocation().Z; }
    /** м/с, назад — меньше нуля. */
    float GetSpeed() const { return GetMountSpeed() / 100; }
    float GetKmh() const { return GetMountSpeed() * .036f; }
    /** Сила фар по времени суток; горят, пока за рулём кто-то есть. */
    void SetHeadlamps(float Power);
    bool IsLit() const { return bLit; }
    float GetDoor(EDoor I) const { return Door[I]; }
    bool IsCabView() const { return State.bCabView; }
    /** Камера сейчас в салоне. */
    bool IsInside() const;
    const FObolonVanState& GetState() const { return State; }
    void SetState(const FObolonVanState& To);
    /** Ставит на ближайшую дорогу. false — дороги рядом нет. */
    bool PushOut();
    /** Ближайшее место на дороге, где машина встанет вдоль неё: метры и курс. */
    bool FindRoad(FVector2D& At, float& Yaw) const;
    /** Идёт к двери. */
    bool IsAwaited() const { return Comer.IsValid(); }
    /** Кость модели в мире, на проверку рук и ног. */
    FTransform GetBone(FName Name) const;

protected:
    virtual void BeginPlay() override;

private:
    /** На что герой смотрит: дверь, крышка бака, корма. */
    enum class EPart : uint8 { Ride, Cap, Trunk };
    EPart Aimed(const AActor* User) const;
    /** Ключ, стартер, расход, сбои и звук. */
    void Engine(float Dt);
    void StartMotor(bool bQuiet = false);
    void StopMotor(bool bStalled);
    bool TakePart(FName Item, int32 Count = 1);
    /** Царапина или вмятина там, где ударили. */
    void Mark(const FVector& At, const FVector& Outward, bool bDeep);
    void ShowMarks();
    void ShowCargo();
    FObolonStashWindow Window() const;
    void Hit(float Kmh, const FVector& Normal, const FVector& At, AActor* Other);
    void Knock(AActor* Who, const FVector& Way);
    void Place(float Dt);
    void Turn(FName Bone, const FQuat& By, const FVector& Move = FVector(0));
    void Light(float Dt);
    void View(float Dt);
    /** Ведёт героя к двери. */
    void Await(float Dt);
    void StopAwait(bool bBack);
    /** Место у двери в мире и есть ли там куда встать и куда открыть дверь. */
    FTransform DoorSpot(bool bFar) const;
    bool DoorFree(bool bFar, const AActor* But) const;
    /** Оружие и рюкзак: с плеч на пассажирское место и обратно. */
    void Stow(AObolonCharacter* Who) const;
    /** Секунда посадки, как её считает ObolonDriver; меньше нуля — никто не садится и не выходит. */
    float GetBoarding() const;

    UPROPERTY() TArray<TObjectPtr<UBoxComponent>> Hull;
    UPROPERTY() TObjectPtr<USpotLightComponent> Headlamps;
    UPROPERTY() TObjectPtr<UPointLightComponent> CabLamp;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Enamel;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Glass;
    TMap<FName, TPair<int32, FTransform>> Bones; // номер и место в покое
    FObolonVanState State;
    FObolonMountInput Input;
    TWeakObjectPtr<AObolonCharacter> Comer, Last;
    double ComeUntil = 0;
    /** Через правую дверь; во сколько раз быстрее обычного. */
    bool bRight = false, bAfoot = false;
    float Haste = 1;
    float Door[Doors] = {}, Spin = 0, Wipe = 0, Wet = 0, Lamps = 0, Shaking = 0, Glare = -1, Look = 0, Back = 0, Kick = 0;
    FVector2D KickWay = FVector2D::ZeroVector;
    FVector CabRest = FVector::ZeroVector;
    bool bLit = false, bInside = false;
    /** Кузов для пуль и наклеек: та же модель неподвижной сеткой, её не видно. */
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Shell;
    UPROPERTY(Transient) TArray<TObjectPtr<UDecalComponent>> Marks;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Cargo;
    int32 CargoLook = -1;
    bool bMotor = false, bKey = false, bTried = false, bRevved = false, bWarned = false, bSkids = false;
    /** Сколько работает, сколько крутит стартер; до следующего сбоя, скрипа и шума; сколько ещё дымит. */
    float Ran = 0, Cranks = 0, NextMiss = 3, NextStall = 12, NextCreak = 0, NextNoise = 0, Smoking = 0, SmokeDebt = 0, GearAgo = 0;
    float Heard[Doors] = {}, Loose = 0, LooseRate = 0;
    double HornAt = -9, HitAt = -9;
};
