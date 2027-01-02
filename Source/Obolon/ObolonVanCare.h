#pragma once
#include "CoreMinimal.h"
#include "ObolonCare.h"
#include "ObolonVanCare.generated.h"

class AObolonVan;
class UStaticMeshComponent;

/** Что герой делает у машины: льёт бензин, чинит мотор или кузов, стоит у открытого багажника. */
enum class EObolonVanWork : uint8 { None, Pour, Engine, Body, Trunk };

/**
 * Работа героя у «Буханки»: подходит к месту, берётся за дело, руки ведёт Pose(). Что от этого меняется в машине, знает AObolonVan.
 * Своя клавиша шага, выстрел, удар или посадка прерывают; вещи тратятся только в конце. Описание: Docs/Mounts/Van.md.
 */
UCLASS()
class OBOLON_API UObolonVanCare : public UObolonCare
{
    GENERATED_BODY()
public:
    /** bKey — дело идёт, пока держат кнопку: конец объявит Finish. Иначе закончит само. */
    bool Start(AObolonCharacter* Who, EObolonVanWork To, bool bKey = false);
    void Finish();
    virtual void StopCare() override;
    virtual void TickHero(AObolonCharacter* Who, float Dt) override;
    virtual void Pose(FObolonRiderPose& P, float Yaw) override;
    virtual float GetShare() const override;

    EObolonVanWork GetWork() const { return Work; }
    bool IsBusy() const { return Work != EObolonVanWork::None; }
    /** Струя пошла. */
    bool IsPouring() const { return Work == EObolonVanWork::Pour && Time > .8f; }
    /** Герой у места и занят руками. */
    bool IsAtWork() const { return IsBusy() && Time >= 0; }
    /** Окно багажника закрыли: герой выходит из проёма, створки захлопываются. */
    void Shut();
    /** Створки багажника: 0 — левая с запаской, 1 — правая; градусы. Зовёт машина каждый кадр. */
    void TickLeaves(float Dt);
    float GetLeaf(int32 I) const { return Leaf[I]; }
    /** Секунд у дела; меньше нуля — ещё идёт к нему. */
    float GetTime() const { return Time; }
    bool IsTrunkOpen() const { return Leaf[0] > 0 || Leaf[1] > 0; }
    /** Свободно ли за кормой, чтобы распахнуть двери. */
    bool HasRoom(const AActor* But) const;
    /** Куда должны прийти кисти в этом кадре, на проверку. false — рука свободна. */
    bool GetGoal(int32 Hand, FVector& At) const { At = Goal[Hand]; return bGoal[Hand]; }
    /** Место для дела и куда лицом, мир. */
    void Place(EObolonVanWork To, const AObolonCharacter* Who, FVector& Spot, float& Yaw) const;

private:
    AObolonVan* Van() const;
    FTransform Ground() const;
    /** Дорога вокруг кузова: прямо или через углы. */
    void Route(const FVector& From, const FVector& To, TArray<FVector>& Out) const;
    bool Walk(AObolonCharacter* Who, float Dt, float Near);
    void TickTrunk(AObolonCharacter* Who, float Dt);
    UStaticMeshComponent* Prop(TObjectPtr<UStaticMeshComponent>& C, UStaticMesh* Mesh);
    void HideProps();
    void Say(const TCHAR* Text) const;

    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Can;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Bar;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Head;
    EObolonVanWork Work = EObolonVanWork::None, Was = EObolonVanWork::None;
    TWeakObjectPtr<AObolonCharacter> Hero;
    TArray<FVector> Steps;
    /** Багажник: тянет ручку, отходит, входит в проём, окно открыто, выходит. */
    enum class EStage : uint8 { Pull, Back, In, Open, Out };
    EStage Stage = EStage::Pull;
    float StandYaw = 0, Time = -1, Since = 0, Walked = 0, Weight = 0, Let = 0, Click = 0, Turn = 0;
    float Leaf[2] = {};
    int32 Side = -1;
    bool bByKey = false, bHeldMove = false, bGoal[2] = {}, bHeldIt[2] = {};
    FVector Goal[2];
    FTransform Last[2]; // кисти относительно героя: с них руки опускаются
};
