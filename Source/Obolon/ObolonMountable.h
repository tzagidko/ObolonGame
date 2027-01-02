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
enum class EObolonMountKind : uint8 { Scooter, Horse, Other, Car };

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
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon", meta=(ClampMin=0)) float MountTime = .55f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon", meta=(ClampMin=0)) float DismountTime = .5f;
    /** true — камера транспорта над плечом, false — остаётся пешая камера персонажа. */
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

/**
 * Пальцы одной кисти, каждый сам по себе: градусы от исходной позы модели, как в Guide_RU к ней. Сгиб трёх суставов — к ладони, Aside — в сторону большого пальца,
 * Roll — вокруг самого пальца (только большой). Левая и правая считаются одинаково: зеркальность учитывает скелет.
 */
struct OBOLON_API FObolonFingers
{
    enum EPart { Base, Middle, Tip, Aside, Roll, Parts };
    float By[5][Parts] = {}; // большой, указательный, средний, безымянный, мизинец
    /** 0 — пальцы сжаты одним числом Grip, 1 — стоят ровно так, как здесь. */
    float Weight = 0;
    bool bSwift = false; // смыкаются сразу, без волны
    static FObolonFingers Mix(const FObolonFingers& A, const FObolonFingers& B, float Part);
};

/** Поза человека, в седле и пешком: цели IK в мире и наклон корпуса. Одинаково для Animation Blueprint и временной фигуры из примитивов. */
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
    UPROPERTY(BlueprintReadOnly, Category="Obolon") FRotator Head = FRotator::ZeroRotator;
    /** Кисти: X — от запястья к костяшкам, Z — к большому пальцу. Hand* выше — середина того, что в кулаке. */
    UPROPERTY(BlueprintReadOnly, Category="Obolon") FRotator HandTurnLeft = FRotator::ZeroRotator;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") FRotator HandTurnRight = FRotator::ZeroRotator;
    /** Ступни: X — к носку, Z — вверх от подошвы. Foot* выше — опора под подушечкой ступни. */
    UPROPERTY(BlueprintReadOnly, Category="Obolon") FRotator FootTurnLeft = FRotator::ZeroRotator;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") FRotator FootTurnRight = FRotator::ZeroRotator;
    /** Изгиб спины вперёд, градусов: сверх наклона Body, который относится к середине спины. */
    UPROPERTY(BlueprintReadOnly, Category="Obolon") float Curl = 0;
    /** На сколько градусов таз развёрнут относительно груди (Body): шаг вбок, поворот на месте. */
    UPROPERTY(BlueprintReadOnly, Category="Obolon") float Twist = 0;
    /** Перекос таза, градусов: плюс — правое бедро ниже. Грудь остаётся ровной. */
    UPROPERTY(BlueprintReadOnly, Category="Obolon") float Tilt = 0;
    /** Насколько пальцы ног отогнуты вверх от ступни, градусов: пятка поднята, пальцы ещё на земле. */
    UPROPERTY(BlueprintReadOnly, Category="Obolon") float ToeLeft = 0;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") float ToeRight = 0;
    /** Пальцы: 0 — раскрыты, 1 — кулак. */
    UPROPERTY(BlueprintReadOnly, Category="Obolon") float Grip = 0;
    /** Кулак одной руки, если он не такой, как у другой. Меньше нуля — как Grip. */
    UPROPERTY(BlueprintReadOnly, Category="Obolon") float GripLeft = -1;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") float GripRight = -1;
    /** Щепоть левой: 1 — большой палец у указательного, между ними держат мелкое. */
    UPROPERTY(BlueprintReadOnly, Category="Obolon") float Pinch = 0;
    /** 1 — запястье гнётся не дальше живого: лишний наклон предмета кисть добирает хватом. */
    UPROPERTY(BlueprintReadOnly, Category="Obolon") float Wrist = 0;
    /** 1 — правая держит предмет свободно: кисть продолжает предплечье, а предмет стоит в ней, как просит HandTurnRight. */
    UPROPERTY(BlueprintReadOnly, Category="Obolon") float Loose = 0;
    /** Указательный палец правой: 0 — как остальные, 1 — вытянут вдоль рамы. */
    UPROPERTY(BlueprintReadOnly, Category="Obolon") float Index = 0;
    /** Насколько колени и локти смотрят в стороны. */
    UPROPERTY(BlueprintReadOnly, Category="Obolon") float Knees = .15f;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") float Elbows = .5f;
    /** На скольких последних сантиметрах нога подходит к прямому колену плавно. 0 — опора точно там, где сказано. */
    UPROPERTY(BlueprintReadOnly, Category="Obolon") float Supple = 0;
    /** Куда смотрит колено, если не по тазу: направление в мире, длина — насколько ему верить, 0–1. */
    UPROPERTY(BlueprintReadOnly, Category="Obolon") FVector KneeLeft = FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") FVector KneeRight = FVector::ZeroVector;
    /** То же про локоть, если он смотрит не вниз от груди. */
    UPROPERTY(BlueprintReadOnly, Category="Obolon") FVector ElbowLeft = FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") FVector ElbowRight = FVector::ZeroVector;
    /** Локоть висит: 0 — от груди, 1 — по отвесу. */
    UPROPERTY(BlueprintReadOnly, Category="Obolon") float Plumb = 0;
    UPROPERTY(BlueprintReadOnly, Category="Obolon") float Blink = 0;
    /** Пальцы по месту, левая и правая: что в кулаке, знает тот, кто дал позу. Понимает только модель героя, остальные сжимают кулак по Grip. */
    FObolonFingers Fingers[2];

    // 0 — левая сторона, 1 — правая.
    FVector& Hand(int32 S) { return S ? HandRight : HandLeft; }
    FVector& Foot(int32 S) { return S ? FootRight : FootLeft; }
    FRotator& HandTurn(int32 S) { return S ? HandTurnRight : HandTurnLeft; }
    FRotator& FootTurn(int32 S) { return S ? FootTurnRight : FootTurnLeft; }
    float& Toe(int32 S) { return S ? ToeRight : ToeLeft; }
    float Toe(int32 S) const { return S ? ToeRight : ToeLeft; }
    const FVector& Hand(int32 S) const { return S ? HandRight : HandLeft; }
    const FVector& Foot(int32 S) const { return S ? FootRight : FootLeft; }
    const FRotator& HandTurn(int32 S) const { return S ? HandTurnRight : HandTurnLeft; }
    const FRotator& FootTurn(int32 S) const { return S ? FootTurnRight : FootTurnLeft; }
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
    /** Лежит после падения: сесть нельзя, пока не встанет. */
    virtual bool IsMountDown() const { return false; }
    /** Каждый кадр, пока игрок в седле. */
    virtual void DriveMount(const FObolonMountInput& Input) = 0;
    /** Мгновенная остановка: телепорт, загрузка сохранения. */
    virtual void HaltMount() = 0;
    /** Строка для экрана: скорость, аллюр. */
    virtual FText GetMountStatus() const = 0;
    virtual FObolonRiderPose GetRiderPose() const = 0;
    /** Толщина того, что у седока в кулаках, радиус в сантиметрах: поводья, ручки, руль. */
    virtual float GetGripRadius() const { return 1.6f; }
    /** Седок занял место в начале посадки или освободил его (nullptr). */
    virtual void OnRiderChanged(AObolonCharacter* Rider) {}

    // Посадка через дверь: позу в каждый миг даёт сам транспорт, камера всё время снаружи.
    virtual bool IsStaged() const { return false; }
    /** Поза на секунде Clock посадки или высадки. Beside — как стоит рядом, P — за рулём; сюда же итог. */
    virtual void Board(FObolonRiderPose& P, const FObolonRiderPose& Beside, bool bOut, float Clock) const {}
    /** Насколько камера во время посадки отвёрнута от курса транспорта, градусов. */
    virtual float GetStageYaw() const { return 0; }
    /** Места у дверей, свои прежде общих: ступни, в мире. */
    virtual void FindExits(TArray<FVector>& Out) const {}
    /** Сейчас выйдет сюда. Возвращает, сколько это займёт; меньше нуля — как обычно. */
    virtual float Leave(const FVector& Feet) { return -1; }
    /** Пределы взгляда седока. Turn — от курса транспорта; Rest — наклон, к которому взгляд возвращается. false — пределов нет. */
    virtual bool LimitView(FRotator& Turn, float& Rest) const { return false; }
    /** Клавиша C: другая камера. */
    virtual void SwitchView() {}
    /** Гудок нажат или отпущен. */
    virtual void Honk(bool bOn) {}
    /** Бензин, 0–1, для полоски рядом со скоростью; меньше нуля — бака нет. */
    virtual float GetFuelShare() const { return -1; }

    // IObolonVehicle: одинаково у всех видов, работу делает UObolonMountComponent седока.
    virtual bool CanEnterVehicle(const AObolonCharacter* Who, FText& Why) const override;
    virtual bool EnterVehicle(AObolonCharacter* Who) override;
    virtual bool CanExitVehicle(FText& Why) const override;
    virtual bool ExitVehicle() override;
    virtual bool GetExitTransform(FTransform& Out) const override;
};
