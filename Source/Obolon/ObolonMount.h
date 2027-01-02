#pragma once
#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "ObolonCloth.h"
#include "ObolonFace.h"
#include "ObolonInteriorTypes.h"
#include "ObolonMountable.h"
#include "ObolonRagdoll.h"
#include "ObolonWeaponInstance.h"
#include "ObolonWorldTypes.h"
#include "ObolonMount.generated.h"

class UAnimSequence;
class UMaterialInterface;
class UObolonMountComponent;
class UPoseableMeshComponent;
class USkeletalMesh;
class UStaticMesh;
class UStaticMeshComponent;
class AObolonMountStand;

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
    // Этап 4. В старых сохранениях этих полей нет: транспорт просто стоит сам по себе.
    /** Парковка самокатов и место на ней. У коновязи место — тоже ParkingSlotID. */
    UPROPERTY(SaveGame) FName ParkingStationID;
    UPROPERTY(SaveGame) FName ParkingSlotID;
    UPROPERTY(SaveGame) FName HitchingPostID;
    UPROPERTY(SaveGame) bool bParked = false;
    UPROPERTY(SaveGame) bool bTethered = false;
    UPROPERTY(SaveGame) bool bCharging = false;
    /** Процентов; меньше нуля — не записано. */
    UPROPERTY(SaveGame) float BatteryCharge = -1;
    /** Доверие лошади, 0–3, и игровые дни, когда её в последний раз гладили и кормили. В старых сохранениях — чужая лошадь. */
    UPROPERTY(SaveGame) int32 Trust = 0;
    UPROPERTY(SaveGame) int32 PatDay = -1;
    UPROPERTY(SaveGame) int32 FedDay = -1;
    /** Оружие в чехле у седла. Пусто — чехол пустой; в сохранениях до чехла поля нет. */
    UPROPERTY(SaveGame) FObolonWeaponInstance Scabbard;

    /** Стойка, к которой приставлен, и номер места. NAME_None — ни к какой. */
    FName Stand() const { return bOccupied ? NAME_None : bTethered ? HitchingPostID : bParked ? ParkingStationID : NAME_None; }
    int32 Slot() const { return ParkingSlotID.IsNone() ? INDEX_NONE : FCString::Atoi(*ParkingSlotID.ToString()); }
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

/** Корпус и руки из нескольких записанных клипов сразу: доли приводятся к единице. Клипы — на скелете этой же модели. */
struct FObolonBodyMix
{
    struct FPart { const UAnimSequence* Motion; float Time, Weight; };
    TArray<FPart, TInlineAllocator<12>> Parts;
    /** Куда в мире обращён человек из клипов: X вперёд. Наклон в вираж уже здесь. */
    FQuat Facing = FQuat::Identity;
    /** 0 — расчётная поза, 1 — корпус и руки целиком из клипов. */
    float Part = 0;
    /** Поверх клипов, градусов: рука шире в сторону, дальше вперёд, сильнее согнута в локте. */
    float Open[2] = {0, 0}, Swing[2] = {0, 0}, Bend[2] = {0, 0};
};

/** Записанное движение всего тела поверх расчётной позы. */
struct FObolonBodyClip
{
    const UAnimSequence* Motion = nullptr; // хранит тот, кто его показывает
    float Time = 0;
    /** 0 — расчётная поза, 1 — клип. */
    float Weight = 0;
    /** Начало клипа в мире. */
    FTransform At;
    /** Точки, куда приходят запястья, в мире, и насколько. */
    FVector Wrist[2] = {FVector::ZeroVector, FVector::ZeroVector};
    float Pull[2] = {0, 0};
    /** Земля под телом: кисти и локти ниже неё не уходят. */
    FPlane Floor = FPlane(FVector::ZeroVector, FVector::ZeroVector);
    /** В правой руке оружие: её пальцы остаются сжатыми. */
    bool bArmed = false;
    /** Насколько правая рука остаётся за расчётом: она ещё убирает оружие за спину. */
    float Busy = 0;
    /** Клип тает: ноги уже шагают сами, от него — таз, корпус и руки. */
    bool bSteps = false;
    /** Ступни держит земля, а не клип: на сколько каждая в стороне от своего места в нём. Ground — ниже этой высоты они не уходят. */
    bool bFeet = false;
    FVector Feet[2] = {FVector::ZeroVector, FVector::ZeroVector};
    double Ground = 0;
};

/**
 * Тело игрока: модель со скелетом, а пока её не импортировали — примитивы. Одна и та же модель пешком (фигура на AObolonCharacter)
 * и в седле (фигура на транспорте). Позу спрашивает у того, кто её показал, в конце кадра, когда персонаж и транспорт уже сдвинулись,
 * поэтому от седла, руля и земли не отстаёт. Источник позы у фигуры всегда один.
 */
UCLASS()
class OBOLON_API UObolonRiderFigure : public USceneComponent
{
    GENERATED_BODY()
public:
    UObolonRiderFigure();
    /** Поза на этот кадр. false — показывать нечего. */
    using FSource = TFunction<bool(FObolonRiderPose&)>;
    void Build(USkeletalMesh* Model);
    /** Модель игрока, если редактор её уже импортировал, иначе примитивы и одна строка в журнале. */
    void Build(const TSoftObjectPtr<USkeletalMesh>& Model);
    /**
     * Показывает фигуру сразу, в нужной позе: пересадка из пешей в седло и обратно занимает один кадр, без пропажи и двойника.
     * Who — чей источник: исчез он — исчезает и фигура. From — фигура, которая была видна до этой: переход идёт от её позы Seconds секунд.
     */
    void Show(const UObject* Who, FSource Source, const UObolonRiderFigure* From = nullptr, float Seconds = .2f);
    void Hide();
    /** Поза поставлена, видимость решена: здесь персонаж кладёт оружие в уже настоящую кисть. */
    TFunction<void(const UObolonRiderFigure&)> OnPosed;
    /** Ближе этого к голове и спине камера фигуру прячет, см; обратно — чуть дальше. */
    float HideNear = 60;
    bool bHideByBody = false;
    bool IsShown() const { return bShown; }
    /** Вид из глаз: голова со всем, что на ней надето, пропадает, её тень остаётся. */
    void SetHeadless(bool bOn);
    /** Поза, поставленная последней, в мире. */
    const FObolonRiderPose& GetPose() const { return Last; }
    /** Где в клипе таз в эту секунду: от начала клипа, в его осях (Y вперёд). */
    FVector GetClipPelvis(const UAnimSequence* Motion, float Time) const;
    /** Где была бы опора ступни S, если бы клип начинался в At. */
    FVector GetClipSole(const UAnimSequence* Motion, float Time, const FTransform& At, int32 S) const;
    /** То же место на груди, но расчётной: клип наклоняет тело после рук, и взятое с экрана место увело бы кисть вдвое. */
    FTransform ToFigured(const FTransform& Seen) const { return bTwoChests ? Seen.GetRelativeTransform(Shown) * Figured : Seen; }
    /** И обратно: посчитанное от расчётной груди — на ту, что видна. */
    FTransform ToShown(const FTransform& Plan) const { return bTwoChests ? Plan.GetRelativeTransform(Figured) * Shown : Plan; }
    /** Кулак S там, где он оказался: место — середина ладони, поворот — как FObolonRiderPose::HandTurn. */
    FTransform GetPalm(int32 S) const;
    /** Опора ступни S там, где она оказалась, и её скорость, см/с: отсюда шаг продолжается после клипа. */
    FTransform GetSole(int32 S) const;
    const FVector& GetSoleSpeed(int32 S) const { return SoleSpeed[S]; }
    /** Кончик пальца в мире: 0 — большой, 1 — указательный. */
    FVector GetTip(int32 S, int32 Finger) const { return GetPalm(S).GetLocation() + Rig.GetTip(S, Finger) - Rig.GetPalm(S).GetLocation(); }
    /** Щепоть: середина между кончиками большого и указательного, в мире. */
    FVector GetPinch(int32 S) const { return GetPalm(S).GetLocation() + (Rig.GetTip(S, 0) + Rig.GetTip(S, 1)) / 2 - Rig.GetPalm(S).GetLocation(); }
    /** Кость в мире. Оси — как у стоящего человека: X вперёд, Y вправо, Z вверх, повёрнутые вместе с костью. */
    bool FindBone(FName Name, FTransform& Out) const;
    /** Точка At, заданная на стоящем человеке (от подошв, X вперёд), там, куда её унесла кость. */
    bool FindBodyPoint(FName Bone, const FTransform& At, FTransform& Out) const;
    /** Вешает модель на кость в этой точке. Дальше она едет вместе с телом сама и пропадает вместе с ним. */
    bool Carry(USceneComponent* What, FName Bone, const FTransform& At) const;
    UPoseableMeshComponent* GetBody() const { return Body; }
    /**
     * Чужое тело: пока его не видно, поза считается восемь раз в секунду, видна одна тень — двадцать, далеко — тридцать или двадцать.
     * Часы шага у позы свои, поэтому шаг не сбивается.
     * Тело игрока так не делает никогда.
     */
    bool bThrift = false;
    /** Что едет вместе с телом между позами: оружие в руках. */
    TWeakObjectPtr<USceneComponent> Tow;
    /** Лицо видно с этого расстояния: не далеко, на экране и не затылком. */
    bool SeesFace(float Range) const;
    /** Мимика до следующего вызова; nullptr — спокойное лицо. */
    void SetFace(const FObolonFaceNow* In, bool bBlinks = true) { bFace = In != nullptr; bBlinksNow = bBlinks; if (In) Face = *In; }
    /** Сколько каналов мимики есть в модели. */
    int32 CountChannels() const { TSet<int32> Seen; for (const FLink& L : Links) Seen.Add(L.Channel); return Seen.Num(); }
    /** Модель героя: у неё 46 форм лица и свои оси пальцев. */
    bool IsHero() const { return Rig.HasHinges(); }
    /** Волосы и плащ на ветру. Есть только у героя: у чужих моделей другой материал. */
    FObolonCloth Cloth;
    /** В этом кадре поза осталась прежней. */
    bool IsResting() const { return bRests; }
    /** На экране его нет, и он не рядом. Без окна видно всех; с ключом -ObolonThrift не видно никого дальше шести метров — для проверок. */
    bool IsUnseen() const { return bUnseen; }
    /** Чужое тело дальше восьми метров: ремню и оружию за спиной хватает десяти раз в секунду, между ними они едут вместе с телом. */
    bool IsFar() const { return bThrift && Away > 800; }
    /** Поставить заново в этом же кадре, если поза изменилась. */
    void Refresh() { if (Source && !Rag.IsActive()) Update(0); }
    void Pose(const FObolonRiderPose& P, float Dt);
    /** Готовит клип, в котором тело катится по земле: заранее, чтобы не считать посреди движения. */
    void Learn(const UAnimSequence* Motion);
    /** Клип на этот кадр. Ставят до конца кадра, снимают, когда он кончился. */
    FObolonBodyClip Clip;
    /** Корпус и руки на этот кадр поверх расчётной позы. Таз и ноги остаются расчётными. */
    FObolonBodyMix Mix;
    /** Оружие на теле, которое руки обходят: отрезки в осях тела, за какой костью ходят и насколько близко к ним рука. Free — насколько руки ничем не заняты. */
    struct FBar { FVector From, To; int32 Bone = FObolonRiderRig::Spine3; float Near = 9; };
    TArray<FBar, TInlineAllocator<6>> Bars;
    float Free = 0;
    float GetSpread(int32 S) const { return Spread[S]; }
    bool IsSkinned() const { return Body != nullptr; }
    /** Наибольший промах ладоней и подошв мимо целей в этом кадре, см. */
    float GetMiss() const { return Miss; }
    /** Насколько локоть S выше своего плеча, см. Приклад у плеча, взгляд ровно — оба локтя ниже плеч. */
    float GetElbowRise(int32 S) const { return float(Rig.At[FObolonRiderRig::LowerArm + S * FObolonRiderRig::Side].Z - Rig.At[FObolonRiderRig::UpperArm + S * FObolonRiderRig::Side].Z); }
    /** Поворот кулака, который просила поза: по нему стоит оружие, даже если запястье так не гнётся. */
    FQuat GetHeldTurn(int32 S) const { return GetPalm(S).GetRotation() * Rig.Slack[S]; }
    /** Скелет расчёта: по нему движение узнаёт, где в новой позе окажутся голова и грудь. */
    const FObolonRiderRig& GetRig() const { return Rig; }
    /** Сустав FObolonRiderRig::EBone: место от начала тела, направления мировые. */
    const FVector& GetJoint(int32 Bone) const { return Rig.At[Bone]; }
    FVector GetHead() const;
    /** Дальше телом управляет физика: вылетает со скоростью Velocity, вращаясь на Spin радиан в секунду. Safe — точка, где стены точно нет. */
    bool StartFall(const FVector& Velocity, const FVector& Spin, const FVector& Safe, const AActor* Rider);
    bool IsFalling() const { return Rag.IsActive(); }
    const FObolonRiderBody& GetFall() const { return Rag; }
    /** Встаёт: дальше поза снова из источника, переход занимает Seconds. */
    void EndFall(float Seconds);
    virtual void TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn) override;
private:
    bool Bind(USkeletalMesh* Model);
    void Reveal(bool bOn);
    void Tumble(float Dt);
    /** Корпус и руки Rig — из смеси клипов. */
    void Dress();
    /**
     * Часть пути от одного поворота к другому. Между позами плеча бывает и больше половины оборота, поэтому сторона выбирается в начале перехода
     * и до конца не меняется: иначе рука посреди движения перескочила бы на другую дорогу. bFresh — переход только начался.
     */
    struct FTurnPath
    {
        FQuat Was[FObolonRiderRig::Count];
        bool bFresh = true;
        FQuat Step(int32 K, const FQuat& From, const FQuat& To, float Part)
        {
            FQuat By = To * From.Inverse();
            if ((bFresh ? By.W : By | Was[K]) < 0) By = By * -1.;
            Was[K] = By;
            return FQuat::SlerpFullPath(FQuat::Identity, By, Part) * From;
        }
    };
    FTurnPath MixPath;
    /** Отводит руки от Bars; Spread — на сколько радиан сейчас. */
    void Clear(float Dt);
    float Spread[2] = {0, 0};
    /** Насколько рука, убравшая оружие, отстоит от клипа: плечо от груди, дальше кость от кости. Отклонение просто тает, поэтому дорога у руки одна. */
    FQuat BusyOff[FObolonRiderRig::Count];
    bool bBusyFresh = true;
    /** Грудь расчёта и грудь на экране: клип наклоняет тело уже после того, как посчитаны руки. */
    FTransform Figured, Shown;
    bool bTwoChests = false;
    FVector SoleWas[2] = {FVector::ZeroVector, FVector::ZeroVector}, SoleSpeed[2] = {FVector::ZeroVector, FVector::ZeroVector};
    /** Все кости модели в клипе в эту секунду, от начала клипа. */
    using FBones = TArray<FTransform, TInlineAllocator<96>>;
    void Sample(const UAnimSequence* Motion, double Time, FBones& Whole) const;
    /** То же позой: начало клипа в At, начало компонента в Origin. Остальное в Own не меняется. */
    void Read(const UAnimSequence* Motion, double Time, const FTransform& At, const FVector& Origin, FObolonRiderRig& Own) const;
    /**
     * На сколько поднять кисть [0] и локоть [1] каждой руки, чтобы в клипе они не уходили в землю: см, каждую 1/60 с. Считается один раз на весь клип,
     * поэтому подъём начинается до касания, спадает после него и ни разу не щёлкает.
     */
    struct FLifts { TWeakObjectPtr<const UAnimSequence> Of; TArray<float> By[2][2]; } Lifts;
    /** Rig — из клипа, с его весом. */
    void Play(const FVector& Origin);
    /** Кости модели — по Rig. */
    void Skin(const FVector& Origin);
    /** Каналы лица — в модель. Closed — насколько сомкнуты веки. */
    void Mimic(float Closed);
    FObolonFaceNow Face;
    bool bFace = false, bBlinksNow = true;
    /** Какие формы модели двигает канал и насколько. У людей на канал одна форма, у героя бывает две. */
    struct FLink { int32 Channel, Morph; float Part; };
    TArray<FLink> Links;
    int32 LipsPart = INDEX_NONE, LipsPress[2] = {INDEX_NONE, INDEX_NONE};
    int32 JawBone = INDEX_NONE, EyeBone[2] = {INDEX_NONE, INDEX_NONE};
    void Limb(int32 First, const FVector& A, const FVector& B, float Upper, float Lower, const FVector& Bend);
    void Bone(int32 Index, const FVector& A, const FVector& B, float Width);
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Parts;
    UPROPERTY(Transient) TObjectPtr<UPoseableMeshComponent> Body;
    /** Двойник с головой: на экране его нет, он только отбрасывает тень. */
    UPROPERTY(Transient) TObjectPtr<UPoseableMeshComponent> Shade;
    bool bHeadless = false;
    /** Один кадр: поза, кости, видимость. */
    void Update(float Dt);
    /** Сколько секунд поза может подождать: 0 — считать каждый кадр. */
    float GetWait();
    float Owed = 0;
    double Away = 0; // до камеры, с поправкой на прицел
    FVector OwnerAt = FVector::ZeroVector, BodyAt = FVector::ZeroVector, TowAt = FVector::ZeroVector, Moved = FVector::ZeroVector;
    bool bRests = false, bUnseen = false;
    TWeakObjectPtr<const UObject> Driver;
    FSource Source;
    FObolonRiderRig Rig, Before; // Before — поза, от которой идёт переход
    FObolonRiderBody Rag;
    FVector BeforeAt = FVector::ZeroVector;
    /** Переход едет вместе с ним, а не остаётся там, где начался. */
    TWeakObjectPtr<const AActor> Anchor;
    FVector AnchorAt = FVector::ZeroVector;
    TWeakObjectPtr<const AActor> Whose;
    float Blend = 1, BlendTime = 1, Ache = 0;
    TArray<int32> Parents, Driven;  // родитель кости; её номер в Rig или INDEX_NONE
    TArray<FTransform> RestLocal, RestWhole;
    /** Исходная поза, под которую сняты клипы, — поза скелета, а не модели: у героя пальцы стоят иначе, остальные кости там же. */
    TArray<FTransform> ClipLocal;
    TArray<FQuat> ClipTurn;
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
    /** Отставание в повороте, градусов, и дрожь от удара, см. */
    float Swing = 0;
    FVector2D Jerk = FVector2D::ZeroVector;
    void Follow(AObolonCharacter* Rider);
    virtual void TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn) override;
protected:
    virtual void BeginPlay() override;
private:
    TWeakObjectPtr<AObolonCharacter> Whom;
    float Shoulder = 0, Aside = 0;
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
    /** Они же, когда транспорт на привязи: «Отвязать и оседлать», второе действие «Отвязать лошадь». */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FText TiedEnterText;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FText UntieText;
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
    /** Подсказка пешему: «Сесть» или почему нельзя. */
    void Describe(const AActor* User, FObolonInteractionData& Data) const;
    /** Подсказка седоку: «Сойти». Пусто, пока едет слишком быстро. */
    void DescribeExit(FObolonInteractionData& Data) const;
    /** Показывает тело всадника; позу даёт From, Was — фигура, видимая до этого. nullptr — прячет. */
    void ShowFigure(const UObolonMountComponent* From, const UObolonRiderFigure* Was = nullptr);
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
    // ---------------------------------------------------------------- Коновязь и парковка (ObolonStand.h)
    /** Приставлен к стойке: с места не сходит, пока не отвяжут или не сядут. */
    bool IsTied() const { return !StandId.IsNone(); }
    FName GetStand() const { return StandId; }
    int32 GetStandSlot() const { return StandSlot; }
    /** Его ведут: на место, от него или он переступает. bFar — не считая переступаний. */
    bool IsLed(bool bFar = false) const { return bLed && !(bFar && bFidget); }
    /** Путь отсюда до места To без препятствий. Кривая остаётся в компоненте, по ней поведёт TieTo. */
    bool FindWay(const FTransform& To, const AActor* Stand, const AActor* User);
    bool TieTo(const AObolonMountStand* Stand, int32 Slot, AActor* User);
    /** bBack — самокат выкатывается из фиксатора назад. */
    void Untie(bool bBack);
    /** Переступает рядом со своим местом: сдвиг в сантиметрах и градусах от него. */
    bool Fidget(const FVector2D& Shift, float Turn, float Seconds);
    /** Кадр движения к месту. false — никуда не идёт. */
    bool Lead(float Dt);
    /** Скорость, с которой ведут, см/с, и поворот, градусов в секунду: для анимации. */
    float GetLeadSpeed() const { return LeadSpeed; }

    /** Ставит на пол и на свободное место. false, пока под транспортом нет земли: ехать рано. Зовите каждый кадр, после успеха ничего не стоит. */
    bool Settle();

    // ---------------------------------------------------------------- Реестр мира и сохранение
    void SetObjectId(FName Id) { ObjectId = Id; }
    /** Запись реестра: номер и стойка, у которой транспорт стоит с начала игры. */
    void Setup(const FObolonCellObject& Object);
    FName GetObjectId() const { return ObjectId; }
    /** Изменилось то, что хранит запись: теперь она пишется в сохранение, даже если транспорт с места не сходил. */
    void Touch() { bMoved = true; Track(true); }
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

    /** Кривая Эрмита на плоскости: место, откуда и куда смотрит. */
    struct FWay { FVector2D A, B, Ta, Tb; float YawA = 0, YawB = 0, Seconds = 1; bool bAlong = true; };
    static FVector2D At(const FWay& W, double S);
    static float Heading(const FWay& W, double S);
    bool IsClear(const FWay& W, const FCollisionQueryParams& Q) const;
    void Go(const FWay& W, AActor* User, bool bSmall);
    AObolonMountStand* FindStand() const;
    /** Игрок стоял на пути: столкновение с ним вернётся, когда разойдутся. */
    void Part();
    FWay Way;
    FName StandId;
    int32 StandSlot = INDEX_NONE;
    /** Стойка из начала игры: пока транспорт не трогали, он стоит у неё. */
    FName HomeStand;
    int32 HomeSlot = 0;
    bool bLed = false, bFidget = false, bYield = false;
    float LedFor = 0, Waited = 0, LeadSpeed = 0;
    TWeakObjectPtr<AActor> Beside; // стойка, вплотную к которой стоит: в проверках не мешает
    TWeakObjectPtr<AObolonCharacter> Passer;
    FTimerHandle PartTimer;
    double TriedAt = 0, GiveUpAt = 0;
    FTimerHandle Recheck;
    FString TakenBy(const FVector& At, double Z) const;
    void CheckClear();
};
