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
        float Landing = 10;                     // через сколько секунд коснётся земли: ноги готовятся к ней заранее
        bool bRoll = false;                     // кувырок: нога в воздухе шага не продолжает, её уводит клип
        bool bGo = false;                       // игрок держит направление: после приземления побежит дальше, а не остановится
        float Halt = 10000;                     // сколько ещё проедет, отпустив направление, см; много — не останавливается
        bool bReverse = false;                  // просят обратно, а тело ещё едет вперёд
        float Melt = 0;                         // 1 — таз и корпус ещё держит тающий клип: достанет ли нога до стопы, решает он
    };
    /** Высота и наклон пола под точкой. false — пола рядом нет. */
    using FFloor = TFunctionRef<bool(const FVector& At, double& Z, FVector& Normal)>;

    /** Следующий кадр поставит обе ноги под тело: возрождение, телепорт, сход с транспорта. */
    void Reset() { bReady = false; Planted = 0; Loud = 0; }
    /** Толчок приземления, см/с. */
    void Land(float Speed);
    /** Клип отпустил тело: нога S дальше идёт оттуда, где он её оставил. Sole — опора и поворот ступни, Speed — её скорость, см/с. */
    void Adopt(int32 S, const FTransform& Sole, const FVector& Speed) { Taken[S] = {Sole, Speed}; bTaken = true; }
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
        float Long = 0;                                  // падает долго и быстро: руки ищут равновесие
        FQuat Facing = FQuat::Identity;                  // куда обращена грудь, с наклоном в вираж и на разгоне
        float Slide = 0;                                 // подкат
        double Strides = 0;                              // сколько двойных шагов пройдено всего: по ним чередуются клипы бега
        float Open[2] = {0, 0}, Swing[2] = {0, 0}, Bend[2] = {0, 0}; // живость рук: шире в сторону, дальше вперёд, сильнее согнут локоть, градусов
        float HopOpen = 0, HopSwing = 0, HopBend = 0;    // то же в прыжке и на приземлении: руки чуть приподняты для равновесия
        float Chest = 0;                                 // расчётный поворот груди в шаг, градусов: его заменяет записанный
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
        float Yaw = 0, ToYaw = 0, Pitch = 0, FromPitch = 0;
        float U = 0;                         // доля переноса
        float Settle = 0;                    // остаток высоты после касания
        FVector Was = FVector::ZeroVector, Speed = FVector::ZeroVector; // место в прошлом кадре и настоящая скорость, см/с
        FVector Flow = FVector::ZeroVector;  // скорость стопы над землёй сейчас; по высоте — та, с которой её застал новый шаг. В полёте и в подкате — относительно тела
        float Spin = 0;                      // скорость поворота ступни, градусов в секунду
        float Span = 0;                      // на сколько секунд рассчитан перенос
        FObolonEase Grips{1, 0};             // насколько пальцы держатся за землю
        float PitchWas = 0, Nods = 0;        // наклон ступни в прошлом кадре и скорость, градусов в секунду
        FObolonEase Tip;                     // насколько в начале переноса наклон ещё не тот, что в ключах
        float TipRate = 26, Raw = 0;         // Raw — насколько стопа оторвалась раньше времени, ещё ровно стоя: поднимается она тогда не сразу
        FObolonEase Tread;                   // высота, на которую шагает: ступень нашлась посреди переноса — подъём к ней без рывка
        float Kind[5] = {0, 0, 0, 0, 0};     // виды шага этого переноса: на разгоне меняются постепенно
        bool bUp = false, bHush = false;     // поднята; встанет без звука
        bool bLoose = false;                 // новый шаг начался с воздуха: веса на этой ноге нет
        bool bFresh = false;                 // только что оторвалась
        float Pin = 0;                       // тело разворачивается: стопа упирается там, где застали; как быстро идёт её перенос, 1/с
        float Rate = 0;                      // и как быстро он идёт сейчас: разгоняется за несколько кадров
        bool bLate = false;                  // её время касания прошло: опускается сразу, а не летит ещё целый шаг
        bool bBrake = false;                 // упёрлась на развороте: держит и толкает, пока не вытянется
    };
    float PhaseRate = 0, PaceSpeed = 0;
    float Slips = 0, Paces = 0;             // к чему идут Slid и Gait: трогаются с места они не рывком
    float Halts = 0;                        // отпустил направление: шаг переходит со своего такта на время
    float Turned = 0;                       // только что развернулся на бегу: столько секунд ноги идут по времени, а не по пути
    void Lift(FLeg& L) const;
    /** Новый такт или разворот торопит ногу: перенос ускоряется за два-три кадра, иначе стопа срывалась бы вниз. To — доля переноса в секунду. */
    static float Hurry(FLeg& L, float To, float Dt) { return L.Rate = FMath::Min(To, L.Rate + 80 * Dt); }
    /** Стопа в воздухе идёт к новому месту оттуда, где она сейчас, и с той же скоростью: без остановки и рывка. */
    void Redirect(FLeg& L) const;
    void Touch(FLeg& L, FFloor Floor, const FFrame& F);
    /** Пол под точкой. Ahead — насколько он там выше ступней: на склоне и лестнице шаг ложится выше или ниже тела. */
    FVector Ground(const FVector& At, const FFrame& F, FFloor Floor, FVector* Normal = nullptr, float Ahead = 0) const;
    /** Место стопы в стойке. */
    FVector Home(int32 S, const FFrame& F) const;
    void Begin(const FFrame& F, FFloor Floor);

    FLeg Legs[2];
    FVector LastFeet = FVector::ZeroVector, LastWay = FVector::ForwardVector, Course = FVector::ZeroVector, LastVelocity = FVector::ZeroVector, Sway = FVector::ZeroVector;
    FObolonEase Go, Crouch, Duck, Hip, Chest, Gaze, LeanX, LeanY, OwnX, OwnY, BankX, BankY, Weight, Back, Dodge, Kneel, Slid, Gait;
    FObolonEase HighLag;                    // насколько таз выше или ниже капсулы, когда ноги оторвались от земли: толчок и сход с края капсула проходит рывком, а тело — нет
    FCarriage Carriage;
    struct FTaken { FTransform Sole; FVector Speed = FVector::ZeroVector; } Taken[2];
    FObolonEase ArmLag, BodyLag;
    FObolonEase Drop;                       // насколько таз опущен, чтобы нога достала до опоры, см
    FQuat PalmBy[2] = {FQuat::Identity, FQuat::Identity}; // в подкате: на сколько повёрнута кисть от беговой
    bool bPalms = false;
    float ArmPhase = 0, ArmMove = 0; // шаг начинается с нужной ноги, и фаза прыгает; руки и таз её догоняют
    FObolonEase ArmPace;             // темп для рук и корпуса: на резком торможении размах уходит не вместе со скоростью, а чуть позже
    double Strides = 0;
    float Phase = 0, Pace = 0, Air = 0, Height = 0, Climb = 0, Restless = 0, SwayZ = 0;
    float Breath = 0, Effort = 0, Clock = 0, Shift = 0, ShiftAt = 0;
    float Sink = 0, SinkSpeed = 0, Loud = 0, Fell = 0;
    float Flips = 0, Still = 0;             // свежие развороты на месте; сколько уже почти стоит, с
    float Soars = 0;                        // скорость вверх в полёте, доля от -1 до 1: после касания остаётся последней, и руки не дёргаются
    float Aloft = 0, Leap = 0, Stretch = 0; // секунд в воздухе; был толчок; прыжок с бега
    float Near = 0, Stays = 0, Long = 0;    // земля близко; приземлится и остановится; долгое падение
    float AirPhase = 0;                     // фаза в миг толчка: в полёте она доходит до касания ведущей ноги
    float Hard = 0, Brace = 0;              // насколько жёстко приземлился; сколько секунд ещё стоит на обеих ногах, гася удар
    int32 Planted = 0, Lead = 0;
    bool bFlew = false;                     // обе ноги уже были в воздухе
    bool bReady = false, bMoving = false, bBack = false, bDodge = false, bWasGround = true, bWasSlide = false, bTaken = false;
};
