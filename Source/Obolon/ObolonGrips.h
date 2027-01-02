#pragma once
#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "ObolonInspect.h"
#include "ObolonRider.h"
#include "ObolonGrips.generated.h"

class UObolonWeapon;
class UObolonWeaponDisplayComponent;

/** Один палец, градусы. Пределы живой руки: Base −22…78, Middle −10…85, Tip −9…57, Aside ±17; у большого Base −17…55, Middle −19…58, Tip −19…63, Aside ±49, Roll ±36. */
USTRUCT(BlueprintType)
struct FObolonDigit
{
    GENERATED_BODY()
    /** Сгиб трёх суставов, от основания к кончику. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grip") float Base = 0;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grip") float Middle = 0;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grip") float Tip = 0;
    /** В сторону. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grip") float Aside = 0;
    /** Вокруг себя: только большой. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grip") float Roll = 0;
};

/**
 * Как рука держит одно место одного оружия: строка таблицы /Game/Weapons/DT_Grips, имя — «оружие.место», например AK47.Fore.
 * Считает Tools/Weapons/grips.py по моделям кисти и оружия; любое число можно поправить в редакторе.
 */
USTRUCT(BlueprintType)
struct FObolonGripRow : public FTableRowBase
{
    GENERATED_BODY()
    /** Середина ладони и поворот кисти в осях того, за что она держится: X — от запястья к костяшкам, Z — к большому пальцу. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grip") FVector At = FVector::ZeroVector;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grip") FRotator Turn = FRotator::ZeroRotator;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grip") FObolonDigit Thumb;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grip") FObolonDigit Index;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grip") FObolonDigit Middle;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grip") FObolonDigit Ring;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grip") FObolonDigit Pinky;
    /** С какой стороны раскрытая ладонь подходит к месту, ничего не задевая, в тех же осях, и где при этом большой палец. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grip") FVector From = FVector::ZeroVector;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grip") FObolonDigit Open;
    /** Указательный на спуске, когда прицелился; Index — вдоль рамы. Только у рукояти; все нули — на спуск не ложится. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grip") FObolonDigit Trigger;
    /** На сколько градусов указательный приподнят на полпути к спуску: меньше, если над скобой торчит рукоять затвора. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grip") float Lift = 24;
    /** Середина спусковой скобы пистолета: на ней он крутится на пальце. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Grip") FVector Guard = FVector::ZeroVector;
    /** Away — насколько ладонь ещё раскрыта, Pull — насколько указательный на спуске, 0–1. */
    FObolonFingers GetFingers(float Away = 0, float Pull = 0) const;
};

/** За что держится рука. Имена мест — в именах строк. */
enum class EObolonGrip : uint8 { Grip, Cup, Fore, Back, Magazine, Bolt, Slide, Drum, Carry, Count };

/**
 * Хваты оружия, которое в руках. Движения рук о них не знают: рука приходит туда же, куда приходила, а Fit сдвигает её на место из таблицы тем полнее,
 * чем она ближе, и ставит пальцы. Поэтому хват один и тот же при ходьбе, прицеливании, перезарядке и осмотре, а по дороге ничего не щёлкает.
 */
class OBOLON_API FObolonGrips
{
public:
    /** Перечитать таблицу: в начале игры. */
    static void Read();
    /** Круглое в кулаке S: руль, ручка, поводья, горлышко. Кулак стоит серединой на его оси, ось — вдоль большого пальца; ладонь отходит до кожи, пальцы обхватывают. Radius — см. */
    static void Round(FObolonRiderPose& P, int32 S, float Radius, float Part = 1);
    /** Оружие в руках сменилось. */
    void Take(const UObolonWeapon* W);
    bool IsEmpty() const { return !Count; }
    const FObolonGripRow* Find(EObolonGrip Place) const { return Has[int32(Place)] ? &Rows[int32(Place)] : nullptr; }
    /** Где на этом месте стоит середина ладони, в осях детали. false — строки нет. */
    bool Seat(EObolonGrip Place, FVector& At) const;
    /** Ставит кисти и пальцы на оружие. Held.Gun — где оно в мире, Shown — что с его частями на осмотре. Возвращает, на сколько рукоять сдвинулась в правом кулаке: прежнее место оружия от нового кулака. */
    FTransform Fit(FObolonRiderPose& P, ObolonRider::FHeld& Held, const ObolonRider::FCarry& C, const UObolonWeaponDisplayComponent& Gun, const FObolonInspect::FShown* Shown, const FObolonRiderRig& Rig);
    /** Насколько рука S держится за это место, 0–1. */
    float GetWeight(int32 S, EObolonGrip Place) const { return Weight[S][int32(Place)]; }

private:
    /** За что можно взяться: сама деталь в осях оружия и где на ней ладонь ставят движения. Along — насколько ладонь может стоять вдоль детали дальше и ближе: цевьё. */
    struct FSpot { EObolonGrip Place; int32 Hand; FTransform Part, Usual; FVector2D Along = FVector2D::ZeroVector; };
    FObolonGripRow Rows[int32(EObolonGrip::Count)];
    bool Has[int32(EObolonGrip::Count)] = {};
    int32 Count = 0;
    FName Of;
    float Weight[2][int32(EObolonGrip::Count)] = {};
    /** Указательный: 0 — вдоль рамы, 1 — на спуске. */
    float Pull = 0;
    /** На сколько ладонь сейчас сдвинута от того места, куда её привело движение, в её же осях; и когда считали. */
    FTransform Moved[2];
    /** Куда движение вело кисть в прошлом кадре: чем быстрее она вертится сама, тем меньше доворачиваем мы. */
    FQuat Led[2] = {FQuat::Identity, FQuat::Identity};
    double FitAt = 0;
};
