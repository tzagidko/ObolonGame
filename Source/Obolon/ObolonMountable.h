#pragma once
#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "ObolonInteract.h"
#include "ObolonMountable.generated.h"

class AObolonCharacter;
class UAnimMontage;
class UObolonMountSeat;
class USceneComponent;

/** Где игрок в цепочке «пешком — верхом». Меняет только UObolonMountComponent. */
UENUM(BlueprintType)
enum class EObolonMountState : uint8
{
    OnFoot,
    Mounting,    // пешее управление уже снято, персонаж движется к седлу
    Mounted,
    Dismounting, // управление транспортом снято, персонаж движется к проверенному месту
    Falling      // сброшен или транспорт исчез; управление вернётся, когда встанет на землю
};

/** Почему нельзя сесть или сойти. */
UENUM(BlueprintType)
enum class EObolonMountFail : uint8 { None, Busy, TooFar, Hidden, Occupied, Moving, Unavailable, NoRoom };

/** Вид транспорта: раскладка клавиш, значок на карте, поза всадника. */
UENUM(BlueprintType)
enum class EObolonMountKind : uint8 { Scooter, Horse, Other };

UENUM(BlueprintType)
enum class EObolonHorseGait : uint8 { Idle, Walk, Trot, Gallop };

/** Что транспорт сообщает о себе при посадке. Место, сокет и размер заполняет UObolonMountSeat. */
USTRUCT(BlueprintType)
struct OBOLON_API FObolonMountSetup
{
    GENERATED_BODY()
    /** К нему крепится персонаж. Масштаб компонента должен быть 1. */
    UPROPERTY(BlueprintReadOnly, Category="Obolon") TObjectPtr<USceneComponent> Seat;
    /** Сокет или кость седла, если Seat — скелетная модель. */
    UPROPERTY(BlueprintReadOnly, Category="Obolon") FName Socket;
    /** Половина длины и ширины транспорта, см: от них отсчитываются места высадки. */
    UPROPERTY(BlueprintReadOnly, Category="Obolon") FVector2D HalfSize = FVector2D(60, 25);
    /** Середина капсулы персонажа относительно седла, см. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon") FVector Offset = FVector(0, 0, 90);
    /** Дальше этого от седла сесть нельзя, см. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon") float Reach = 280;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon", meta=(ClampMin=0)) float MountTime = .4f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon", meta=(ClampMin=0)) float DismountTime = .35f;
    /** true — камера транспорта над плечом, false — вид из глаз персонажа. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon") bool bOwnCamera = true;
    /** Наклон взгляда, к которому камера возвращается сама. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon") float ViewPitch = -13;
    // Анимации персонажа. Играют, когда у него появится скелетная модель с Animation Blueprint.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon|Animation") TObjectPtr<UAnimMontage> MountMontage;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon|Animation") TObjectPtr<UAnimMontage> DismountMontage;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon|Animation") TObjectPtr<UAnimMontage> FallMontage;
};

/** Управление от седока за кадр. */
USTRUCT(BlueprintType)
struct OBOLON_API FObolonMountInput
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadWrite, Category="Obolon") float Throttle = 0; // -1..1
    UPROPERTY(BlueprintReadWrite, Category="Obolon") float Steer = 0;    // -1..1, вправо плюс
    UPROPERTY(BlueprintReadWrite, Category="Obolon") bool bBrake = false;
    UPROPERTY(BlueprintReadWrite, Category="Obolon") bool bBoost = false;
    /** Один кадр на каждое нажатие. */
    UPROPERTY(BlueprintReadWrite, Category="Obolon") bool bJump = false;
};

/** Поза седока: цели IK в мире и наклон корпуса. Одинаково для Animation Blueprint и временной фигуры из примитивов. */
USTRUCT(BlueprintType)
struct OBOLON_API FObolonRiderPose
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly, Category="Obolon") FVector Hips = FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") FVector HandLeft = FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") FVector HandRight = FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") FVector FootLeft = FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") FVector FootRight = FVector::ZeroVector;
    /** Поворот корпуса в мире: курс транспорта, наклон в повороте (Roll), реакция на разгон и торможение (Pitch). */
    UPROPERTY(BlueprintReadOnly, Category="Obolon") FRotator Body = FRotator::ZeroRotator;
};

UINTERFACE(meta=(CannotImplementInterfaceInBlueprint))
class UObolonMountable : public UObolonVehicle { GENERATED_BODY() };

/**
 * Всё, на что можно сесть. Место седока, проверки и сохранение — в UObolonMountSeat, посадкой управляет UObolonMountComponent
 * персонажа, а сам транспорт только едет и рассказывает о себе. Blueprint-варианты наследуют готовый класс.
 * Кнопка «взаимодействие» у него та же, что у машины и дверей: IObolonUsable + IObolonVehicle (Docs/Interaction/InteractionSystem.md).
 */
class OBOLON_API IObolonMountable : public IObolonVehicle
{
    GENERATED_BODY()
public:
    virtual UObolonMountSeat* GetSeat() const = 0;
    virtual EObolonMountKind GetKind() const = 0;
    /** Скорость вперёд, см/с; назад — меньше нуля. */
    virtual float GetMountSpeed() const = 0;
    /** В прыжке или падении: ни сесть, ни сойти. */
    virtual bool IsMountAirborne() const { return false; }
    /** Каждый кадр, пока игрок в седле. */
    virtual void DriveMount(const FObolonMountInput& Input) = 0;
    /** Мгновенная остановка: телепорт, загрузка сохранения. */
    virtual void HaltMount() = 0;
    /** Строка для экрана: скорость, аллюр. */
    virtual FText GetMountStatus() const = 0;
    virtual FObolonRiderPose GetRiderPose() const = 0;
    /** Седок занял место в начале посадки или освободил его (nullptr). */
    virtual void OnRiderChanged(AObolonCharacter* Rider) {}

    // IObolonVehicle: одинаково у всех видов, работу делает UObolonMountComponent седока.
    virtual bool CanEnterVehicle(const AObolonCharacter* Who, FText& Why) const override;
    virtual bool EnterVehicle(AObolonCharacter* Who) override;
    virtual bool CanExitVehicle(FText& Why) const override;
    virtual bool ExitVehicle() override;
    virtual bool GetExitTransform(FTransform& Out) const override;
};
