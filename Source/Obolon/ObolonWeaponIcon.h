#pragma once
#include "CoreMinimal.h"
#include "Styling/SlateBrush.h"
#include "Subsystems/WorldSubsystem.h"
#include "ObolonWeaponInstance.h"
#include "ObolonWeaponIcon.generated.h"

class AActor;
class UMaterialInstanceDynamic;
class UObolonWeaponDisplayComponent;
class USceneCaptureComponent2D;
class UTextureRenderTarget2D;

/**
 * Картинки оружия для меню и окон. Без модификаций — готовая из файла оружия (WeaponIcon), она снята с той же модели.
 * С модификациями, краской или износом экземпляр снимается один раз невидимой камерой под картой, картинка хранится по виду (GetLookKey).
 * Новый вид — новый снимок; каждый кадр ничего не рисуется.
 */
UCLASS()
class OBOLON_API UObolonWeaponIcons : public UWorldSubsystem
{
    GENERATED_BODY()
public:
    static UObolonWeaponIcons* Get(const UObject* Context);
    /** Кисть для Slate. nullptr — картинки нет: нечем снимать или модель пуста. */
    const FSlateBrush* Find(const FObolonWeaponInstance& Item);
    /** Снимает экземпляр в новую картинку. Для инструмента, который готовит WeaponIcon. */
    UTextureRenderTarget2D* Shoot(const FObolonWeaponInstance& Item);
    /** Картинка уже есть. Когда мест не осталось — тоже true: готовить заранее больше нечего. */
    bool Has(const FObolonWeaponInstance& Item) const { return Icons.Num() >= Limit || Icons.Contains(Item.GetLookKey()); }
    int32 GetShots() const { return Shots; }
    int32 Num() const { return Icons.Num(); }
    enum { Width = 512, Height = 256 };
    /** Больше не хранится: старые снимаются заново. */
    enum { Limit = 40 };

    virtual void Deinitialize() override;

private:
    struct FIcon { TSharedPtr<FSlateBrush> Brush; double Used = 0; };
    bool Prepare();
    TMap<FString, FIcon> Icons;
    UPROPERTY(Transient) TArray<TObjectPtr<UObject>> Keep;
    UPROPERTY(Transient) TObjectPtr<AActor> Studio;
    UPROPERTY(Transient) TObjectPtr<UObolonWeaponDisplayComponent> Model;
    UPROPERTY(Transient) TObjectPtr<USceneCaptureComponent2D> Eye;
    int32 Shots = 0;
};
