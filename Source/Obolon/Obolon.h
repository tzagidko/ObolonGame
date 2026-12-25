#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/Pawn.h"
#include "ObolonDummy.h"
#include "ObolonInteract.h"
#include "Tasks/Task.h"
#include "Obolon.generated.h"

class UProceduralMeshComponent;
class UCameraComponent;
class USpringArmComponent;
class UMaterialInstanceDynamic;
class UDirectionalLightComponent;
class UExponentialHeightFogComponent;
class UBoxComponent;
class USpotLightComponent;
class UPostProcessComponent;
class AObolonCharacter;
class AObolonPawn;
class UObolonCellEnvironment;
class UMaterialInterface;
class UStaticMesh;
class AObolonCity;
struct FObolonCellData;

/** Сетка высот и масок города. После загрузки только читается, поэтому ей пользуются и фоновые задачи. */
struct OBOLON_API FObolonGround
{
    TArray<uint8> Data;
    uint16 Read(FVector2D P) const;
    /** Высота в сантиметрах, координаты в метрах. */
    double Z(FVector2D P) const { return double(Read(P) & 4095) - 512; }
    /** Второй уровень: дорога под путепроводом (Runtime/Under.bin, пишет Tools/road_levels.py). Номер клетки — высота. */
    TMap<int32, uint16> Under;
    /**
     * Высота для машины: из двух уровней берётся ближний к Ref, между центрами клеток — плавно.
     * Соседняя клетка, которая выше или ниже больше чем на 30 см (стена, край моста), в сглаживание не входит.
     */
    double ZNear(FVector2D P, double Ref) const;
};

UCLASS()
class OBOLON_API AObolonCell : public AActor
{
    GENERATED_BODY()
public:
    AObolonCell();
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Obolon") int32 TileX=0;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Obolon") int32 TileY=0;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Obolon") bool bExportSplines=true;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Obolon") TObjectPtr<UProceduralMeshComponent> Surface;
    /** Слой окружения ячейки (ObolonEnvironment.h). Пусто, если слой выключен или для ячейки его нет. */
    UPROPERTY(Transient) TObjectPtr<UObolonCellEnvironment> Environment;
    UFUNCTION(BlueprintCallable,CallInEditor,Category="Obolon") void Populate();
    virtual void BeginPlay() override;
    /** Сообщает реестру мира о выгрузке: объекты игрового слоя этой ячейки уходят вместе с ней. */
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    void SetRain(bool bOn);

    // Подгрузка города (AObolonCity): файл прочитан в фоне, части ставятся по нескольку за кадр.
    /** До FinishSpawning: ячейка получает готовые данные и в BeginPlay ничего не строит. */
    void Feed(TSharedPtr<FObolonCellData> Data);
    /** Ставит части, пока не наступит Deadline (FPlatformTime::Seconds). true, когда ячейка построена. */
    bool Build(AObolonCity* City,double Deadline);
    /** Разбирает ячейку частями. true, когда актор можно уничтожить. */
    bool Leave(double Deadline);
    bool IsBuilt() const{return bReady;}
private:
    void Finish();
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Road;
    TSharedPtr<FObolonCellData> Source;
    int32 NextWall=0,NextWear=0,NextBatch=0;
    bool bStreamed=false,bSurface=false,bReady=false;
};

/** Город: подгрузка ячеек вокруг игрока, свет и погода, маршрут, границы. Один на уровень, создаёт его AObolonMode. */
UCLASS(NotPlaceable)
class OBOLON_API AObolonCity : public AActor
{
    GENERATED_BODY()
public:
    AObolonCity();
    static AObolonCity* Get(const UObject* Context);
    virtual void Tick(float Dt) override;

    /** Читает сетку высот, границу и точки. false, если файлов нет. */
    bool Load();
    bool IsLoaded() const { return bLoaded; }

    // Координаты на плоскости в метрах, высоты в сантиметрах.
    uint16 ReadGrid(FVector2D P) const { return Ground->Read(P); }
    double GroundZ(FVector2D P) const { return Ground->Z(P); }
    double GroundZ(FVector2D P, double Ref) const { return Ground->ZNear(P, Ref); }
    const TSharedRef<const FObolonGround>& GetGround() const { return Ground; }
    bool InsideArea(FVector2D P) const;
    /** Внутри границы, не в здании, не в воде и не над спуском в переход. */
    bool Allows(FVector2D P) const;
    /** Меши и PCG-графы слоя окружения. */
    void LoadEnvironment();
    /** Ячейки вокруг игрока построены, дальние убраны, слой окружения расставлен (для съёмки, замеров и проверок). */
    bool IsEnvironmentReady() const { return EnvironmentIdle > 5; }
    /** Чем занята загрузка: ячейки и слой окружения. Для журнала. */
    FString DescribeWork() const;
    /** Метры до ближайшей ячейки, которая ещё не построена; много, если построены все в радиусе загрузки. */
    double NearestUnbuilt(FVector2D P) const;
    /** Метры до ближайшей ячейки, где ещё не хватает мелких предметов или растений, которым уже пора быть. */
    double NearestPlain(FVector2D P) const;

    /** Ставит машину в точку, а игрока за неё (или везёт его в машине). Верхом игрок переносится вместе с транспортом, машина остаётся. */
    void Arrive(FVector2D P, float Yaw);
    /** Ставит персонажа на землю. Если ячейка ещё грузится, держит его на месте до готовности коллизии. */
    /** NearZ — на каком уровне ставить, если точка под путепроводом; по умолчанию на верхнем. */
    void PlaceOnFoot(AObolonCharacter* Who, FVector2D P, float Yaw, double NearZ = TopLevel);
    /** Высота, при которой из двух уровней выбирается верхний. */
    static constexpr double TopLevel = 1e9;
    /** Ставит персонажа в точку с высотой (ступни, см): этаж, крыша. Ждёт ячейку и помещение; если места нет — последний безопасный выход, потом улица. */
    void PlaceAt(AObolonCharacter* Who, FVector Feet, FRotator View, bool bOrStart = false);
    void ResetRun();
    bool IsHolding() const { return bHolding; }

    AObolonPawn* GetCar() const { return Car; }
    /** Время суток, 0..24. */
    float GetHours() const { return Hours; }
    void SetHours(float To) { Hours = FMath::Fmod(FMath::Max(0.f, To), 24.f); UpdateSun(); }
    void AddHours(float By) { SetHours(Hours + By); }
    /** Сила фар по времени суток, 0 днём. Для любого транспорта. */
    float GetLampPower() const;
    const TArray<FVector2D>& GetPlaces() const { return Places; }
    const TArray<FVector2D>& GetHouses() const { return Houses; }
    const TArray<FVector2D>& GetStops() const { return Stops; }
    const TArray<FVector2D>& GetBoundary() const { return Boundary; }
    /** Следующая точка маршрута; равна числу точек, когда маршрут пройден. */
    int32 GetNextStop() const { return NextStop; }
    /** Сетка высот: угол в метрах, шаг ячейки и число ячеек по стороне. */
    static void GetGrid(FVector2D& Corner, double& Pitch, int32& Side);
    /** Ячейки (AObolonCell): угол сетки в метрах, сторона ячейки в метрах, число ячеек по стороне. */
    static void GetCells(FVector2D& Corner, double& Side, int32& Count);
    /** Есть ли файл ячейки Content/Obolon/Cells/cXX_YY.bin. */
    static bool HasCell(int32 X, int32 Y);
    FString GetStatus() const;

    // Общее для всех ячеек: материал ищется на диске один раз, а не для каждого предмета.
    UMaterialInterface* Material(const TCHAR* Name);
    UMaterialInterface* Tint(uint32 RGB);
    UStaticMesh* Shape(int32 Type);

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
    void Hold();
    bool HoldInside();
    void Guard();
    /** Верхом: запоминает последнее безопасное место под транспортом. */
    void Follow();
    float SunAngle() const;
    void Supply();
    void HandleKeys(class APlayerController* PC);
    /** Раз в 0,29 с: какие ячейки читать, какие убрать. */
    void RefreshCells(FVector Pos);
    /** Каждый кадр: строит прочитанное и убирает лишнее в пределах отведённого времени. */
    void Stream(FVector Pos);
    /** Игрока перенесли в точку P (метры): сразу начать читать ячейки вокруг. */
    void Rush(FVector2D P);
    bool StreamCells(FVector Pos, double Deadline);
    bool StreamEnvironment(FVector Pos, double Deadline);
    void CollectGarbageWhenNeeded(bool bNow);
    void Tune(const TCHAR* Name, const FString& Value);
    void UpdateSun();

    UPROPERTY() TObjectPtr<AObolonPawn> Car;
    UPROPERTY() TObjectPtr<AObolonCharacter> Foot;
    UPROPERTY() TObjectPtr<UDirectionalLightComponent> Sun;
    UPROPERTY() TObjectPtr<UExponentialHeightFogComponent> Haze;
    UPROPERTY() TObjectPtr<UPostProcessComponent> Ink;
    UPROPERTY() TMap<int32, TObjectPtr<AObolonCell>> Streaming;
    UPROPERTY(Transient) TArray<TObjectPtr<UObject>> EnvironmentAssets;
    UPROPERTY(Transient) TMap<FName, TObjectPtr<UMaterialInterface>> Materials;
    UPROPERTY(Transient) TMap<uint32, TObjectPtr<UMaterialInterface>> Tints;
    UPROPERTY(Transient) TMap<int32, TObjectPtr<UStaticMesh>> Shapes;
    /** Ячейки, которые уже далеко: разбираются частями. */
    UPROPERTY(Transient) TArray<TObjectPtr<AObolonCell>> Leaving;
    TMap<int32, UE::Tasks::TTask<TSharedPtr<FObolonCellData>>> Reading;
    TMap<FString, FString> Tuned; // прежние значения настроек движка, возвращаются в EndPlay
    TArray<TWeakObjectPtr<class UPCGPointData>> Spent; // точки отработавших графов, освобождаются по нескольку за кадр
    bool bGrew = false;
    int32 EnvironmentIdle = 0;
    uint64 MemoryAfterGarbage = 0;
    double GarbageAt = 0;
    TSharedRef<const FObolonGround> Ground = MakeShared<const FObolonGround>();
    TArray<FVector2D> Stops, Boundary, Places, Houses;
    FVector LastSafe = FVector::ZeroVector;
    double HoldNear = TopLevel;
    FVector2D HoldAt = FVector2D::ZeroVector, LastInside = FVector2D::ZeroVector;
    TArray<FVector> HoldFeet; // куда поставить на высоте: сама точка и запасные
    double HoldUntil = 0;
    bool bHoldOrStart = false; // места нет — штатный старт, а не последний выход
    float Hours = 18.5f, StreamTimer = 0;
    int32 NextStop = 1, House = -1;
    bool bLoaded = false, bHolding = false, bRain = false, bClock = false;
    /** Перенос далеко: пока вокруг не построено, на загрузку отводится больше времени кадра. */
    bool bArriving = false, bRushed = false;
    double FrameTime = 1. / 60, RushUntil = 0;
    FString GraphTime;
};

/** Машина. Стоит в городе, E рядом с ней — сесть, E внутри — выйти. Едет по сетке высот, без физики. */
UCLASS()
class OBOLON_API AObolonPawn : public APawn, public IObolonUsable, public IObolonVehicle
{
    GENERATED_BODY()
public:
    AObolonPawn();
    virtual void Tick(float Dt) override;
    virtual void OnUsed_Implementation(AActor* User) override;
    virtual void GetInteractionData(const AActor* User, FObolonInteractionData& Data) const override;
    virtual bool CanEnterVehicle(const AObolonCharacter* Who, FText& Why) const override;
    virtual bool EnterVehicle(AObolonCharacter* Who) override;
    virtual bool CanExitVehicle(FText& Why) const override;
    /** false, если выйти некуда. */
    virtual bool ExitVehicle() override;
    virtual bool GetExitTransform(FTransform& Out) const override;
    /** Подсказка водителю: «Выйти». */
    void GetExitData(FObolonInteractionData& Data) const;
    void SetAt(FVector2D P, float NewYaw, double NearZ = AObolonCity::TopLevel);
    FVector2D GetXY() const { return XY; }
    float GetYaw() const { return Yaw; }
    double GetLevel() const { return Level; }
    float GetSpeed() const { return Speed; }
    /** Для HUD и миникарты: физики у машины нет, движок её скорости не знает. */
    virtual FVector GetVelocity() const override { return GetActorForwardVector() * Speed * 100; }
    void SetHeadlamps(float Intensity);

protected:
    virtual void BeginPlay() override;

private:
    void Reposition();
    UPROPERTY() TObjectPtr<USpringArmComponent> Arm;
    UPROPERTY() TObjectPtr<UCameraComponent> Camera;
    UPROPERTY() TObjectPtr<USceneComponent> Vehicle;
    UPROPERTY() TObjectPtr<UBoxComponent> Hull;
    UPROPERTY() TObjectPtr<USpotLightComponent> Headlamps;
    UPROPERTY() TObjectPtr<AObolonCharacter> Driver;
    FVector2D XY = FVector2D::ZeroVector;
    float Speed = 0, Yaw = -89, Look = 0;
    /** Высота дороги под машиной: по ней выбирается уровень на путепроводах. */
    double Level = AObolonCity::TopLevel;
    double EnterTime = 0;
    FRotator Lean = FRotator::ZeroRotator;
};

/** Режим игры города: персонаж из AObolonCharacter плюс машина. Самокаты и лошадей ставит UObolonMountSubsystem через реестр мира. */
UCLASS()
class OBOLON_API AObolonMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    AObolonMode();
    virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
    virtual void StartPlay() override;
    virtual void RestartPlayer(AController* NewPlayer) override;
private:
    UPROPERTY() TObjectPtr<AObolonCity> City;
};

/** Проверочный стенд у старта: всё оружие, сундук со всем каталогом, койка, мишень в броне. В готовой игре (Shipping) его нет. */
namespace ObolonStand
{
    /** Замерам, проверкам и съёмке стенд мешал бы: с их ключами он ставится, только если добавить -ObolonStand. Убрать в игре: -ObolonNoStand. */
    bool IsWanted();
    /** Ряды начинаются в Start метрах и сдвинуты вбок на Shift. Open ставит точку (вперёд, вправо, метры) на землю, лицом к игроку. */
    void Build(UWorld* World, double Start, double Shift, TFunctionRef<bool(FVector2D, FTransform&)> Open);
}
