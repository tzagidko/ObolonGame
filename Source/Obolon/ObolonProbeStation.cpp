// Проверка перехода и слоя окружения без окна. Ключ -ObolonPass (Tools\Env\Check.ps1), отчёт: -PassOut=<файл>.
// Маршруты: Content/Obolon/Environment/Routes.txt (их пишет Tools/Env/routes.py). Персонаж идёт сам: W и Shift, как у игрока.
//   -PassPart=i/n     только каждый n-й маршрут: проверку делят на несколько процессов
//   -PassMode=over   только маршруты этого вида; с -ObolonNoEnv даёт исходную дорогу для сравнения
//   -PassCycles       три ухода далеко от станции и возврата, затем три возврата, не дожидаясь загрузки: ячейки и слой должны вернуться теми же
//   -PassState=<файл> состав слоя вокруг станции (меши, количество, контрольная сумма): сравнение двух запусков
#include "CoreMinimal.h"
#include "Chaos/TriangleMeshImplicitObject.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/LightComponent.h"
#include "Components/DecalComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "HAL/PlatformMisc.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/Crc.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Obolon.h"
#include "ObolonCharacter.h"
#include "ObolonEnvironment.h"
#include "ObolonStats.h"
#include "ObolonWorldRegistrySubsystem.h"
#include "PhysicsEngine/BodySetup.h"
#include "ProceduralMeshComponent.h"
#include "Tickable.h"

namespace
{
struct FObolonPass : public FTickableGameObject
{
    struct FRoute { FString Name, Mode; TArray<FVector> P; };
    enum class EStep { Start, Stand, Walk, Away, Back, Map, Done };
    TArray<FRoute> Routes;
    TArray<FString> Report;
    FString OutFile, StateFile, Before, BeforeCells, MapFile;
    TArray<FIntPoint> Stops; // середины квадратов 3 x 3 ячейки для обхода всей карты
    FString MapState, MapPoints, MapBase;
    double Since = 0;
    EStep Step = EStep::Start;
    int32 At = 0, Next = 0, Fails = 0, Cycle = 0, Jumps = 0;
    float Clock = 0, Stuck = 0, Air = 0, MaxAir = 0, MaxStuck = 0;
    double Best = 0, MaxRise = 0, MaxOff = 0, LastZ = 0, Low = 0;
    FVector LastL = FVector::ZeroVector;
    FString Where;
    bool bCycles = false;
    TWeakObjectPtr<APlayerController> PC;
    TWeakObjectPtr<AObolonCity> City;

    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(FObolonPass, STATGROUP_Tickables); }
    virtual bool IsTickable() const override { static const bool bOn = FParse::Param(FCommandLine::Get(), TEXT("ObolonPass")); return bOn && Step != EStep::Done; }
    virtual UWorld* GetTickableGameObjectWorld() const override
    {
        for (const FWorldContext& C : GEngine->GetWorldContexts()) if (C.WorldType == EWorldType::Game) return C.World();
        return nullptr;
    }
    AObolonCharacter* Me() const { return PC.IsValid() ? Cast<AObolonCharacter>(PC->GetPawn()) : nullptr; }
    void Key(FKey K, bool bDown) { if (PC.IsValid()) PC->InputKey(FInputKeyParams(K, bDown ? IE_Pressed : IE_Released, bDown ? 1. : 0.)); }
    double Feet() const { return Me()->GetActorLocation().Z - Me()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(); }
    void Say(bool bOk, const FString& Text) { Report.Add((bOk ? TEXT("OK    ") : TEXT("FAIL  ")) + Text); Fails += !bOk; }

    bool Load()
    {
        FString Dir = FPaths::ProjectContentDir() / TEXT("Obolon/Environment"), Part;
        FParse::Value(FCommandLine::Get(), TEXT("ObolonEnvDir="), Dir);
        FParse::Value(FCommandLine::Get(), TEXT("PassOut="), OutFile);
        FParse::Value(FCommandLine::Get(), TEXT("PassState="), StateFile);
        FParse::Value(FCommandLine::Get(), TEXT("PassPart="), Part);
        bCycles = FParse::Param(FCommandLine::Get(), TEXT("PassCycles"));
        FString Only;
        FParse::Value(FCommandLine::Get(), TEXT("PassMode="), Only);
        int32 I = 0, N = 1;
        FString L, R;
        if (Part.Split(TEXT("/"), &L, &R)) { I = FCString::Atoi(*L); N = FMath::Max(1, FCString::Atoi(*R)); }
        // -PassMap=<файл>: обход всей карты по квадратам 3 x 3 ячейки. Состав каждой ячейки и все экземпляры слоя пишутся в файл,
        // сверку с исходными данными делает Tools/Env/audit.py. -PassReverse: другой порядок обхода для второй генерации.
        if (FParse::Value(FCommandLine::Get(), TEXT("PassMap="), MapFile))
        {
            TArray<FIntPoint> All;
            for (int32 J = 1; J < 18; J += 3) for (int32 K = 1; K < 18; K += 3) All.Emplace(K, J);
            if (FParse::Param(FCommandLine::Get(), TEXT("PassReverse"))) Algo::Reverse(All);
            for (int32 K = 0; K < All.Num(); ++K) if (K % N == I) Stops.Add(All[K]);
            return !OutFile.IsEmpty();
        }
        TArray<FString> Rows;
        FFileHelper::LoadFileToStringArray(Rows, *(Dir / TEXT("Routes.txt")));
        for (int32 K = 0; K < Rows.Num(); ++K)
        {
            TArray<FString> W;
            Rows[K].ParseIntoArrayWS(W);
            if (W.Num() < 8 || K % N != I || (!Only.IsEmpty() && W[1] != Only)) continue;
            FRoute& Q = Routes.Emplace_GetRef();
            Q.Name = W[0];
            Q.Mode = W[1];
            for (int32 J = 2; J + 2 < W.Num(); J += 3) Q.P.Emplace(FCString::Atod(*W[J]) * 100, FCString::Atod(*W[J + 1]) * 100, FCString::Atod(*W[J + 2]) * 100);
        }
        if (bCycles || !StateFile.IsEmpty()) Routes.Reset();
        return !OutFile.IsEmpty() && (Routes.Num() > 0 || bCycles || !StateFile.IsEmpty());
    }

    /** Состав слоя в ячейке: по строке на меш, количество и сумма положений. Порядок строк постоянный. */
    TArray<FString> State(FIntPoint Tile) const
    {
        TArray<FString> Out;
        for (TActorIterator<AObolonCell> It(GetTickableGameObjectWorld()); It; ++It)
        {
            const UObolonCellEnvironment* Env = It->FindComponentByClass<UObolonCellEnvironment>();
            if (!Env || Env->GetTile() != Tile) continue;
            TMap<FString, TPair<int32, uint32>> Sum;
            It->ForEachComponent<UInstancedStaticMeshComponent>(false, [&](const UInstancedStaticMeshComponent* C)
            {
                if (!C->GetStaticMesh() || !C->GetStaticMesh()->GetPathName().StartsWith(TEXT("/Game/Obolon/"))) return;
                auto& S = Sum.FindOrAdd(C->GetStaticMesh()->GetName());
                for (int32 K = 0; K < C->GetInstanceCount(); ++K)
                {
                    FTransform T;
                    C->GetInstanceTransform(K, T, true);
                    // Сумма не зависит от порядка экземпляров: он у PCG может быть любым.
                    const FVector P = T.GetLocation(), Z = T.GetScale3D();
                    const FRotator R = T.Rotator();
                    const int64 V[] = {FMath::RoundToInt64(P.X), FMath::RoundToInt64(P.Y), FMath::RoundToInt64(P.Z), FMath::RoundToInt64(FRotator::ClampAxis(R.Yaw + .25f) * 2), FMath::RoundToInt64(Z.X * 100)};
                    ++S.Key;
                    S.Value += FCrc::MemCrc32(V, sizeof(V));
                }
            });
            int32 Lights = 0, Decals = 0;
            It->ForEachComponent<ULightComponent>(false, [&](const ULightComponent*) { ++Lights; });
            It->ForEachComponent<UDecalComponent>(false, [&](const UDecalComponent*) { ++Decals; });
            Sum.KeySort(TLess<FString>());
            for (const auto& Pair : Sum) Out.Add(FString::Printf(TEXT("%02d_%02d %s %d %08x"), Tile.X, Tile.Y, *Pair.Key, Pair.Value.Key, Pair.Value.Value));
            Out.Add(FString::Printf(TEXT("%02d_%02d lights %d decals %d"), Tile.X, Tile.Y, Lights, Decals));
            TMap<FName, int32> Why = Env->Rejected;
            Why.KeySort(FNameLexicalLess());
            for (const auto& Pair : Why) Out.Add(FString::Printf(TEXT("%02d_%02d rejected %s %d"), Tile.X, Tile.Y, *Pair.Key.ToString(), Pair.Value));
        }
        return Out;
    }
    void Visit()
    {
        if (!Stops.IsValidIndex(At))
        {
            FFileHelper::SaveStringToFile(MapState, *(MapFile + TEXT(".state.txt")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
            FFileHelper::SaveStringToFile(MapBase, *(MapFile + TEXT(".base.txt")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
            FFileHelper::SaveStringToFile(MapPoints, *(MapFile + TEXT(".points.txt")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
            Say(true, FString::Printf(TEXT("обход карты: мест %d"), Stops.Num()));
            Finish();
            return;
        }
        FVector2D Corner;
        double Side = 0;
        int32 Num = 0;
        AObolonCity::GetCells(Corner, Side, Num);
        const FVector2D Mid = (Corner + (FVector2D(Stops[At]) + FVector2D(.5, .5)) * Side); // метры
        FVector2D Spot = Mid;
        bool bFound = false;
        for (int32 R = 0; R < 90 && !bFound; R += 3)
            for (int32 A = 0; A < 16 && !bFound; ++A)
            {
                const FVector2D Q = Mid + FVector2D(FMath::Cos(A * PI / 8), FMath::Sin(A * PI / 8)) * R;
                if (City->Allows(Q)) { Spot = Q; bFound = true; }
            }
        City->PlaceOnFoot(Me(), Spot, 0);
        Step = EStep::Map;
        Clock = 0;
    }
    int32 Existing(FIntPoint Mid) const
    {
        int32 N = 0;
        for (int32 J = -1; J < 2; ++J) for (int32 I = -1; I < 2; ++I)
            N += FPaths::FileExists(FPaths::ProjectContentDir() / FString::Printf(TEXT("Obolon/Cells/c%02d_%02d.bin"), Mid.X + I, Mid.Y + J));
        return N;
    }
    int32 Built(FIntPoint Mid) const
    {
        int32 N = 0;
        for (TActorIterator<AObolonCell> It(GetTickableGameObjectWorld()); It; ++It)
            if (const UObolonCellEnvironment* Env = It->FindComponentByClass<UObolonCellEnvironment>())
                N += FMath::Abs(Env->GetTile().X - Mid.X) < 2 && FMath::Abs(Env->GetTile().Y - Mid.Y) < 2 && Env->IsComplete();
        return N;
    }
    /** Сама ячейка города: треугольники, коллизия, схематичные предметы, декали износа. Любое расхождение загрузки видно по этим строкам. */
    static FString Base(const AObolonCell& Cell)
    {
        FString Out;
        // Земля и дома ячейки, затем здания слоя Sites: у них свои меши, в порядке постановки.
        int32 Number = 0;
        Cell.ForEachComponent<UProceduralMeshComponent>(false, [&](UProceduralMeshComponent* Mesh)
        {
        const FString Which = Mesh == Cell.Surface ? TEXT("base") : FString::Printf(TEXT("walls%d"), Number++);
        for (int32 K = 0; K < Mesh->GetNumSections(); ++K)
        {
            const FProcMeshSection* S = Mesh->GetProcMeshSection(K);
            if (!S || S->ProcVertexBuffer.IsEmpty()) continue;
            uint32 Crc = FCrc::MemCrc32(S->ProcIndexBuffer.GetData(), S->ProcIndexBuffer.Num() * sizeof(uint32));
            for (const FProcMeshVertex& V : S->ProcVertexBuffer)
            {
                const double D[] = {V.Position.X, V.Position.Y, V.Position.Z, V.Normal.X, V.Normal.Y, V.Normal.Z, V.UV0.X, V.UV0.Y, double(V.Color.DWColor())};
                Crc = FCrc::MemCrc32(D, sizeof(D), Crc);
            }
            // У динамической копии имя с номером, который каждый раз другой: сравнивается материал, с которого она сделана.
            const UMaterialInterface* Look = Mesh->GetMaterial(K);
            if (const auto* Copy = Cast<UMaterialInstanceDynamic>(Look)) Look = Copy->Parent;
            Out += FString::Printf(TEXT("%02d_%02d %s section %d %d %d %08x %d %s\n"), Cell.TileX, Cell.TileY, *Which, K, S->ProcVertexBuffer.Num(), S->ProcIndexBuffer.Num() / 3, Crc, S->bEnableCollision, *GetNameSafe(Look));
        }
        int32 Solid = 0;
        if (const UBodySetup* Body = Mesh->GetBodySetup()) for (const auto& T : Body->TriMeshGeometries) Solid += T ? T->Elements().GetNumTriangles() : 0;
        Out += FString::Printf(TEXT("%02d_%02d %s collision %d bounds %s\n"), Cell.TileX, Cell.TileY, *Which, Solid, *Mesh->Bounds.BoxExtent.ToCompactString());
        });
        TArray<FString> Rows;
        Cell.ForEachComponent<UInstancedStaticMeshComponent>(false, [&](const UInstancedStaticMeshComponent* C)
        {
            if (C->ComponentTags.IsEmpty() || !C->ComponentTags[0].ToString().StartsWith(TEXT("RGB_"))) return;
            uint32 Crc = 0;
            for (int32 K = 0; K < C->GetInstanceCount(); ++K)
            {
                FTransform T;
                C->GetInstanceTransform(K, T, true);
                const FVector P = T.GetLocation(), Z = T.GetScale3D();
                const int64 V[] = {FMath::RoundToInt64(P.X * 10), FMath::RoundToInt64(P.Y * 10), FMath::RoundToInt64(P.Z * 10), FMath::RoundToInt64(T.Rotator().Yaw * 10), FMath::RoundToInt64(Z.X * 1000), FMath::RoundToInt64(Z.Y * 1000), FMath::RoundToInt64(Z.Z * 1000)};
                Crc = FCrc::MemCrc32(V, sizeof(V), Crc);
            }
            FLinearColor Tint = FLinearColor::Black;
            if (const UMaterialInterface* M = C->GetMaterial(0)) M->GetVectorParameterValue(FName(TEXT("Tint")), Tint);
            Rows.Add(FString::Printf(TEXT("%02d_%02d base prop %s %s %d %08x %s %s %d %d"), Cell.TileX, Cell.TileY, *C->ComponentTags[0].ToString(), *GetNameSafe(C->GetStaticMesh()), C->GetInstanceCount(), Crc, *Tint.ToFColor(true).ToHex(), *C->GetCollisionProfileName().ToString(), int32(C->GetCollisionEnabled()), C->InstanceBodies.Num()));
        });
        Cell.ForEachComponent<UDecalComponent>(false, [&](const UDecalComponent* C)
        {
            Rows.Add(FString::Printf(TEXT("%02d_%02d base decal %s %s %s %s"), Cell.TileX, Cell.TileY, *C->GetComponentLocation().ToCompactString(), *C->GetComponentRotation().ToCompactString(), *C->DecalSize.ToCompactString(), *C->DecalColor.ToString()));
        });
        Rows.Sort();
        return Out + (Rows.Num() ? FString::Join(Rows, TEXT("\n")) + TEXT("\n") : FString());
    }
    void Record(FIntPoint Tile)
    {
        const TArray<FString> Rows = State(Tile);
        for (const FString& Row : Rows) MapState += Row + TEXT("\n");
        for (TActorIterator<AObolonCell> It(GetTickableGameObjectWorld()); It; ++It) if (It->TileX == Tile.X && It->TileY == Tile.Y) MapBase += Base(**It);
        for (TActorIterator<AObolonCell> It(GetTickableGameObjectWorld()); It; ++It)
        {
            const UObolonCellEnvironment* Env = It->FindComponentByClass<UObolonCellEnvironment>();
            if (!Env || Env->GetTile() != Tile) continue;
            It->ForEachComponent<UInstancedStaticMeshComponent>(false, [&](const UInstancedStaticMeshComponent* C)
            {
                if (!C->GetStaticMesh() || !C->GetStaticMesh()->GetPathName().StartsWith(TEXT("/Game/Obolon/"))) return;
                const FString Name = C->GetStaticMesh()->GetName();
                for (int32 K = 0; K < C->GetInstanceCount(); ++K)
                {
                    FTransform T;
                    C->GetInstanceTransform(K, T, true);
                    const FVector P = T.GetLocation();
                    MapPoints += FString::Printf(TEXT("%d %d %s %.0f %.0f %.0f %.0f %.2f\n"), Tile.X, Tile.Y, *Name, P.X, P.Y, P.Z, T.Rotator().Yaw, T.GetScale3D().X);
                }
            });
        }
    }
    FString Around() const
    {
        TArray<FString> All;
        for (int32 J = 7; J <= 9; ++J) for (int32 I = 6; I <= 8; ++I) All.Append(State(FIntPoint(I, J)));
        return FString::Join(All, TEXT("\n"));
    }
    /** Сами ячейки у станции. */
    FString AroundBase() const
    {
        TArray<FString> All;
        for (TActorIterator<AObolonCell> It(GetTickableGameObjectWorld()); It; ++It) if (It->TileX >= 6 && It->TileX <= 8 && It->TileY >= 7 && It->TileY <= 9) All.Add(Base(**It));
        All.Sort();
        return FString::Join(All, TEXT("\n"));
    }
    /** На каждом месте одна ячейка, она построена, и реестр знает о ней. Пусто — всё верно. */
    FString Untidy() const
    {
        TMap<FIntPoint, int32> Seen;
        int32 Raw = 0, Unknown = 0, Twice = 0;
        const auto* Registry = UObolonWorldRegistrySubsystem::Get(GetTickableGameObjectWorld());
        for (TActorIterator<AObolonCell> It(GetTickableGameObjectWorld()); It; ++It)
        {
            const FIntPoint Tile(It->TileX, It->TileY);
            Twice += Seen.FindOrAdd(Tile)++ > 0;
            Raw += !It->IsBuilt();
            Unknown += !Registry || !Registry->IsCellLoaded(Tile);
        }
        return Seen.Num() && !Raw && !Unknown && !Twice ? FString() : FString::Printf(TEXT("ячеек %d, двойных %d, недостроенных %d, неизвестных реестру %d"), Seen.Num(), Twice, Raw, Unknown);
    }
    bool Settled() const
    {
        if (City->IsHolding() || !City->IsEnvironmentReady()) return false;
        for (TActorIterator<AObolonCell> It(GetTickableGameObjectWorld()); It; ++It)
            if (const UObolonCellEnvironment* Env = It->FindComponentByClass<UObolonCellEnvironment>(); Env && Env->IsBusy()) return false;
        return true;
    }

    void Finish()
    {
        Report.Add(FString::Printf(TEXT("ИТОГ  ошибок %d, строк %d"), Fails, Report.Num()));
        FFileHelper::SaveStringArrayToFile(Report, *OutFile, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
        Step = EStep::Done;
        FPlatformMisc::RequestExit(false);
    }

    void Begin()
    {
        if (!Routes.IsValidIndex(At)) { Finish(); return; }
        const FRoute& R = Routes[At];
        const FVector2D To = FVector2D(R.P[1] - R.P[0]);
        City->PlaceOnFoot(Me(), FVector2D(R.P[0]) / 100, FMath::RadiansToDegrees(FMath::Atan2(To.Y, To.X)));
        Next = 1; Jumps = 0; Stuck = Air = MaxAir = MaxStuck = 0; MaxRise = MaxOff = 0; Clock = 0; Low = MAX_dbl; Where.Reset();
        Step = EStep::Stand;
    }

    void End(bool bOk, const FString& Why)
    {
        Key(EKeys::W, false);
        Key(EKeys::LeftShift, false);
        const FRoute& R = Routes[At];
        const FVector L = Me()->GetActorLocation() / 100;
        // На улице игрок переступает настоящие бордюры, в переходе любой скачок выше 9 см за кадр — дефект.
        bOk &= Jumps == 0 && MaxAir < .35f && MaxRise < (R.Mode == TEXT("over") ? 20 : 9);
        Say(bOk, FString::Printf(TEXT("%s [%s] %s: %.1f с, низ %.2f м, рывок по высоте %.1f см, отрыв от пола %.2f с, задержка %.1f с, от расчётной высоты до %.0f см, телепортов %d, конец (%.1f, %.1f, %.2f)%s"),
            *R.Name, *R.Mode, *Why, Clock, Low / 100, MaxRise, MaxAir, MaxStuck, MaxOff, Jumps, L.X, L.Y, Feet() / 100, *Where));
        ++At;
        Begin();
    }

    virtual void Tick(float Dt) override
    {
        UWorld* W = GetTickableGameObjectWorld();
        if (!W) return;
        Clock += Dt;
        if (Step == EStep::Start)
        {
            PC = W->GetFirstPlayerController();
            City = AObolonCity::Get(W);
            if (!PC.IsValid() || !Me() || !City.IsValid() || City->IsHolding() || W->GetTimeSeconds() < 3) return;
            if (!Load()) { UE_LOG(LogTemp, Error, TEXT("ObolonPass: no routes or no -PassOut")); Step = EStep::Done; FPlatformMisc::RequestExit(false); return; }
            if (Stops.Num()) { Visit(); return; }
            if (Routes.Num()) { Begin(); return; }
            City->PlaceOnFoot(Me(), FVector2D(20, -48), 0);
            Step = EStep::Back; Clock = 0;
            return;
        }
        if (Step == EStep::Map)
        {
            // Игрок при этом может висеть над водой или за краем карты: стоять ему не нужно.
            // Ждём, пока все существующие ячейки квадрата построены целиком. Время настоящее: игровое при -benchmark идёт быстрее загрузки.
            if (!Since) Since = FPlatformTime::Seconds();
            const bool bLate = FPlatformTime::Seconds() - Since > 20;
            if (!bLate && (Clock < 1.2f || Built(Stops[At]) < Existing(Stops[At]))) return;
            if (bLate) Say(false, FString::Printf(TEXT("квадрат %d %d: построено %d ячеек из %d за 20 с"), Stops[At].X, Stops[At].Y, Built(Stops[At]), Existing(Stops[At])));
            Since = 0;
            if (bLate && Fails > 1) { Say(false, TEXT("обход прерван: два квадрата подряд не построены")); Finish(); return; }
            for (int32 J = -1; J < 2; ++J) for (int32 I = -1; I < 2; ++I) Record(Stops[At] + FIntPoint(I, J));
            ++At;
            Visit();
            return;
        }
        if (Step == EStep::Away)
        {
            // Уходы 4–6: обратно через 2, 10 и 30 кадров, когда старые ячейки ещё разбираются, а новые не построены.
            const float Hurry[] = {.03f, .16f, .5f};
            if (Cycle > 3 ? Clock < Hurry[Cycle - 4] : Clock < 1.5f || !Settled()) return;
            if (Cycle <= 3 && !Around().IsEmpty()) { Say(false, FString::Printf(TEXT("уход %d: ячейки станции не выгрузились"), Cycle)); Finish(); return; }
            City->PlaceOnFoot(Me(), FVector2D(20, -48), 0);
            Step = EStep::Back; Clock = 0;
            return;
        }
        if (Step == EStep::Back)
        {
            if (Clock < 2.5f || !Settled()) return;
            const FString Now = Around();
            int32 Lines = 1;
            for (TCHAR C : Now) Lines += C == '\n';
            if (!StateFile.IsEmpty())
            {
                FFileHelper::SaveStringToFile(Now, *StateFile, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
                Say(!Now.IsEmpty(), FString::Printf(TEXT("состав слоя записан, строк %d"), Lines));
                if (!bCycles) { Finish(); return; }
            }
            const FString Cells = AroundBase(), Wrong = Untidy();
            if (Before.IsEmpty()) { Before = Now; BeforeCells = Cells; }
            else
            {
                const bool bSame = Now == Before && Cells == BeforeCells && Wrong.IsEmpty();
                Say(bSame, FString::Printf(TEXT("возврат %d%s: девять ячеек у станции и их слой %s, строк %d%s%s"), Cycle, Cycle > 3 ? TEXT(", не дожидаясь загрузки") : TEXT(""), bSame ? TEXT("те же") : TEXT("ИЗМЕНИЛИСЬ"), Lines, Wrong.IsEmpty() ? TEXT("") : TEXT("; "), *Wrong));
            }
            if (++Cycle > 6) { Finish(); return; }
            // Самое дальнее из мест города: ячейки станции должны выгрузиться.
            double Far = 0;
            FVector2D To = City->GetPlaces()[0];
            for (const FVector2D& P : City->GetPlaces()) if (P.Size() > Far) { Far = P.Size(); To = P; }
            City->PlaceOnFoot(Me(), To, 0);
            Step = EStep::Away; Clock = 0;
            return;
        }

        const FRoute& R = Routes[At];
        AObolonCharacter* Who = Me();
        const FVector L = Who->GetActorLocation();
        if (Step == EStep::Stand)
        {
            if (Clock > 20) { End(false, TEXT("место старта не загрузилось")); return; }
            if (Clock < .4f || City->IsHolding() || !Who->GetCharacterMovement()->IsMovingOnGround()) return;
            Step = EStep::Walk; Clock = 0; LastL = L; LastZ = L.Z; Best = MAX_dbl;
            Key(EKeys::W, true);
            if (R.Mode == TEXT("sprint")) Key(EKeys::LeftShift, true);
            return;
        }
        // Walk
        const FVector To = R.P[Next];
        const FVector2D Dir = FVector2D(To - L);
        PC->SetControlRotation(FRotator(0, FMath::RadiansToDegrees(FMath::Atan2(Dir.Y, Dir.X)), 0));
        const double Rise = FMath::Abs(L.Z - LastZ);
        if (Rise > MaxRise) { MaxRise = Rise; if (Rise > 6) Where = FString::Printf(TEXT(", рывок в (%.1f, %.1f)"), L.X / 100, L.Y / 100); }
        if (FVector::Dist2D(L, LastL) > 60) ++Jumps;
        LastL = L; LastZ = L.Z;
        Low = FMath::Min(Low, Feet());
        Air = Who->GetCharacterMovement()->IsFalling() ? Air + Dt : 0;
        MaxAir = FMath::Max(MaxAir, Air);
        const double Left = Dir.Size();
        if (Left < Best - 2) { Best = Left; Stuck = 0; } else Stuck += Dt;
        MaxStuck = FMath::Max(MaxStuck, Stuck);
        if (R.Mode == TEXT("over"))
        {
            const double Off = Feet() - City->GroundZ(FVector2D(L) / 100);
            MaxOff = FMath::Max(MaxOff, FMath::Abs(Off));
            if (Off < -40) { End(false, TEXT("провалился с улицы")); return; }
        }
        if (Left < 28)
        {
            const double Off = FMath::Abs(Feet() - To.Z);
            MaxOff = FMath::Max(MaxOff, Off);
            if (Off > 30) { End(false, FString::Printf(TEXT("точка %d не на своей высоте: %.0f см"), Next, Off)); return; }
            if (++Next >= R.P.Num()) { End(R.Mode != TEXT("stop"), R.Mode == TEXT("stop") ? TEXT("решётка пропустила игрока") : TEXT("дошёл")); return; }
            Best = MAX_dbl; Stuck = 0;
            return;
        }
        if (Stuck > 1.6f)
        {
            const bool bGate = R.Mode == TEXT("stop") && Next == R.P.Num() - 1;
            End(bGate, bGate ? TEXT("остановлен решёткой") : *FString::Printf(TEXT("застрял перед точкой %d"), Next));
        }
    }
};
FObolonPass GObolonPass;
}
