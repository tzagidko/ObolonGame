#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/DataTable.h"
#include "ObolonFace.generated.h"

class AObolonCharacter;

/** Каналы лица: одни и те же у героя и у всех людей. Имена — в моделях. */
namespace ObolonFace
{
    enum EChannel { BlinkL, SquintL, BrowUpL, BrowDownL, BrowInnerL, CheekRaiseL, SmileL, FrownL, LipLiftL, BlinkR, SquintR, BrowUpR, BrowDownR, BrowInnerR, CheekRaiseR, SmileR, FrownR, LipLiftR, Pucker, Wide, ChinRaise, Count };
    /** Имя канала в модели: Blink_L … ChinRaise. */
    OBOLON_API FName NameOf(int32 Channel);
    /** У модели героя форм 46 и названы они иначе: какие из них и с какой долей складываются в этот канал. */
    struct FShape { FName Name; float Part = 1; };
    OBOLON_API TArray<FShape, TInlineAllocator<2>> ShapesOf(int32 Channel);
    /** По этой форме такая модель и узнаётся. */
    inline const TCHAR* const Mark = TEXT("eyeBlinkLeft");
}

/** Лицо в этом кадре. */
struct FObolonFaceNow
{
    float Weight[ObolonFace::Count] = {};
    /** На сколько градусов опущена челюсть. */
    float Jaw = 0;
    /** Взгляд от прямого, градусов: вправо и вверх. */
    FVector2D Gaze = FVector2D::ZeroVector;
    /** Губы сжаты, 0–1. Есть только у героя. */
    float Press = 0;
};

/** Одно состояние лица: строка таблицы /Game/Obolon/Faces/DT_Faces. Меняется в редакторе, без кода. */
USTRUCT(BlueprintType)
struct FObolonFaceRow : public FTableRowBase
{
    GENERATED_BODY()
    /** За сколько секунд лицо приходит в это состояние. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Face") float In = .2f;
    /** Сколько секунд держится после толчка: попадание, взрыв. 0 — пока длится причина. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Face") float Hold = 0;
    /** Челюсть опущена, градусов. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Face") float Jaw = 0;
    /** Дыхание ртом: на сколько градусов ходит челюсть и сколько вдохов в секунду. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Face") float Breath = 0;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Face") float BreathRate = .5f;
    /** Глаза: 0 — прямо, 1 — на угрозу. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Face") float Look = 0;
    /** Редкие движения глаз и бровей, доля. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Face") float Idle = 0;
    /** Моргает ли. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Face") bool bBlinks = true;
    /** Каналы, 0–1. Без _L и _R — обе стороны. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Face") TMap<FName, float> Channels;
};

/** Состояния по важности: первое подходящее побеждает. Имена — строки таблицы. */
UENUM(BlueprintType)
enum class EObolonMood : uint8 { Dead, Hit, Strain, Aim, Pain, Winded, Puff, Exhale, Alert, Calm, Count UMETA(Hidden) };

/**
 * Мимика: выбирает состояние и плавно ведёт к нему каналы, челюсть и глаза. Один код у героя и у охраны; курение и одышка — только у героя.
 * Дальше двенадцати метров и когда лица не видно, не считает ничего.
 */
UCLASS(Config=Game, ClassGroup=(Obolon), meta=(BlueprintSpawnableComponent))
class OBOLON_API UObolonFaceComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UObolonFaceComponent();
    UPROPERTY(Config, EditAnywhere, Category="Face") TSoftObjectPtr<UDataTable> Table;
    /** Дальше этого лицо спокойно, см. */
    UPROPERTY(Config, EditAnywhere, Category="Face") float Range = 1200;
    /** Взрыв ближе этого — гримаса, даже если не задело, см. */
    UPROPERTY(Config, EditAnywhere, Category="Face") float BlastRange = 1400;

    EObolonMood GetMood() const { return Mood; }
    const FObolonFaceNow& GetFace() const { return Now; }
    /** Считалось ли лицо в прошлом кадре. */
    bool IsAwake() const { return bAwake; }
    /** Рядом рвануло. */
    static void Startle(const UWorld* World, const FVector& At);
    /** Для съёмки и проверок: держать это состояние. Count — снова как есть. */
    void Force(EObolonMood In) { Forced = In; }
    static FName NameOf(EObolonMood In);
    virtual void TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn) override;

protected:
    virtual void BeginPlay() override;

private:
    struct FState { FObolonFaceNow To; float In = .2f, Hold = 0, Breath = 0, Rate = .5f, Look = 0, Idle = 0; bool bBlinks = true; };
    EObolonMood Choose(const AObolonCharacter& Man, const AActor*& Threat);
    UFUNCTION() void Hurt(const struct FObolonDamageReport& Report);
    FState States[int32(EObolonMood::Count)];
    FObolonFaceNow Now;
    EObolonMood Mood = EObolonMood::Calm, Forced = EObolonMood::Count;
    bool bAwake = false, bWinded = false, bReady = false;
    double HitAt = -100;
    float Clock = 0, NextLook = 0, Brow = 0, NextBrow = 3;
    FVector2D Glance = FVector2D::ZeroVector;
    /** Мелочи спокойного лица героя: полуулыбка, вздох, прищур на ветру. */
    void Idle(const AObolonCharacter& Man, float Dt, FObolonFaceNow& Out);
    enum class ESmall : uint8 { None, Smile, Sigh } Small = ESmall::None;
    float SmallAt = 0, NextSmall = 9, Wind = 0, Empty = 0;
};
