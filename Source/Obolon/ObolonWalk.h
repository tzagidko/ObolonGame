#pragma once
#include "CoreMinimal.h"
#include "ObolonRider.h"

/**
 * Пеший режим без мира и компонентов: куда смотрит камера относительно тела и как ступают ноги. Только математика, как в ObolonRider.h.
 */

/**
 * Обзор вокруг героя. Курс тела — ControlRotation.Yaw, курс камеры — он же плюс Offset, поэтому поворот нигде не применяется дважды.
 * Стоя мышь меняет только Offset; в движении он плавно уходит к нулю; с прицелом и огнём переходит в курс тела, а взгляд остаётся на месте.
 */
struct OBOLON_API FObolonLook
{
    /** Камера минус тело, градусы, -180..180. */
    float Offset = 0;

    void Reset() { Offset = 0; bBack = false; }
    /** Свободный осмотр: камера обходит героя. */
    void Orbit(float Degrees);
    /** Движения нет: ракурс остаётся, где был, возврат прерван. */
    void Hold() { bBack = false; }
    /** Камера возвращается за спину. FullTime — секунд на разворот от лица, меньший угол быстрее. */
    void Return(float Dt, float FullTime);
    /** Тело доворачивается к взгляду. Возвращает, на сколько градусов повернуть курс тела в этом кадре. */
    float Align(float Dt, float Rate, float MaxSpeed);
    bool IsReturning() const { return bBack; }

private:
    bool bBack = false;
    float From = 0, Clock = 0, Time = 0;
};

/**
 * Походка. Стопа, коснувшаяся земли, стоит в мире неподвижно, пока её не поднимут; фаза шага растёт от пройденного пути.
 * Поэтому ноги не скользят, а звук шага приходит ровно в момент касания.
 */
class OBOLON_API FObolonWalk
{
public:
    struct FFrame
    {
        FVector Feet = FVector::ZeroVector;     // низ капсулы
        FVector Velocity = FVector::ZeroVector; // настоящая, см/с
        float Yaw = 0;                          // курс тела
        float Pitch = 0;                        // наклон взгляда: за ним немного идёт голова
        float Dt = 0;
        bool bGround = true, bCrouch = false;
        float Low = 0;                          // встаёт после падения: 1 — на корточках
    };
    /** Высота и наклон пола под точкой. false — пола рядом нет. */
    using FFloor = TFunctionRef<bool(const FVector& At, double& Z, FVector& Normal)>;

    /** Следующий кадр поставит обе ноги под тело: возрождение, телепорт, сход с транспорта. */
    void Reset() { bReady = false; Planted = 0; Loud = 0; }
    /** Толчок приземления. */
    void Land(float Speed);
    FObolonRiderPose Step(const FFrame& F, FFloor Floor);
    /** Сколько раз стопа коснулась земли с прошлого вызова. */
    int32 TakeSteps() { const int32 N = Planted; Planted = 0; return N; }
    /** Длина двух шагов на этой скорости, см. */
    static float GetStride(float Speed);
    /** Просадка от приземления, см, не больше нуля. */
    float GetSink() const { return Sink; }
    bool IsFootDown(int32 S) const { return !Legs[S].bUp; }
    const FVector& GetFoot(int32 S) const { return Legs[S].At; }

private:
    struct FLeg
    {
        FVector At = FVector::ZeroVector;    // где стопа сейчас
        FVector From = FVector::ZeroVector, To = FVector::ZeroVector;
        FVector Normal = FVector::UpVector;
        float Yaw = 0, FromYaw = 0, ToYaw = 0, Pitch = 0, FromPitch = 0;
        float U = 0;                         // доля переноса
        float Settle = 0;                    // остаток высоты после касания
        bool bUp = false, bHush = false;     // поднята; встанет без звука
    };
    void Lift(FLeg& L) const;
    void Touch(FLeg& L, FFloor Floor, const FFrame& F);
    FVector Ground(const FVector& At, const FFrame& F, FFloor Floor, FVector* Normal = nullptr) const;
    FVector Home(int32 S, const FFrame& F, float Go) const;

    FLeg Legs[2];
    FVector LastFeet = FVector::ZeroVector, LastWay = FVector::ForwardVector;
    float Phase = 0, Pace = 0, Go = 0, Crouch = 0, Air = 0, Hip = 0, Drop = 0, Height = 0, Time = 0, Lean = 0, Side = 0, Restless = 0;
    float Sink = 0, SinkSpeed = 0, Loud = 0;
    int32 Planted = 0;
    bool bReady = false, bMoving = false, bBack = false, bWasGround = true;
};
