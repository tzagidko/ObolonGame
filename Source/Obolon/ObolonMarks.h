#pragma once
#include "CoreMinimal.h"
#include "ObolonFx.h"
#include "ObolonMarks.generated.h"

/** Какой след остаётся: пуля по калибру, дробина, дробь в упор одной дырой, борозда рикошета, нож, кулак, тяжёлый удар кулаком или прикладом. */
UENUM()
enum class EObolonMark : uint8 { None, Pistol, Auto, Rifle, Shot, Torn, Graze, Knife, Fist, Heavy };

/** Куда повёрнут рисунок: как попало, по ходу удара, поперёк него (костяшки кулака в ряд), вдоль волокон дерева. */
UENUM()
enum class EObolonMarkTurn : uint8 { Any, Along, Across, Grain };

/** Один след на одном покрытии: First и Num — картинки листа T_HitMarks, Size — от края до края рисунка вместе с трещинами, см. Hold — насколько он плотный, 0–1. */
USTRUCT()
struct OBOLON_API FObolonMarkRow
{
    GENERATED_BODY()
    UPROPERTY() EObolonSurface On = EObolonSurface::Concrete;
    UPROPERTY() EObolonMark By = EObolonMark::None;
    UPROPERTY() int32 First = 0;
    UPROPERTY() int32 Num = 1;
    UPROPERTY() FVector2D Size = FVector2D(5, 6);
    UPROPERTY() EObolonMarkTurn Turn = EObolonMarkTurn::Any;
    UPROPERTY() float Hold = .95f;
};

/** Покрытие: чьи картинки берёт и какого цвета скол. */
USTRUCT()
struct OBOLON_API FObolonMarkSkin
{
    GENERATED_BODY()
    UPROPERTY() EObolonSurface On = EObolonSurface::Concrete;
    UPROPERTY() EObolonSurface As = EObolonSurface::Concrete;
    UPROPERTY() FLinearColor Edge = FLinearColor(.6f, .55f, .5f);
};

/** Что летит от удара — доли от обычного для этого покрытия: крошка, искры, облачко пыли, звук. */
USTRUCT()
struct OBOLON_API FObolonMarkBits
{
    GENERATED_BODY()
    UPROPERTY() EObolonMark By = EObolonMark::None;
    UPROPERTY() float Crumbs = 1;
    UPROPERTY() float Sparks = 1;
    UPROPERTY() float Dust = 1;
    UPROPERTY() float Loud = 1;
};

/** Следы попаданий. Числа — Config/DefaultGame.ini, [/Script/Obolon.ObolonMarkSettings]; рисунки — Tools/Weapons/hits.py; описание — Docs/Combat/HitMarks.md. */
UCLASS(Config=Game, DefaultConfig)
class OBOLON_API UObolonMarkSettings : public UObject
{
    GENERATED_BODY()
public:
    static const UObolonMarkSettings& Get() { return *GetDefault<UObolonMarkSettings>(); }
    /** Сколько следов лежит сразу; у дроби свой предел: один выстрел ставит до девяти. */
    UPROPERTY(Config) int32 Most = 120;
    UPROPERTY(Config) int32 MostShot = 90;
    /** Секунд лежит и секунд тает в конце. */
    UPROPERTY(Config) float Life = 30;
    UPROPERTY(Config) float Fade = 4;
    /** Положе этого угла к поверхности, градусы, пуля чиркает. Long — длина борозды в долях: пистолет, автомат, винтовка; ShotLong — дробина. */
    UPROPERTY(Config) float GrazeAngle = 20;
    UPROPERTY(Config) FVector GrazeLong = FVector(.6, .8, 1);
    UPROPERTY(Config) float GrazeShot = .35f;
    /** Ближе этого от ствола, см, дробь вырывает одну дыру; остальные дробины в TornSpan см от неё следов не оставляют. */
    UPROPERTY(Config) float TornWithin = 200;
    UPROPERTY(Config) float TornSpan = 30;
    UPROPERTY(Config) TArray<FObolonMarkRow> Marks;
    UPROPERTY(Config) TArray<FObolonMarkSkin> Skins;
    UPROPERTY(Config) TArray<FObolonMarkBits> Bits;

    const FObolonMarkSkin* FindSkin(EObolonSurface On) const { return Skins.FindByPredicate([On](const FObolonMarkSkin& S) { return S.On == On; }); }
    /** Строка следа. Нет строки — следа нет: вода, тело, лёгкий кулак по металлу. */
    const FObolonMarkRow* FindMark(EObolonSurface On, EObolonMark By) const;
    const FObolonMarkBits& BitsOf(EObolonMark By) const;
    /** Каким следом ляжет такой удар по поверхности с нормалью N. */
    EObolonMark KindOf(const FObolonBlow& Blow, const FVector& N) const;
    /** Вдоль чего идут волокна: самая длинная сторона доски или двери. У целого дома и без модели — вверх. */
    static FVector GrainOf(const FHitResult& Hit);
};
