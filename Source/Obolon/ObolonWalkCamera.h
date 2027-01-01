#pragma once
#include "CoreMinimal.h"
#include "CollisionQueryParams.h"
#include "GameFramework/SpringArmComponent.h"
#include "ObolonWalk.h"
#include "ObolonWalkCamera.generated.h"

class AObolonCharacter;

/**
 * Камера пешего режима: по центру за спиной, с прицелом — над правым плечом. Единственное место, где настраивается её вид.
 *
 * Направление даёт AObolonCharacter::GetViewRotation(), место компонент считает сам в конце кадра, после движения персонажа:
 * от капсулы вверх, вбок к плечу и назад, каждый отрезок — с проверкой препятствий. Встроенная проверка USpringArmComponent выключена:
 * она ведёт только один луч назад и пропустила бы стену у плеча и потолок.
 */
UCLASS(ClassGroup=(Obolon), meta=(BlueprintSpawnableComponent))
class OBOLON_API UObolonWalkArm : public USpringArmComponent
{
    GENERATED_BODY()
public:
    UObolonWalkArm();

    // ---- Обычный вид. Высоты — от ступней, см. Опора выше головы, поэтому герой не закрывает прицел.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon|Camera", meta=(ClampMin=100)) float Distance = 400;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon|Camera") float Height = 195;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon|Camera") float CrouchHeight = 142;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon|Camera") float SideOffset = 0;

    // ---- С прицелом
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon|Camera", meta=(ClampMin=60)) float AimDistance = 170;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon|Camera") float AimHeight = 162;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon|Camera") float AimCrouchHeight = 122;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon|Camera") float AimSideOffset = 48;

    // ---- Обзор и переходы
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon|Camera", meta=(ClampMin=-89, ClampMax=0)) float MinPitch = -75;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon|Camera", meta=(ClampMin=0, ClampMax=89)) float MaxPitch = 68;
    /** Герой встаёт после падения: за сколько секунд камера обходит его за спину, если смотрела в лицо. Меньший угол — быстрее. Пешком не нужно: там доворачивается герой. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon|Camera", meta=(ClampMin=0.05)) float ReturnTime = 1.f;
    /** Скорость перехода к плечу и обратно, 1/с: сглаживает AimTime оружия. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon|Camera", meta=(ClampMin=1)) float BlendSpeed = 14;
    /** Насколько плавно камера идёт по ступеням и в присед, 1/с. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon|Camera", meta=(ClampMin=1)) float StepSpeed = 12;

    /** Отставание от бегущего героя вдоль взгляда: вперёд он чуть уходит от камеры, вбок не смещается. Скорость, с которой камера его догоняет, 1/с, и предел, см. С прицелом его нет. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon|Camera", meta=(ClampMin=1)) float LagSpeed = 8;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon|Camera", meta=(ClampMin=0)) float LagDistance = 65;

    // ---- Препятствия. Радиус и канал — ProbeSize и ProbeChannel самого USpringArmComponent.
    /** Как быстро камера отходит, когда место освободилось, 1/с. Приближается она сразу. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon|Camera", meta=(ClampMin=1)) float RecoverSpeed = 6;
    /** На сколько секунд вперёд камера смотрит, не упрётся ли она: под арку и к стене она подъезжает заранее, а не рывком. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon|Camera", meta=(ClampMin=0, ClampMax=1)) float Foresee = .35f;
    /** Столб или ствол тоньше этого, см, камеру не притягивает: он перекрывает только середину кадра. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon|Camera", meta=(ClampMin=0)) float ThinObstacle = 56;

    /** Камера над другим плечом: правым или левым. Переход плавный. */
    void SwitchShoulder() { Shoulder = -Shoulder; }
    /** 1 — правое, -1 — левое. */
    float GetShoulder() const { return Shoulder; }
    /** Следующий кадр ставит камеру на место без перехода: возрождение, телепорт, сход с транспорта. */
    void Snap() { bSnap = true; }
    /** То же прямо сейчас, не дожидаясь конца кадра: до того, как этот вид покажут. */
    void Place();
    /** Героя сейчас переставят рядом (тело улеглось, капсула — на свободное место): камера доедет плавно, а не прыгнет. Зовите до перестановки. */
    void Slide() { bSlide = true; }
    /** Точка у головы или плеча, через которую проходит луч центра экрана. Между ней и камерой препятствий нет. */
    FVector GetPivot(const FRotator& Look) const;
    /** Где была бы камера при таком взгляде. */
    FVector GetEye(const FRotator& Look) const { return GetPivot(Look) - Look.Vector() * Back; }
    /** 0 — за спиной, 1 — над плечом. */
    float GetAimPart() const { return Aim; }
    /** Смещение к плечу и расстояние назад сейчас, см. */
    float GetSide() const { return Aside; }
    float GetBack() const { return Back; }

    /** Осмотр оружия: та же камера огибает голову сбоку и встаёт у глаз героя. Seconds — за сколько туда или обратно. Прервали на полпути — возвращается тем же путём. */
    void Inspect(bool bOn, float Seconds) { bPeeks = bOn; PeekTime = FMath::Max(.05f, Seconds); }
    /** 0 — обычный вид, 1 — у глаз. */
    float GetPeek() const { return Peek.At; }
    /** Камера ещё у головы или на пути к ней и обратно. */
    bool IsPeeking() const { return bPeeks || Peek.At > 0; }

    virtual void TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn) override;

private:
    void Update(float Dt);
    /** Себя и транспорт, с которого сходит, камера не замечает. */
    FCollisionQueryParams Query() const;
    /** Сколько свободно от From к To. Существо, которое уже накрыло саму точку From, преградой не считается. bBeasts — false: лошадей и людей не замечает и дописывает их в Q. */
    float Reach(const FVector& From, const FVector& To, ECollisionChannel Channel, FCollisionQueryParams& Q, bool bBeasts = true, float Extra = 0) const;
    /** Назад от опоры: стены останавливают всегда, прочие твёрдые предметы — если закрывают кадр. */
    float Retreat(const FVector& From, const FRotator& Look, float Want, bool bBeasts) const;
    /** На сколько отойти вбок, чтобы вокруг точки было WallGap до стен. Для лежащего: его тело стены не держит капсула. */
    FVector OffWall(const FVector& From, float Higher) const;
    static constexpr float WallGap = 26; // чуть больше шара, которым UObolonMountComponent::SeesFrom ищет свободную сторону
    /** Укорачивает сразу, удлиняет плавно. Soon — сколько понадобится скоро, Haste — как быстро к этому готовиться, 1/с. */
    float Ease(FObolonEase& Cut, float Want, float Free, float Dt, bool bNow, float Soon = 0, float Haste = 11) const;

    float Shoulder = 1; // выбранное плечо
    float Aim = 0, Shut = 0;
    /** Где камера сейчас: у какого плеча, насколько опущена к присевшему, на сколько укорочены отрезки пути к ней. Всё — пружины: скорость камеры рывком не меняется. */
    FObolonEase Hand{1, 0}, Low, UpCut, SideCut, BackCut;
    /** Высота ступней, за которой идёт камера, и её скорость. Floor — настоящая в прошлом кадре, Climb — как быстро герой поднимается по ступеням и склону. */
    float Level = 0, LevelSpeed = 0, Floor = 0, Climb = 0;
    float Follow = 14; // насколько жёстко камера держится за эту высоту, 1/с: после тяжёлого приземления мягче
    /** Самое тесное из того, что камера увидела впереди, ещё сколько секунд его ждать и насколько она к нему уже готова, см. */
    float Worst = 0, WorstFor = 0, Fears = 0;
    float Crest = 0;      // высота опоры над этой высотой ступней в прошлом кадре
    bool bStoops = false; // камера ещё за низкой балкой, под которой прошёл герой: опора не поднимается
    bool bFlew = false;
    float Up = 105, Aside = 0, Back = 400; // от середины капсулы вверх, к плечу, назад
    /** Лошадь вплотную сзади: опора поднимается, и камера смотрит поверх неё, а не упирается герою в затылок. */
    FObolonEase Over;
    FVector LastAt = FVector::ZeroVector, Drift = FVector::ZeroVector; // откуда герой переставлен: остаток пути камеры
    FVector Trail = FVector::ZeroVector; // отставание от героя на бегу, только вдоль взгляда
    bool bSnap = true, bSlide = false;
    /** Путь к глазам 0–1 и с какой стороны он огибает голову: 1 — справа, -1 — слева. */
    void PeekAt(float Dt);
    FObolonEase Peek;
    float PeekTime = .4f, PeekSide = 1;
    bool bPeeks = false;
};
