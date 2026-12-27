#pragma once
#include "CoreMinimal.h"
#include "ObolonRider.h"

/**
 * Пеший режим без мира и компонентов: куда смотрит камера относительно тела и как двигается пеший человек. Только математика, как в ObolonRider.h.
 */

/**
 * Обзор вокруг героя. Курс тела — ControlRotation.Yaw, курс камеры — он же плюс Offset, поэтому поворот нигде не применяется дважды.
 * Мышь меняет только Offset. Стоя он остаётся, в движении и с прицелом переходит в курс тела: тело доворачивается, а взгляд в мире на месте.
 */
struct OBOLON_API FObolonLook
{
    /** Камера минус тело, градусы, -180..180. */
    float Offset = 0;
    /** К какому Offset тело доворачивается: 0 — лицом по взгляду, на ходу — лицом по ходу. */
    float Goal = 0;

    void Reset() { *this = FObolonLook(); }
    /** Камера обходит героя, курс тела не меняется. */
    void Orbit(float Degrees);
    /** Камера возвращается за спину, тело стоит: только после падения. FullTime — секунд на разворот от лица, меньший угол быстрее. */
    void Return(float Dt, float FullTime);
    /** Прицел и огонь: тело быстро доворачивается к взгляду. Возвращает, на сколько градусов повернуть курс тела в этом кадре. */
    float Align(float Dt, float Rate, float MaxSpeed);
    /** Движение: то же, но с плавным разгоном и торможением поворота. */
    float Follow(float Dt, float Rate, float MaxSpeed);
    /** Движения нет: ракурс остаётся, начатый поворот тела мягко гаснет. */
    float Settle(float Dt);
    bool IsReturning() const { return bBack; }
    /** Сколько телу осталось повернуть, градусов. На развороте почти кругом сторона не меняется, поэтому бывает и чуть больше 180. */
    float GetLeft() const;

private:
    float Take(float Turn);
    bool bBack = false;
    float From = 0, Clock = 0, Time = 0;
    float Speed = 0, Side = 0; // скорость поворота тела, градусов в секунду; сторона разворота
};

/** Плавная величина: догоняет цель без рывка в начале и без перелёта, одинаково при любой частоте кадров. */
struct OBOLON_API FObolonEase
{
    float At = 0, Speed = 0;
    void Set(float To) { At = To; Speed = 0; }
    float Step(float To, float Dt, float Rate);
};

/**
 * Пеший человек. Циклы ходьбы, бега, спринта, шага назад и шага в приседе заданы ключевыми позами (ObolonWalk.cpp), между ними — гладкие кривые;
 * нужная смесь выбирается по настоящей скорости. Стопа, коснувшаяся земли, стоит в мире неподвижно, пока её не поднимут; фаза растёт от пройденного
 * пути и сверяется с тем, где опорная стопа на самом деле. Поэтому ноги не скользят, а звук шага приходит ровно в момент касания.
 */
class OBOLON_API FObolonWalk
{
public:
    struct FFrame
    {
        FVector Feet = FVector::ZeroVector;     // низ капсулы
        FVector Velocity = FVector::ZeroVector; // настоящая, см/с
        float Yaw = 0;                          // курс тела
        float Turn = 0;                         // сколько телу осталось довернуть к взгляду: таз, грудь и голова идут впереди
        float Pitch = 0;                        // наклон взгляда: за ним немного идёт голова
        float Aim = 0;                          // 1 — приклад у плеча: грудь держит цель, под ней поворачивается только таз
        float Dt = 0;
        bool bGround = true, bCrouch = false;
        float Ceiling = 1000;                   // до потолка от ступней, см: под низким пригибается сильнее
        float Low = 0;                          // встаёт после падения: 1 — на корточках
        bool bEasyArms = false;                 // в руке пистолет: руки раскачиваются с места не сразу
        bool bSlide = false;                    // подкат: сидит на правой ноге, левая вытянута по ходу
        FVector SlideWay = FVector::ForwardVector, SlideUp = FVector::UpVector; // куда скользит и наклон земли
        float SlideAhead = 1000;                // сколько свободно впереди, см: у стены нога подгибается
    };
    /** Высота и наклон пола под точкой. false — пола рядом нет. */
    using FFloor = TFunctionRef<bool(const FVector& At, double& Z, FVector& Normal)>;

    /** Следующий кадр поставит обе ноги под тело: возрождение, телепорт, сход с транспорта. */
    void Reset() { bReady = false; Planted = 0; Loud = 0; }
    /** Толчок приземления, см/с. */
    void Land(float Speed);
    FObolonRiderPose Step(const FFrame& F, FFloor Floor);
    /** Сколько раз стопа коснулась земли с прошлого вызова. */
    int32 TakeSteps() { const int32 N = Planted; Planted = 0; return N; }
    /** Длина двух шагов на этой скорости, см. */
    static float GetStride(float Speed, bool bCrouch = false);
    /** Просадка от приземления, см, не больше нуля. */
    float GetSink() const { return Sink; }
    /** Качание того, что в руках, от шага: вперёд, вправо, вверх, см. */
    const FVector& GetSway() const { return Sway; }
    /** Что делает тело сейчас: по этому же подбираются записанные клипы корпуса и рук. */
    struct FCarriage
    {
        float Phase = 0, Clock = 0;                      // ноль фазы — касание левой ноги
        float Walk = 1, Run = 0, Dash = 0, Back = 0;     // доли шага, бега, спринта и хода назад
        float Moving = 0, Low = 0, Air = 0, Shuffle = 0; // идёт; присел; в воздухе; переступает приставным шагом
        float Aloft = 0, Stretch = 0;                    // секунд в воздухе; прыжок с разбега
        int32 Lead = 0;                                  // нога, которая в прыжке впереди
        FQuat Facing = FQuat::Identity;                  // куда обращена грудь, с наклоном в вираж и на разгоне
        float Slide = 0;                                 // подкат
        double Strides = 0;                              // сколько двойных шагов пройдено всего: по ним чередуются клипы бега
        float Open[2] = {0, 0}, Swing[2] = {0, 0}, Bend[2] = {0, 0}; // живость рук: шире в сторону, дальше вперёд, сильнее согнут локоть, градусов
    };
    const FCarriage& GetCarriage() const { return Carriage; }
    bool IsFootDown(int32 S) const { return !Legs[S].bUp; }
    const FVector& GetFoot(int32 S) const { return Legs[S].At; }

private:
    struct FLeg
    {
        FVector At = FVector::ZeroVector;    // где стопа сейчас
        FVector From = FVector::ZeroVector, To = FVector::ZeroVector;
        FVector Normal = FVector::UpVector, ToNormal = FVector::UpVector;
        float Yaw = 0, FromYaw = 0, ToYaw = 0, Pitch = 0, FromPitch = 0;
        float U = 0;                         // доля переноса
        float Settle = 0;                    // остаток высоты после касания
        bool bUp = false, bHush = false;     // поднята; встанет без звука
    };
    void Lift(FLeg& L) const;
    void Touch(FLeg& L, FFloor Floor, const FFrame& F);
    /** Пол под точкой. Ahead — насколько он там выше ступней: на склоне и лестнице шаг ложится выше или ниже тела. */
    FVector Ground(const FVector& At, const FFrame& F, FFloor Floor, FVector* Normal = nullptr, float Ahead = 0) const;
    /** Место стопы в стойке. */
    FVector Home(int32 S, const FFrame& F) const;
    void Begin(const FFrame& F, FFloor Floor);

    FLeg Legs[2];
    FVector LastFeet = FVector::ZeroVector, LastWay = FVector::ForwardVector, Course = FVector::ZeroVector, LastVelocity = FVector::ZeroVector, Sway = FVector::ZeroVector;
    FObolonEase Go, Crouch, Duck, Hip, Chest, Gaze, LeanX, LeanY, BankX, BankY, Weight, Back, Dodge, Kneel, Slid;
    FCarriage Carriage;
    float ArmPhase = 0, ArmLag = 0, ArmMove = 0; // шаг начинается с нужной ноги, и фаза прыгает; руки её догоняют
    double Strides = 0;
    float Phase = 0, Pace = 0, Air = 0, Drop = 0, Height = 0, Climb = 0, Restless = 0, SwayZ = 0;
    float Breath = 0, Effort = 0, Clock = 0, Shift = 0, ShiftAt = 0;
    float Sink = 0, SinkSpeed = 0, Loud = 0, Fell = 0;
    float Flips = 0, Still = 0;             // свежие развороты на месте; сколько уже почти стоит, с
    float Aloft = 0, Leap = 0, Stretch = 0; // секунд в воздухе; был толчок; прыжок с бега
    int32 Planted = 0, Lead = 0;
    bool bReady = false, bMoving = false, bBack = false, bDodge = false, bWasGround = true, bWasSlide = false;
};
