#pragma once

#include "CoreMinimal.h"
#include "Engine/Texture2D.h"
#include "UObject/StrongObjectPtr.h"

class AHUD;
class UCanvas;
class UWorld;
class AObolonCity;
struct FCanvasUVTri;
struct FObolonMapView;
struct FObolonMapClip;

/**
 * Миникарта и большая карта (клавиша M). Два источника данных:
 *  - район: контуры из Content/District/District.json, из тех же данных, по которым Tools/UE_District.py строит уровень;
 *  - город: картинка из сетки Content/Obolon/Runtime/Ground.bin, по которой ходят игрок и машина
 *    (дороги, дома, вода, рельеф, граница). Поверх неё точки маршрута, машина, места 1–9 и дробовики.
 * Рисуется треугольниками на Canvas, поэтому остаётся чёткой при любом размере экрана.
 */
struct FObolonMap
{
    /** Район или город. nullptr на других картах и без данных. */
    static TSharedPtr<FObolonMap> Load(const UWorld* World);
    ~FObolonMap();

    /** Круг в правом верхнем углу: игрок в центре, взгляд (Yaw) всегда вверх, стрелка — курс тела (Facing). Where — сантиметры, Reach — метры от центра до края. */
    void DrawMini(AHUD* HUD, UCanvas* Canvas, const FVector& Where, float Yaw, float Facing, float S, float Reach) const;
    /** Вся карта, север вверху. */
    void DrawBig(AHUD* HUD, UCanvas* Canvas, const FVector& Where, float Yaw, float S) const;

    /** Район: число контуров. Город: число ячеек сетки в картинке. */
    int32 Num() const;
    /** Город: доли дорог, домов и воды внутри границы. В районе нули. */
    FVector GetShares() const { return Shares; }
    /** Одна строка для проверок. */
    FString Describe() const;

    /** Видимая сверху деталь района: 0 — коробка, 1 — круг, 2 — крона дерева. Метры, цвет линейный. */
    struct FShape { uint8 Kind = 0; FVector2D C, Size; float Yaw = 0, Top = 0; FLinearColor Colour; };
    struct FMark { FString Name; FVector2D P; float R = 0; FLinearColor Colour; };

    /** Радиус миникарты в метрах при ходьбе. В машине HUD отдаляет её. */
    float MiniReach = 75;

private:
    static TSharedPtr<FObolonMap> LoadDistrict(const UWorld* World);
    static TSharedPtr<FObolonMap> LoadCity(const AObolonCity* City);

    /** Контуры района, попадающие в окно. Выше лежащие рисуются позже. */
    void Fill(TArray<FCanvasUVTri>& Out, const FObolonMapView& View, const FObolonMapClip& Clip, float S) const;
    /** Картинка города во всё окно. */
    void Paint(TArray<FCanvasUVTri>& Out, const FObolonMapView& View, const FObolonMapClip& Clip) const;
    /** Граница города, точки маршрута, машина; на большой карте ещё места 1–9. */
    void CityMarks(const AHUD* HUD, TArray<FCanvasUVTri>& Lines, TArray<FCanvasUVTri>& Top, const FObolonMapView& View, const FObolonMapClip& Clip, float S, bool bBig) const;
    /** Подписи города на большой карте и легенда. */
    void CityLabels(AHUD* HUD, const FObolonMapView& View, const FVector2D& Min, const FVector2D& Max, float S) const;

    // Район.
    TArray<FShape> Shapes;
    TArray<FMark> Zones, Sites, Landmarks;
    FVector2D Tower = FVector2D::ZeroVector;
    bool bTower = false;

    // Город: картинка покрывает прямоугольник PicMin..PicMin+PicSize (метры).
    TStrongObjectPtr<UTexture2D> Picture;
    FVector2D PicMin = FVector2D::ZeroVector, PicSize = FVector2D(1, 1);
    FIntPoint PicPixels = FIntPoint::ZeroValue;
    float PicPitch = 1;
    int32 PicLevels = 0;
    FVector Shares = FVector::ZeroVector;

    // Общее.
    FLinearColor Ground = FLinearColor(0.55f, 0.44f, 0.27f);
    FString Title;
    FVector2D North = FVector2D(1, 0);      // район: север по +X, город: по −Y
    FVector2D BigCentre = FVector2D::ZeroVector;
    float BigSpan = 580, BigYaw = 0, ScaleBar = 100;
};
