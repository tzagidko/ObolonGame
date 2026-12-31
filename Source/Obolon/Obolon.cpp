#include "Obolon.h"
#include "ObolonCharacter.h"
#include "ObolonDaylight.h"
#include "ObolonSky.h"
#include "ObolonEnvironment.h"
#include "ObolonExplore.h"
#include "ObolonGuide.h"
#include "ObolonHome.h"
#include "ObolonInteract.h"
#include "ObolonInterior.h"
#include "ObolonLandmarks.h"
#include "ObolonMenu.h"
#include "ObolonPreload.h"
#include "ObolonMount.h"
#include "ObolonMountComponent.h"
#include "ObolonProbe.h"
#include "ObolonStats.h"
#include "ObolonWeapon.h"
#include "ObolonWorldRegistrySubsystem.h"
#include "ProceduralMeshComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/SplineComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Data/PCGPointData.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/StaticMesh.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "MaterialDomain.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialParameterCollection.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Components/DecalComponent.h"
#include "Algo/BinarySearch.h"
#include "Serialization/MemoryReader.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/PackageName.h"
#include "DrawDebugHelpers.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMemory.h"
#include "HAL/PlatformTime.h"
#include "NavigationInvokerComponent.h"
#include "Modules/ModuleManager.h"
#include "TimerManager.h"
IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl,Obolon,"Obolon");

namespace
{
    FString CityPath(const FString& P){return FPaths::ProjectContentDir()/TEXT("Obolon")/P;}
    // -ObolonCells=<папка> подменяет Content/Obolon/Cells (проверка новой генерации без замены рабочих ячеек).
    FString CellsDir()
    {
        static const FString Dir=[]{FString D;return FParse::Value(FCommandLine::Get(),TEXT("ObolonCells="),D)?D:CityPath(TEXT("Cells"));}();
        return Dir;
    }
    FString TileFile(int32 X,int32 Y){return CellsDir()/FString::Printf(TEXT("c%02d_%02d.bin"),X,Y);}
    // Карта Ink: план 1:2. Размеры заданы генератором, см. Docs/Pipeline.md.
    constexpr float Yaws[]={-89,-89,-89,-89,90,52,0,91,1}; // куда смотреть в каждой из девяти точек
    constexpr double GridX=-1312,GridY=-1412,GridStep=.75,CellSide=168;
    FVector OriginOf(int32 X,int32 Y){return FVector((GridX+CellSide*(X+.5))*100,(GridY+CellSide*(Y+.5))*100,0);}
    // Этап 1: сначала экземпляр MI_<имя> с параметрами износа, потом сам M_<имя> (Docs/Art/MaterialSystem.md).
    UMaterialInterface* FindMaterial(const TCHAR* Name)
    {
        for(const TCHAR* Prefix:{TEXT("MI_"),TEXT("M_")})
        {
            // Сначала спрашивает, есть ли файл: попытка прочитать то, чего нет, останавливает кадр.
            const FString Path=FString::Printf(TEXT("/Game/CityMaterials/%s%s"),Prefix,Name);
            if(!FindPackage(nullptr,*Path)&&!FPackageName::DoesPackageExist(Path))continue;
            if(UMaterialInterface* M=LoadObject<UMaterialInterface>(nullptr,*(Path+TEXT(".")+Prefix+Name),nullptr,LOAD_NoWarn|LOAD_Quiet))return M;
        }
        return nullptr;
    }
    UMaterialInterface* FindMaterial(const TCHAR* Name,AObolonCity* City){return City?City->Material(Name):FindMaterial(Name);}
    UMaterialInterface* Mat(int Slot,AObolonCity* City=nullptr)
    {
        // Слот 7 — простые стены и крыши. Без M_Walls они, как раньше, в M_Solid.
        static const TCHAR* Names[]={TEXT("Solid"),TEXT("River"),TEXT("Panels"),TEXT("Glass"),TEXT("ObolonAsphaltClean"),TEXT("Signs"),TEXT("Solid"),TEXT("Walls"),TEXT("P01"),TEXT("P02"),TEXT("P03"),TEXT("P04"),TEXT("P05"),TEXT("P06"),TEXT("P07"),TEXT("Tint"),
            TEXT("Walls"),TEXT("Gilding"),TEXT("Light"),TEXT("Lettering"),TEXT("Detail"),TEXT("Night"),TEXT("Walls"),
            TEXT("Church_Wall_Aged"),TEXT("Church_Wall_Damaged"),TEXT("Church_Gold_Weathered"),TEXT("Church_Roof_Oxidized"),TEXT("Church_Stone"),TEXT("Church_Window"),TEXT("Church_Metal"),TEXT("Church_Door"),TEXT("Church_Stone")}; // 16–31 — слой Sites (ObolonLandmarks.h)
        UMaterialInterface* M=FindMaterial(Names[Slot],City);
        if(!M&&Slot==4)M=FindMaterial(TEXT("Asphalt"),City); // до Tools/UE_RoadMaterials.py — материал этапа 1
        if(!M&&(Slot==7||Slot>15))M=FindMaterial(TEXT("Solid"),City);
        return M?M:UMaterial::GetDefaultMaterial(MD_Surface);
    }
    UStaticMesh* Primitive(int Type)
    {
        static const TCHAR* Names[]={TEXT("Cube"),TEXT("Cylinder"),TEXT("Sphere")};
        FString Path=FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"),Names[Type],Names[Type]);
        return LoadObject<UStaticMesh>(nullptr,*Path);
    }
    TArray<FVector2D> ReadPoints(const TCHAR* File)
    {
        TArray<FString> Rows;TArray<FVector2D> Result;
        FFileHelper::LoadFileToStringArray(Rows,*CityPath(FString(TEXT("Runtime/"))+File));
        for(const auto& Row:Rows)
        {
            FString X,Y;
            if(Row.Split(TEXT(" "),&X,&Y))Result.Emplace(FCString::Atod(*X),FCString::Atod(*Y));
        }
        return Result;
    }
    template<class T> T* AddComp(AActor* Owner,USceneComponent* Parent)
    {
        T* C=NewObject<T>(Owner);
        Owner->AddInstanceComponent(C);
        C->SetupAttachment(Parent);
        C->SetMobility(EComponentMobility::Movable);
        return C;
    }
    UMaterialInstanceDynamic* Tinted(UObject* Outer,uint32 RGB)
    {
        auto* Dyn=UMaterialInstanceDynamic::Create(Mat(15),Outer);
        Dyn->SetVectorParameterValue(TEXT("Tint"),FLinearColor::FromSRGBColor(FColor((RGB>>16)&255,(RGB>>8)&255,RGB&255)));
        return Dyn;
    }
    void Colour(UMeshComponent* C,uint32 RGB){C->SetMaterial(0,Tinted(C,RGB));}

    // Движок создаёт картинку меша целиком за один кадр: триста тысяч вершин храма — это 23 мс.
    constexpr int32 WallVertices=24000;
    /** Делит секцию на куски не больше WallVertices вершин. Вызывается в фоновой задаче. */
    void SplitSection(FProcMeshSection&& In,TArray<FProcMeshSection>& Out)
    {
        if(In.ProcVertexBuffer.Num()<=WallVertices){Out.Add(MoveTemp(In));return;}
        TArray<int32> New;
        int32 First=Out.Num();
        for(int32 U=0;U+3<=In.ProcIndexBuffer.Num();U+=3)
        {
            if(Out.Num()==First||Out.Last().ProcVertexBuffer.Num()>WallVertices-3)
            {
                New.Init(INDEX_NONE,In.ProcVertexBuffer.Num());
                Out.AddDefaulted_GetRef().bEnableCollision=In.bEnableCollision;
            }
            FProcMeshSection& Part=Out.Last();
            for(int32 T=0;T<3;++T)
            {
                const uint32 Old=In.ProcIndexBuffer[U+T];
                if(New[Old]==INDEX_NONE)
                {
                    New[Old]=Part.ProcVertexBuffer.Add(In.ProcVertexBuffer[Old]);
                    Part.SectionLocalBox+=In.ProcVertexBuffer[Old].Position;
                }
                Part.ProcIndexBuffer.Add(New[Old]);
            }
        }
    }
}

/** Ячейка, прочитанная и разобранная. Собирается в фоновой задаче, поэтому объектов движка здесь нет. */
struct FObolonCellData
{
    struct FPart{int32 Slot=0;FProcMeshSection Mesh;};
    struct FWear{FVector Where,Size;FRotator Rot;FLinearColor Look;int32 Order=0;};
    struct FBatch{uint32 Key=0;TArray<FTransform> At;}; // RGB | форма << 24
    struct FLine{uint32 Id=0;float Width=0;TArray<FVector> P;};
    FIntPoint Tile=FIntPoint::ZeroValue;
    TArray<FPart> Parts;
    TArray<TArray<FPart>> Walls; // здания слоя Sites: каждая группа — отдельный меш, за кадр ставится один
    TArray<FWear> Wear;
    TArray<FBatch> Batches;
    TArray<FLine> Lines;
    TSharedPtr<ObolonEnv::FCell> Layer;
};

namespace
{
    // Этап 1: декали износа (атлас T_Decals). Место берётся из треугольников самой ячейки, то есть из данных генератора.
    // На ячейку не больше 2 декалей на слот фасада, 3 на простые стены. На дорогах декалей нет (этап 3).
    void WearDecals(FObolonCellData& Cell,const FObolonGround* City,int32 Slot,const TArray<FVector>& P,const TArray<int32>& Tris,const TArray<FVector2D>& UV,const TArray<FColor>& Col,const FVector& Origin)
    {
        // Этап 3: на дороги декали не ложатся — асфальт чистый и одинаковый (M_ObolonAsphaltClean, Docs/Roads/RoadMaterials.md).
        if(!(Slot==2||Slot==7||(Slot>=8&&Slot<=14)))return;
        TArray<double> Sum; double Total=0;
        for(int32 I=0;I+3<=Tris.Num();I+=3)
        {
            const FVector N=FVector::CrossProduct(P[Tris[I+1]]-P[Tris[I]],P[Tris[I+2]]-P[Tris[I]]);
            if(FMath::Abs(N.GetSafeNormal().Z)<.3)Total+=N.Size()*.5; // крыши не берём
            Sum.Add(Total);
        }
        const int32 Count=FMath::Min(Slot==7?3:2,FMath::RoundToInt32(Total/4.0e6));
        if(Count<=0)return;
        FRandomStream Rng(int32(HashCombine(GetTypeHash(Cell.Tile),uint32(Slot)*7919u)));
        static const int32 WallTiles[]={0,1,2,3,4,5,6,9,15};
        for(int32 K=0;K<Count;++K)
        {
            const int32 I=FMath::Min(Sum.Num()-1,int32(Algo::LowerBound(Sum,Rng.FRand()*Total)))*3;
            FVector Where; FRotator Rot; float HalfY=0,HalfZ=0; int32 Look=0;
            const FVector& A=P[Tris[I]]; const FVector& B=P[Tris[I+1]]; const FVector& C=P[Tris[I+2]];
            float U=Rng.FRand(),V=Rng.FRand();
            if(U+V>1){U=1-U;V=1-V;}
            Where=A+(B-A)*U+(C-A)*V;
            Rot=FRotationMatrix::MakeFromXZ(-FVector::CrossProduct(B-A,C-A).GetSafeNormal(),FVector::UpVector).Rotator();
            HalfY=Rng.FRandRange(60.f,150.f); HalfZ=Rng.FRandRange(60.f,170.f);
            Look=WallTiles[Rng.RandHelper(UE_ARRAY_COUNT(WallTiles))];
            // Граффити только у земли: на высоте человека над сеткой высот.
            const double Ground=City?City->Z(FVector2D(Where+Origin)/100):Where.Z+Origin.Z;
            if(Where.Z+Origin.Z-Ground<260&&Rng.FRand()<.45){Look=Rng.FRand()<.6f?7:8;Where.Z=Ground-Origin.Z+Rng.FRandRange(120.f,170.f);HalfZ=FMath::Min(HalfZ,100.f);}
            auto& D=Cell.Wear.AddDefaulted_GetRef();
            D.Where=Where; D.Rot=Rot; D.Size=FVector(30.f,HalfY,HalfZ);
            D.Look=FLinearColor(Look/15.f,Rng.FRandRange(.3f,.7f),0,Rng.FRandRange(.75f,1.f));
            D.Order=0;
        }
    }

    struct FReplaced{TMap<uint32,TArray<FIntPoint>> Tris;TSet<uint32> Instances;}; // слот -> [первый, последний) треугольник по возрастанию
    FReplaced ReadReplaced(int32 I,int32 J,const TArray<uint8>& Cell)
    {
        FReplaced Out;
        TArray<uint8> Bytes;
        if(!ObolonInt::IsOn()||!FFileHelper::LoadFileToArray(Bytes,*ObolonInt::DataPath(FString::Printf(TEXT("Cells/r%02d_%02d.bin"),I,J)),FILEREAD_Silent))return Out;
        FMemoryReader R(Bytes);
        uint32 Magic=0,Size=0,Crc=0,N=0,K=0;
        R<<Magic<<Size<<Crc<<N;
        if(Magic!=0x3152424F||Size!=uint32(Cell.Num())||Crc!=FCrc::MemCrc32(Cell.GetData(),Cell.Num()))
        {
            UE_LOG(LogTemp,Warning,TEXT("r%02d_%02d.bin was made for another cell file, buildings of stage 2 are not replaced"),I,J);
            return Out;
        }
        for(uint32 U=0;U<N&&!R.IsError();++U){uint32 Slot=0,From=0,To=0;R<<Slot<<From<<To;Out.Tris.FindOrAdd(Slot).Emplace(From,To);}
        R<<K;
        for(uint32 U=0;U<K&&!R.IsError();++U){uint32 Id=0;R<<Id;Out.Instances.Add(Id);}
        return Out;
    }

    /** Читает и разбирает файл ячейки. Работает в любом потоке; Ground может быть пустым (ячейка в редакторе без города). */
    TSharedPtr<FObolonCellData> ReadCell(int32 TileX,int32 TileY,const FObolonGround* Ground,bool bLayer,bool bLines)
    {
        TRACE_CPUPROFILER_EVENT_SCOPE(ObCell_Read);
        const FString File=TileFile(TileX,TileY);
        TArray<uint8> Data;
        if(!FFileHelper::LoadFileToArray(Data,*File))return nullptr;
        auto Bad=[&File]{UE_LOG(LogTemp,Error,TEXT("%s: damaged cell"),*File);return TSharedPtr<FObolonCellData>();};
        FMemoryReader R(Data);
        uint32 Magic=0,N=0,K=0,S=0; int32 I=0,J=0;
        R<<Magic<<I<<J<<N<<K<<S;
        if(Magic!=0x314C424F || I!=TileX || J!=TileY || N>15 || K>200000 || S>20000)return Bad();
        const FVector O=OriginOf(I,J);
        auto Out=MakeShared<FObolonCellData>();
        Out->Tile=FIntPoint(I,J);
        // Слой окружения (Docs/Art/EnvironmentPCG.md): предметы, спуски, растения. Сам файл ячейки он не меняет.
        const TSharedPtr<ObolonEnv::FCell> Layer=bLayer?ObolonEnv::LoadCell(I,J,Data):nullptr;
        Out->Layer=Layer;
        // Дома, которые этап 2 заменил своими моделями: их треугольники и предметы не строятся (Docs/Interiors/BuildingAccess.md).
        FReplaced Gone=bLayer?ReadReplaced(I,J,Data):FReplaced();
        // Здания из Ink 0.6 (Docs/Art/Landmarks06.md): вместо старых коробок, исходный файл ячейки тоже не меняется.
        const TSharedPtr<ObolonSites::FCell> Site=ObolonSites::LoadCell(I,J,Data,O);
        if(Site)
        {
            Gone.Instances.Append(Site->Instances);
            if(Layer)ObolonSites::Clear(*Site,*Layer,Out->Tile);
        }
        auto Point=[&](){float X=0,Y=0,Z=0; R<<X<<Y<<Z;return FVector(X*100.,Y*100.,Z*100.)-O;};
        for(uint32 Section=0;Section<N;++Section)
        {
            uint32 Slot=0,V=0,L=0; R<<Slot<<V<<L;
            if(Slot>14 || V>2000000 || L>6000000 || L%3 || R.TotalSize()-R.Tell()<24LL*V+4LL*L)return Bad();
            TArray<FVector> P,Normals;TArray<FVector2D> UV;TArray<FColor> C;TArray<int32> Tris;
            P.Reserve(V);Normals.SetNumZeroed(V);UV.Reserve(V);C.Reserve(V);Tris.Reserve(L);
            for(uint32 U=0;U<V;++U)
            {
                P.Add(Point()); float X=0,Y=0; uint8 A=0,B=0,D=0,E=0;R<<X<<Y<<A<<B<<D<<E;
                UV.Emplace(X,Y); C.Add(FLinearColor::FromSRGBColor(FColor(A,B,D,E)).ToFColor(false));
            }
            const TArray<FIntPoint>* Cut=Gone.Tris.Find(Slot);
            int32 NextCut=0;
            // Стены под слоем Sites остаются в списке до расчёта декалей износа, чтобы декали остальных домов ячейки не сдвинулись.
            const TArray<FIntPoint>* Old=Site?Site->Tris.Find(Slot):nullptr;
            int32 NextOld=0,NextDrop=0;
            TArray<int32> Drop;
            for(uint32 U=0;U<L;U+=3)
            {
                uint32 A=0,B=0,D=0;R<<A<<B<<D;if(A>=V||B>=V||D>=V)return Bad();
                if(Cut)
                {
                    while(NextCut<Cut->Num()&&int32(U/3)>=(*Cut)[NextCut].Y)++NextCut;
                    if(NextCut<Cut->Num()&&int32(U/3)>=(*Cut)[NextCut].X)continue;
                }
                if(Old)
                {
                    while(NextOld<Old->Num()&&int32(U/3)>=(*Old)[NextOld].Y)++NextOld;
                    if(NextOld<Old->Num()&&int32(U/3)>=(*Old)[NextOld].X)
                    {
                        if(Slot==5)continue; // вывески: декалей на них нет, а их список ниже может перестроить ObolonEnv::Cut
                        Drop.Add(Tris.Num());
                    }
                }
                FVector Face=FVector::CrossProduct(P[B]-P[A],P[D]-P[A]).GetSafeNormal();
                Normals[A]+=Face;Normals[B]+=Face;Normals[D]+=Face;
                Tris.Add(A);Tris.Add(D);Tris.Add(B);
            }
            // Проёмы спусков: дырка и в картинке, и в коллизии (она строится из этой же секции).
            if(Layer&&(Slot==0||Slot>=4&&Slot<=6)&&ObolonEnv::Cut(O,P,UV,C,Tris,Slot==5)>0)
            {
                Normals.Reset();Normals.SetNumZeroed(P.Num());
                for(int32 U=0;U<Tris.Num();U+=3)
                {
                    const FVector Face=FVector::CrossProduct(P[Tris[U+2]]-P[Tris[U]],P[Tris[U+1]]-P[Tris[U]]).GetSafeNormal();
                    for(int32 T=0;T<3;++T)Normals[Tris[U+T]]+=Face;
                }
            }
            for(auto& NN:Normals)if(!NN.Normalize())NN=FVector::UpVector;
            // То же, что делает UProceduralMeshComponent::CreateMeshSection, но не в игровом потоке.
            auto& Part=Out->Parts.AddDefaulted_GetRef();
            Part.Slot=Slot;
            Part.Mesh.bEnableCollision=Slot!=1 && Slot!=5 && Slot!=6;
            Part.Mesh.ProcVertexBuffer.SetNum(P.Num());
            for(int32 U=0;U<P.Num();++U)
            {
                FProcMeshVertex& Q=Part.Mesh.ProcVertexBuffer[U];
                Q.Position=P[U];Q.Normal=Normals[U];Q.UV0=UV[U];Q.Color=C[U];
                Part.Mesh.SectionLocalBox+=P[U];
            }
            Part.Mesh.ProcIndexBuffer.Reserve(Tris.Num());
            for(int32 U=0;U<Tris.Num();U+=3)
            {
                if(NextDrop<Drop.Num()&&Drop[NextDrop]==U){++NextDrop;continue;}
                const uint32 A=Tris[U],B=Tris[U+1],D=Tris[U+2];
                if(A!=B&&A!=D&&B!=D)Part.Mesh.ProcIndexBuffer.Append({A,B,D});
            }
            WearDecals(*Out,Ground,Slot,P,Tris,UV,C,O);
        }
        if(Site)
        {
            int32 Held=0;
            for(auto& New:Site->Parts)
            {
                TArray<FProcMeshSection> Pieces;
                SplitSection(MoveTemp(New.Mesh),Pieces);
                for(auto& Piece:Pieces)
                {
                    const int32 Num=Piece.ProcVertexBuffer.Num();
                    if(Out->Walls.IsEmpty()||Held+Num>WallVertices){Out->Walls.AddDefaulted();Held=0;}
                    Held+=Num;
                    auto& Part=Out->Walls.Last().AddDefaulted_GetRef();
                    Part.Slot=New.Section;
                    Part.Mesh=MoveTemp(Piece);
                }
            }
        }
        TMap<uint32,int32> Batches;
        for(uint32 U=0;U<K;++U)
        {
            const FVector P=Point();float X=0,Y=0,Z=0,Yaw0=0;uint32 RGB=0,Shape=0;R<<X<<Y<<Z<<Yaw0<<RGB<<Shape;
            if(Shape>2||R.IsError())return Bad();
            if((Layer&&Layer->Skip.Contains(U))||Gone.Instances.Contains(U))continue; // вместо схематичного предмета — меш слоя окружения
            const uint32 Key=RGB|(Shape<<24);
            int32* At=Batches.Find(Key);
            if(!At){At=&Batches.Add(Key,Out->Batches.Num());Out->Batches.AddDefaulted_GetRef().Key=Key;}
            Out->Batches[*At].At.Emplace(FRotator(0,Yaw0,0),P,FVector(X,Y,Z));
        }
        for(uint32 U=0;bLines&&U<S;++U)
        {
            uint32 Num=0;auto& L=Out->Lines.AddDefaulted_GetRef();R<<L.Id<<L.Width<<Num;
            if(Num>20000||R.IsError())return Bad();
            for(uint32 A=0;A<Num;++A)L.P.Add(Point());
        }
        return Out;
    }
}

AObolonCell::AObolonCell()
{
    Surface=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Blockout"));
    SetRootComponent(Surface);
    Surface->bUseAsyncCooking=true;
    Surface->bUseComplexAsSimpleCollision=true;
    Surface->SetCollisionProfileName(TEXT("BlockAll"));
}
void AObolonCell::Feed(TSharedPtr<FObolonCellData> Data){Source=Data;bStreamed=true;}
void AObolonCell::BeginPlay()
{
    Super::BeginPlay();
    if(bStreamed)return; // строит AObolonCity::StreamCells, частями
    if(Surface->GetNumSections()==0) Populate();
    TInlineComponentArray<UHierarchicalInstancedStaticMeshComponent*> Parts(this);
    for(auto* H:Parts)
    {
        if(!H->ComponentTags.IsEmpty())
        {
            const FString Tag=H->ComponentTags[0].ToString();
            if(Tag.StartsWith(TEXT("RGB_")))Colour(H,FCString::Atoi(*Tag.Mid(4)));
        }
    }
    Finish(MAX_dbl);
}
bool AObolonCell::Finish(double Deadline)
{
    auto* Registry=UObolonWorldRegistrySubsystem::Get(this);
    // Люди, двери и вещи ячейки разом стоили до 14 мс. Теперь — сколько успеется за кадр, остальные в следующих.
    if(bTold)return bReady=!Registry||Registry->NotifyCellLoaded(FIntPoint(TileX,TileY),Deadline);
    const FProcMeshSection* Asphalt=Surface->GetProcMeshSection(4); // в ячейке без асфальта эта секция есть, но пустая и без материала
    if(Asphalt&&Asphalt->ProcIndexBuffer.Num())Road=Surface->CreateDynamicMaterialInstance(4,Surface->GetMaterial(4));
    bTold=true;
    return bReady=!Registry||Registry->NotifyCellLoaded(FIntPoint(TileX,TileY),Deadline);
}
void AObolonCell::EndPlay(const EEndPlayReason::Type Reason)
{
    // Выгрузка ячейки: Leave сообщает о ней сам; здесь — World Partition убирает её уровень (RemovedFromWorld) или актор удалён сразу (Destroyed).
    // При закрытии карты объекты уходят вместе с миром.
    if(bTold&&(Reason==EEndPlayReason::Destroyed||Reason==EEndPlayReason::RemovedFromWorld))
        if(auto* Registry=UObolonWorldRegistrySubsystem::Get(this))Registry->NotifyCellUnloaded(FIntPoint(TileX,TileY));
    Super::EndPlay(Reason);
}
void AObolonCell::SetRain(float Share)
{
    if(Road)Road->SetScalarParameterValue(TEXT("Wet"),FMath::Lerp(1.0f,0.23f,Share));
}
void AObolonCell::Populate()
{
    // Сразу целиком: кнопка в редакторе и карта World Partition.
    if(Surface->GetNumSections()>0)return;
    bSurface=false;NextWall=NextWear=NextBatch=0;
    const AObolonCity* City=GetWorld()->IsGameWorld()?AObolonCity::Get(this):nullptr;
    const bool bLayer=GetWorld()->IsGameWorld()&&!GetWorld()->GetWorldPartition()&&ObolonEnv::IsOn();
    Source=ReadCell(TileX,TileY,City?&City->GetGround().Get():nullptr,bLayer,bExportSplines);
    Build(nullptr,MAX_dbl);
}
bool AObolonCell::Build(AObolonCity* City,double Deadline)
{
    if(!Source)return true;
    TRACE_CPUPROFILER_EVENT_SCOPE(ObCell_Build);
    FObolonCellData& Data=*Source;
    auto Late=[Deadline]{return FPlatformTime::Seconds()>=Deadline;};
    if(!bSurface)
    {
        TRACE_CPUPROFILER_EVENT_SCOPE(ObCell_Surface);
        bSurface=true;
        if(Data.Parts.Num())
        {
            // CreateMeshSection заново считает коллизию всей сетки после каждой секции. Здесь секции кладутся на место готовыми,
            // а границы, коллизия и картинка обновляются один раз — очисткой лишней пустой секции в конце.
            int32 Spare=0;
            for(const auto& Part:Data.Parts)Spare=FMath::Max(Spare,Part.Slot+1);
            Surface->SetProcMeshSection(Spare,FProcMeshSection());
            for(auto& Part:Data.Parts)
            {
                *Surface->GetProcMeshSection(Part.Slot)=MoveTemp(Part.Mesh);
                Surface->SetMaterial(Part.Slot,Mat(Part.Slot,City));
            }
            Surface->ClearMeshSection(Spare);
        }
        if(Late())return false;
    }
    while(NextWall<Data.Walls.Num())
    {
        TRACE_CPUPROFILER_EVENT_SCOPE(ObCell_Walls);
        auto& Group=Data.Walls[NextWall++];
        auto* C=AddComp<UProceduralMeshComponent>(this,Surface);
        C->bUseAsyncCooking=true;
        C->bUseComplexAsSimpleCollision=true;
        C->SetCollisionProfileName(TEXT("BlockAll"));
        C->RegisterComponent(); // пустым: коллизию заполненного меша движок считал бы сразу, в игровом потоке
        C->SetProcMeshSection(Group.Num(),FProcMeshSection());
        for(int32 K=0;K<Group.Num();++K)
        {
            *C->GetProcMeshSection(K)=MoveTemp(Group[K].Mesh);
            C->SetMaterial(K,Mat(Group[K].Slot,City));
        }
        C->ClearMeshSection(Group.Num());
        if(City)return false; // следующий — в следующем кадре
    }
    if(UMaterialInterface* Decal=NextWear<Data.Wear.Num()?FindMaterial(TEXT("Decal"),City):nullptr)
        while(NextWear<Data.Wear.Num())
        {
            const auto& W=Data.Wear[NextWear++];
            UDecalComponent* D=AddComp<UDecalComponent>(this,Surface);
            D->SetDecalMaterial(Decal);
            D->DecalSize=W.Size;
            D->SetRelativeLocationAndRotation(W.Where,W.Rot);
            D->SetDecalColor(W.Look);
            D->SetFadeScreenSize(.004f);
            D->SortOrder=W.Order;
            D->RegisterComponent();
            if(Late())return false;
        }
    while(NextBatch<Data.Batches.Num())
    {
        TRACE_CPUPROFILER_EVENT_SCOPE(ObCell_Props);
        const auto& Batch=Data.Batches[NextBatch++];
        const uint32 RGB=Batch.Key&0xffffff,Shape=Batch.Key>>24;
        auto* H=AddComp<UHierarchicalInstancedStaticMeshComponent>(this,Surface);
        H->SetStaticMesh(City?City->Shape(Shape):Primitive(Shape));
        // Столбы, остановки, стволы твёрдые. Кроны (сферы) проходимы. Камера машины их не замечает.
        if(Shape==2)H->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        else{H->SetCollisionProfileName(TEXT("BlockAll"));H->SetCollisionResponseToChannel(ECC_Camera,ECR_Ignore);}
        H->SetCanEverAffectNavigation(false); H->SetCullDistances(Shape==2?55000:22000,Shape==2?85000:35000);
        H->bReceivesDecals=false; // декали износа только на стенах и асфальте
        H->ComponentTags.Add(FName(*FString::Printf(TEXT("RGB_%u"),RGB)));
        if(City)H->SetMaterial(0,City->Tint(RGB));
        else if(!GetWorld()->IsGameWorld())H->SetMaterial(0,Mat(15));
        H->AddInstances(Batch.At,false);
        H->RegisterComponent();
        if(Late())return false;
    }
    if(Data.Layer)
    {
        if(!Environment)
        {
            Environment=NewObject<UObolonCellEnvironment>(this,TEXT("Environment"));
            AddInstanceComponent(Environment);
            Environment->RegisterComponent();
            Environment->Begin(Data.Layer,Data.Tile);
        }
        if(!Environment->Work(Deadline))return false;
    }
    for(const auto& Line:Data.Lines)
    {
        auto* L=AddComp<USplineComponent>(this,Surface);
        L->ComponentTags.Add(FName(*FString::Printf(TEXT("OSM_Spline_%u"),Line.Id)));
        L->ComponentTags.Add(FName(*FString::Printf(TEXT("Width_m_%.2f"),Line.Width)));
        L->ClearSplinePoints(false);
        for(int32 A=0;A<Line.P.Num();++A)
        {
            L->AddSplinePoint(Line.P[A],ESplineCoordinateSpace::Local,false);
            L->SetSplinePointType(A,ESplinePointType::Linear,false);
        }
        L->UpdateSpline();L->RegisterComponent();
    }
    Data.Lines.Reset();
    if(bStreamed&&!Finish(Deadline))return false;
    Source.Reset();
    return true;
}
bool AObolonCell::Leave(double Deadline)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(ObCell_Leave);
    if(bTold)
    {
        // Объекты игрового слоя этой ячейки уходят первыми, пока под ними ещё есть земля.
        bTold=bReady=false;
        if(auto* Registry=UObolonWorldRegistrySubsystem::Get(this))Registry->NotifyCellUnloaded(FIntPoint(TileX,TileY));
    }
    Source.Reset();
    if(Environment&&!Environment->Leave(Deadline))return false;
    TInlineComponentArray<USceneComponent*> Parts(this);
    for(USceneComponent* C:Parts)
    {
        if(C==Surface)continue;
        C->DestroyComponent();
        if(FPlatformTime::Seconds()>=Deadline)return false;
    }
    return true;
}

// ---------------------------------------------------------------- Режим игры

AObolonMode::AObolonMode()
{
    DefaultPawnClass = AObolonCharacter::StaticClass();
    HUDClass = AObolonHUD::StaticClass();
    PlayerControllerClass = AObolonPlayer::StaticClass();
}

void AObolonMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
    Super::InitGame(MapName, Options, ErrorMessage);
    // Город нужен раньше игрока: точка появления берётся из его данных.
    City = GetWorld()->SpawnActor<AObolonCity>();
    if (City->Load() && !GetWorld()->GetWorldPartition()) City->LoadEnvironment();
}

void AObolonMode::StartPlay()
{
    Super::StartPlay();
    WakeAtHome(GetWorld()->GetFirstPlayerController());
    if (FParse::Param(FCommandLine::Get(), TEXT("ObolonProbe"))) GetWorld()->SpawnActor<AObolonProbe>();
}

void AObolonMode::RestartPlayer(AController* NewPlayer)
{
    if (!City || !City->IsLoaded()) { Super::RestartPlayer(NewPlayer); return; }
    RestartPlayerAtTransform(NewPlayer, FTransform(FRotator(0, -89, 0), FVector(483.5, 55175.5, 810)));
    City->ResetRun();
    if (GetWorld()->HasBegunPlay()) WakeAtHome(NewPlayer); // в самом начале список помещений ещё не прочитан: домой отправит StartPlay
}

void AObolonMode::WakeAtHome(AController* NewPlayer)
{
    const auto& Home = UObolonHomeSettings::Get();
    AObolonCharacter* Who = NewPlayer ? Cast<AObolonCharacter>(NewPlayer->GetPawn()) : nullptr;
    if (!Who || !City || !UObolonHomeSettings::StartsHere(this)) return;
    // Дом: герой просыпается у своей кровати, машина стоит во дворе.
    if (AObolonPawn* Car = City->GetCar()) Car->SetAt(Home.CarAt, Home.CarYaw);
    City->PlaceAt(Who, Home.Feet, FRotator(-4, Home.Yaw, 0));
    // Зажигалка и початая пачка — только в новой игре: после смерти карманы остаются какими были.
    if (AObolonPlayer* Player = Cast<AObolonPlayer>(NewPlayer); Player && !bWoke)
        for (const auto& Pair : Home.Pockets) Player->Inventory->Add(Pair.Key, Pair.Value);
    bWoke = true;
    if (const APlayerController* PC = Cast<APlayerController>(NewPlayer); PC && PC->PlayerCameraManager) PC->PlayerCameraManager->StartCameraFade(1, 0, Home.WakeTime, FLinearColor::Black, false, false);
}

// ---------------------------------------------------------------- Город

AObolonCity::AObolonCity()
{
    PrimaryActorTick.bCanEverTick = true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("City")));
}

AObolonCity* AObolonCity::Get(const UObject* Context)
{
    TActorIterator<AObolonCity> It(Context->GetWorld());
    return It ? *It : nullptr;
}

bool AObolonCity::Load()
{
    auto Grid = MakeShared<FObolonGround>();
    FFileHelper::LoadFileToArray(Grid->Data, *CityPath(TEXT("Runtime/Ground.bin")));
    ObolonSites::PatchGround(Grid->Data);
    TArray<uint8> Low;
    if (const FString File = CityPath(TEXT("Runtime/Under.bin")); FPaths::FileExists(File) && FFileHelper::LoadFileToArray(Low, *File))
    {
        FMemoryReader R(Low);
        uint32 Magic = 0, N = 0;
        R << Magic << N;
        const bool bGood = Magic == 0x314E554F && int64(N) * 6 == R.TotalSize() - R.Tell();
        if (!bGood) { UE_LOG(LogTemp, Error, TEXT("%s: damaged file"), *File); N = 0; }
        for (uint32 K = 0; K < N; ++K) { uint32 At = 0; uint16 Z = 0; R << At << Z; Grid->Under.Add(int32(At), Z); }
        UE_LOG(LogTemp, Display, TEXT("Under flyovers: %d squares of the second level"), Grid->Under.Num());
    }
    Ground = Grid;
    Stops = ReadPoints(TEXT("Stops.txt"));
    Boundary = ReadPoints(TEXT("Boundary.txt"));
    Places = ReadPoints(TEXT("Places.txt"));
    Houses = ReadPoints(TEXT("Panels.txt"));
    bLoaded = Ground->Data.Num() == 4032 * 4032 * 2 && Stops.Num() >= 2 && Boundary.Num() >= 3;
    if (!bLoaded) UE_LOG(LogTemp, Error, TEXT("Missing or invalid Obolon runtime data under Content/Obolon/Runtime"));
    return bLoaded;
}

void AObolonCity::LoadEnvironment()
{
    for (UObject* O : ObolonEnv::LoadAssets()) EnvironmentAssets.Add(O);
}

void AObolonCity::Tune(const TCHAR* Name, const FString& Value)
{
    IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(Name);
    if (!V) return;
    if (!Tuned.Contains(Name)) Tuned.Add(Name, V->GetString());
    V->Set(*Value, ECVF_SetByCode);
}

UMaterialInterface* AObolonCity::Material(const TCHAR* Name)
{
    const FName Key(Name);
    if (const TObjectPtr<UMaterialInterface>* Found = Materials.Find(Key)) return *Found;
    return Materials.Add(Key, FindMaterial(Name));
}

UMaterialInterface* AObolonCity::Tint(uint32 RGB)
{
    if (const TObjectPtr<UMaterialInterface>* Found = Tints.Find(RGB)) return *Found;
    return Tints.Add(RGB, Tinted(this, RGB));
}

UStaticMesh* AObolonCity::Shape(int32 Type)
{
    if (const TObjectPtr<UStaticMesh>* Found = Shapes.Find(Type)) return *Found;
    return Shapes.Add(Type, Primitive(Type));
}

void AObolonCity::EndPlay(const EEndPlayReason::Type Reason)
{
    for (auto& Pair : Reading) Pair.Value.Wait();
    Reading.Reset();
    for (const auto& Pair : Tuned) if (IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(*Pair.Key)) V->Set(*Pair.Value, ECVF_SetByCode);
    Tuned.Reset();
    Super::EndPlay(Reason);
}

void AObolonCity::SetInk(float Pen, bool bHatch)
{
    if (!Ink) return;
    if (InkLines)
    {
        float Usual = 1.16f;
        InkLines->Parent->GetScalarParameterValue(FName(TEXT("InkWidth")), Usual);
        InkLines->SetScalarParameterValue(TEXT("InkWidth"), Usual * Pen);
        Ink->Settings.AddBlendable(InkLines, Pen > 0 ? 1 : 0);
    }
    if (InkTone) Ink->Settings.AddBlendable(InkTone, bHatch ? 1 : 0);
}

void AObolonCity::SetWave(float Points, float Double)
{
    if (!InkLines) return;
    InkLines->SetScalarParameterValue(TEXT("InkWave"), Points);
    InkLines->SetScalarParameterValue(TEXT("InkDouble"), Double);
}

bool AObolonCity::Allows(FVector2D P) const
{
    return !(ReadGrid(P) & 0xe000) && InsideArea(P) && !(EnvironmentAssets.Num() && ObolonEnv::InOpening(P, .35));
}

void AObolonCity::BeginPlay()
{
    Super::BeginPlay();
    if (!bLoaded) { SetActorTickEnabled(false); return; }
    USceneComponent* Base = GetRootComponent();
    AddComp<USkyAtmosphereComponent>(this, Base)->RegisterComponent();
    Sun = AddComp<UDirectionalLightComponent>(this, Base);
    Sun->SetAtmosphereSunLight(true);
    Sun->RegisterComponent();
    Moon = AddComp<UDirectionalLightComponent>(this, Base);
    Moon->SetAtmosphereSunLight(true);
    Moon->SetAtmosphereSunLightIndex(1); // небо светлеет и от луны: ночь синяя, а не чёрная
    Moon->RegisterComponent();
    Haze = AddComp<UExponentialHeightFogComponent>(this, Base);
    Haze->RegisterComponent();
    Fill = AddComp<USkyLightComponent>(this, Base);
    Fill->SetRealTimeCapture(true);
    Fill->RegisterComponent();
    // Тушь: одна на город, поэтому действует и пешком, и в машине, и верхом. Линии рисуются до сглаживания, тон и штриховка — поверх готового кадра.
    auto Look = [](const TCHAR* Name) { return LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/CityMaterials/%s.%s"), Name, Name)); };
    InkTone = Look(TEXT("M_ObolonInk"));
    if (UMaterialInterface* Lines = Look(TEXT("M_ObolonInkLines"))) InkLines = UMaterialInstanceDynamic::Create(Lines, this);
    if (!InkTone || !InkLines) UE_LOG(LogTemp, Warning, TEXT("M_ObolonInk or M_ObolonInkLines is missing. Run Tools/BuildMaterials.ps1 -Script UE_Ink.py."));
    Ink = AddComp<UPostProcessComponent>(this, Base);
    Ink->bUnbound = true;
    Ink->RegisterComponent();
    Eye = NewObject<UPostProcessComponent>(this, TEXT("Eye"));
    Eye->SetupAttachment(Base);
    Eye->bUnbound = true;
    Eye->RegisterComponent();
    UObolonVideo::Get().Apply(this);
    // Сам движок убирает память раз в минуту, в любой миг. Здесь это делает QuietMoment и рост памяти, а движок — запас на случай, если тихого мига долго нет.
    if (!UObolonPreload::IsOld(TEXT("garbage"))) Tune(TEXT("gc.TimeBetweenPurgingPendingKillObjects"), TEXT("600"));
    SweptAt = FPlatformTime::Seconds();
    Hours = UObolonDaylight::Get().StartHour;
    bClock = !IsStaged() || FParse::Param(FCommandLine::Get(), TEXT("ObolonClock")); // ключ — замер цены идущего времени
    Sky = NewObject<UObolonSky>(this);
    Sky->Start(this, Base, IsStaged());
    FString Weather;
    if (FParse::Value(FCommandLine::Get(), TEXT("ObolonWeather="), Weather)) SetWeather(*Weather); // погода для снимков и замеров
    FParse::Value(FCommandLine::Get(), TEXT("ObolonHour="), Hours); // время суток для снимков, 0..24
    UpdateSun();
    Supply();
}

// Дробовик рядом с каждой из девяти точек и три мишени у старта.
void AObolonCity::Supply()
{
    auto Open = [this](int32 Place, std::initializer_list<FVector2D> Offsets, float Up, FTransform& Out)
    {
        const float A = FMath::DegreesToRadians(Yaws[Place]);
        const FVector2D Dir(FMath::Cos(A), FMath::Sin(A)), Side(-Dir.Y, Dir.X);
        for (const FVector2D& O : Offsets)
        {
            const FVector2D P = Places[Place] + Dir * O.X + Side * O.Y;
            if (!Allows(P)) continue;
            Out = FTransform(FRotator(0, Yaws[Place] + 180, 0), FVector(P.X * 100, P.Y * 100, GroundZ(P) + Up));
            return true;
        }
        return false;
    };
    FTransform At;
    // По одному образцу у каждого из девяти мест, десятый — у второго с другой стороны: весь арсенал можно найти на улице.
    static const TCHAR* Finds[] = {TEXT("Saiga"), TEXT("Makarov"), TEXT("VulkanM"), TEXT("Revolver"), TEXT("Kar98k"), TEXT("SawedOff"), TEXT("Beretta"), TEXT("Hopak"), TEXT("ArmyKnife"), TEXT("C96")};
    for (int32 I = 0; I < (Places.Num() < 9 ? Places.Num() : 10); ++I)
    {
        UObolonWeapon* Find = UObolonGearLibrary::Get()->FindWeapon(Finds[I]);
        if (!Find) continue;
        if (I < 9 ? !Open(I, {FVector2D(-3, 4.5), FVector2D(-3, -4.5), FVector2D(6, 0), FVector2D(-10, 0)}, 75, At) : !Open(1, {FVector2D(7, 5), FVector2D(7, -5), FVector2D(-12, 3)}, 75, At)) continue;
        AObolonPickup* P = GetWorld()->SpawnActorDeferred<AObolonPickup>(AObolonPickup::StaticClass(), At);
        P->Weapon = Find;
        P->FinishSpawning(At);
    }
    for (float D : {12.f, 20.f, 32.f})
    {
        if (Places.Num() > 0 && Open(0, {FVector2D(D, 4), FVector2D(D, 8), FVector2D(D, -8)}, 0, At)) GetWorld()->SpawnActor<AObolonDummy>(AObolonDummy::StaticClass(), At);
    }
}

void AObolonCity::GetGrid(FVector2D& Corner, double& Pitch, int32& Side)
{
    Corner = FVector2D(GridX, GridY);
    Pitch = GridStep;
    Side = 4032;
}

void AObolonCity::GetCells(FVector2D& Corner, double& Side, int32& Count)
{
    Corner = FVector2D(GridX, GridY);
    Side = CellSide;
    Count = 18; // как в RefreshCells
}

bool AObolonCity::HasCell(int32 X, int32 Y)
{
    return X >= 0 && Y >= 0 && X < 18 && Y < 18 && FPaths::FileExists(TileFile(X, Y));
}

uint16 FObolonGround::Read(FVector2D P) const
{
    const int32 I = FMath::FloorToInt((P.X - GridX) / GridStep), J = FMath::FloorToInt((P.Y - GridY) / GridStep);
    if (I < 0 || I >= 4032 || J < 0 || J >= 4032) return 32768;
    const int32 Idx = 2 * (J * 4032 + I);
    return Data[Idx] | (uint16(Data[Idx + 1]) << 8);
}

double FObolonGround::ZNear(FVector2D P, double Ref) const
{
    auto At = [&](int32 I, int32 J)
    {
        I = FMath::Clamp(I, 0, 4031);
        J = FMath::Clamp(J, 0, 4031);
        const int32 K = J * 4032 + I;
        const double Top = double((Data[2 * K] | (uint16(Data[2 * K + 1]) << 8)) & 4095) - 512;
        const uint16* Low = Under.Find(K);
        const double Other = Low ? double(*Low & 4095) - 512 : Top;
        return FMath::Abs(Other - Ref) < FMath::Abs(Top - Ref) ? Other : Top;
    };
    const double U = (P.X - GridX) / GridStep - .5, V = (P.Y - GridY) / GridStep - .5;
    const int32 I = FMath::FloorToInt(U), J = FMath::FloorToInt(V);
    const double A = U - I, B = V - J, Own = At(FMath::RoundToInt(U), FMath::RoundToInt(V));
    auto Near = [&](int32 X, int32 Y) { const double Z = At(X, Y); return FMath::Abs(Z - Own) > 30 ? Own : Z; };
    return FMath::Lerp(FMath::Lerp(Near(I, J), Near(I + 1, J), A), FMath::Lerp(Near(I, J + 1), Near(I + 1, J + 1), A), B);
}

bool AObolonCity::InsideArea(FVector2D P) const
{
    if (ReadGrid(P) & 0x8000) return false;
    bool bInside = false;
    for (int32 I = 0, J = Boundary.Num() - 1; I < Boundary.Num(); J = I++)
    {
        const FVector2D A = Boundary[I], B = Boundary[J];
        if ((A.Y > P.Y) != (B.Y > P.Y) && P.X < (B.X - A.X) * (P.Y - A.Y) / (B.Y - A.Y) + A.X) bInside = !bInside;
    }
    return bInside;
}

void AObolonCity::ResetRun()
{
    NextStop = 1;
    Arrive(Stops[0], -89);
}

void AObolonCity::Arrive(FVector2D P, float Yaw)
{
    APlayerController* PC = GetWorld()->GetFirstPlayerController();
    AObolonCharacter* Who = PC ? Cast<AObolonCharacter>(PC->GetPawn()) : nullptr;
    IObolonMountable* Mount = Who && Who->Mount->IsMounted() ? Cast<IObolonMountable>(Who->Mount->GetMount()) : nullptr;
    if (!Mount) // верхом машина игроку не нужна и остаётся, где стояла
    {
        if (!Car)
        {
            Car = GetWorld()->SpawnActor<AObolonPawn>();
            if (Sun) UpdateSun(); // заодно выставляет фары
        }
        Car->SetAt(P, Yaw);
    }
    Rush(P);
    if (!Who) return; // игрок уже в машине

    // За машиной, если там свободно. Иначе с другой стороны.
    const FVector2D Dir(FMath::Cos(FMath::DegreesToRadians(Yaw)), FMath::Sin(FMath::DegreesToRadians(Yaw))), Side(-Dir.Y, Dir.X);
    FVector2D Spot = P + Side * 3;
    for (const FVector2D& O : {FVector2D(-6, 1.5), FVector2D(-6, -1.5), FVector2D(0, 3), FVector2D(0, -3), FVector2D(6, 0), FVector2D(-10, 0)})
    {
        const FVector2D Q = P + Dir * O.X + Side * O.Y;
        if (Allows(Q)) { Spot = Q; break; }
    }
    if (!Mount) { PlaceOnFoot(Who, Spot, Yaw); return; }
    Mount->GetSeat()->MoveTo(Spot, Yaw);
    PC->SetControlRotation(FRotator(PC->GetControlRotation().Pitch, Yaw, 0));
}

void AObolonCity::PlaceOnFoot(AObolonCharacter* Who, FVector2D P, float Yaw, double NearZ)
{
    HoldNear = NearZ;
    Who->Mount->Abort(); // транспорт остаётся, где стоял
    Foot = Who;
    HoldAt = LastInside = P;
    HoldFeet.Reset();
    bHolding = true;
    Rush(P);
    if (AController* C = Who->GetController()) C->SetControlRotation(FRotator(0, Yaw, 0));
    Who->ResetView();
    Hold();
}

void AObolonCity::PlaceAt(AObolonCharacter* Who, FVector Feet, FRotator View)
{
    PlaceOnFoot(Who, FVector2D(Feet) / 100, View.Yaw, Feet.Z);
    HoldFeet = {Feet};
    if (const auto* Rooms = UObolonInteriorSubsystem::Get(this); Rooms && !Rooms->GetLastExit().GetLocation().IsNearlyZero()) HoldFeet.Add(Rooms->GetLastExit().GetLocation());
    HoldUntil = FPlatformTime::Seconds() + 25;
    bHolding = true;
    if (AController* C = Who->GetController()) C->SetControlRotation(FRotator(View.Pitch, View.Yaw, 0));
    Hold();
}

// Точка на этаже или крыше: ждём помещение и проверяем место капсулой. true — игрок стоит.
bool AObolonCity::HoldInside()
{
    auto* Rooms = UObolonInteriorSubsystem::Get(this);
    UCharacterMovementComponent* M = Foot->GetCharacterMovement();
    const FVector Feet = HoldFeet[0];
    const double Half = Foot->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    Foot->SetActorLocation(Feet + FVector(0, 0, Half + 3), false, nullptr, ETeleportType::TeleportPhysics);
    const FName Room = Rooms ? Rooms->InteriorAt(Feet + FVector(0, 0, 90)) : NAME_None;
    if (!Room.IsNone()) Rooms->Request(Room);
    FVector At;
    const bool bReady = !Rooms || Rooms->IsPlaceReady(Feet);
    if (bReady && Rooms && Rooms->FindStand(Feet, Foot, At))
    {
        bHolding = false;
        HoldFeet.Reset();
        LastSafe = At;
        Foot->SetActorLocation(At, false, nullptr, ETeleportType::TeleportPhysics);
        M->SetMovementMode(MOVE_Walking);
        return true;
    }
    if (bReady || FPlatformTime::Seconds() > HoldUntil)
    {
        UE_LOG(LogTemp, Warning, TEXT("No room for the player at %s, trying the next place"), *Feet.ToString());
        HoldFeet.RemoveAt(0);
        HoldUntil = FPlatformTime::Seconds() + 25;
        if (HoldFeet.Num()) { HoldAt = FVector2D(HoldFeet[0]) / 100; Rush(HoldAt); }
    }
    return false;
}

void AObolonCity::Hold()
{
    UCharacterMovementComponent* M = Foot->GetCharacterMovement();
    const double Z = GroundZ(HoldAt, HoldNear), Half = Foot->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    const FVector Column(HoldAt.X * 100, HoldAt.Y * 100, 0);
    M->StopMovementImmediately();
    if (M->MovementMode != MOVE_None) M->DisableMovement();
    if (HoldFeet.Num()) { HoldInside(); return; }
    Foot->SetActorLocation(Column + FVector(0, 0, Z + Half + 10), false, nullptr, ETeleportType::TeleportPhysics);

    if (NearestUnbuilt(HoldAt) < 150) return; // стены вокруг тоже должны стоять
    FHitResult Hit;
    FCollisionQueryParams Q(TEXT("ObolonGround"), true, Foot);
    if (Car) Q.AddIgnoredActor(Car);
    if (!GetWorld()->LineTraceSingleByChannel(Hit, Column + FVector(0, 0, Z + 190), Column + FVector(0, 0, Z - 450), ECC_Pawn, Q)) return; // спуски в переход глубже 3 м
    bHolding = false;
    LastSafe = Hit.ImpactPoint + FVector(0, 0, Half + 3);
    Foot->SetActorLocation(LastSafe, false, nullptr, ETeleportType::TeleportPhysics);
    M->SetMovementMode(MOVE_Walking);
}

// Край района работает как невидимая стена, а из воды игрок возвращается туда, где стоял.
void AObolonCity::Guard()
{
    UCharacterMovementComponent* M = Foot->GetCharacterMovement();
    const FVector L = Foot->GetActorLocation();
    const FVector2D P = FVector2D(L) / 100;
    if (L.Z - Foot->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() < -50) // суша нигде не ниже +65
    {
        M->StopMovementImmediately();
        Foot->SetActorLocation(LastSafe, false, nullptr, ETeleportType::TeleportPhysics);
        LastInside = FVector2D(LastSafe) / 100;
        return;
    }
    if (!InsideArea(P))
    {
        M->Velocity.X = M->Velocity.Y = 0;
        Foot->SetActorLocation(FVector(LastInside.X * 100, LastInside.Y * 100, L.Z), false, nullptr, ETeleportType::TeleportPhysics);
        return;
    }
    LastInside = P;
    if (M->IsMovingOnGround() && !(ReadGrid(P) & 0x4000)) LastSafe = L;
}

void AObolonCity::Follow()
{
    const IObolonMountable* Mount = Cast<IObolonMountable>(Foot->Mount->GetMount());
    if (!Mount) return;
    const FVector L = Mount->GetSeat()->GetGround();
    if (ReadGrid(FVector2D(L) / 100) & 0x4000) return;
    LastInside = FVector2D(L) / 100;
    LastSafe = L + FVector(0, 0, Foot->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 3);
}

void AObolonCity::Tick(float Dt)
{
    Super::Tick(Dt);
    APlayerController* PC = GetWorld()->GetFirstPlayerController();
    APawn* Player = PC ? PC->GetPawn() : nullptr;
    if (!Player) return;

    if ((StreamTimer -= Dt) <= 0) RefreshCells(Player->GetActorLocation());
    Stream(Player->GetActorLocation());
    if (Player == Foot && !Foot->Stats->IsDead())
    {
        if (bHolding) Hold();
        else if (Foot->Mount->IsRiding()) Follow();
        else Guard();
    }
    HandleKeys(PC);
    const float Passed = bClock ? FMath::Min(Dt, .1f) * 24 / (60 * FMath::Max(.1f, UObolonDaylight::Get().DayMinutes)) : 0;
    if ((Hours += Passed) >= 24) { Hours -= 24; Sky->NextDay(); }
    const bool bWeather = Sky->Advance(Passed, FMath::Min(Dt, .1f));
    if (bWeather) UpdateWet();
    if (bClock || bWeather) UpdateSun();
    if (PC->PlayerCameraManager) Sky->Follow(PC->PlayerCameraManager->GetCameraLocation());
    UpdateEye(PC, Dt);
    if (Stops.IsValidIndex(NextStop))
    {
        const FVector2D S = Stops[NextStop];
        if (UObolonGuide::IsDevelop()) DrawDebugCylinder(GetWorld(), FVector(S.X * 100, S.Y * 100, 0), FVector(S.X * 100, S.Y * 100, 4300), 425, 16, FColor::Orange, false, 0, 0, 14);
        if (FVector2D::Distance(S, FVector2D(Player->GetActorLocation()) / 100) < 10) ++NextStop;
    }
}

void AObolonCity::HandleKeys(APlayerController* PC)
{
    const AObolonCharacter* Who = Cast<AObolonCharacter>(PC->GetPawn());
    const bool bMounted = Who && Who->Mount->IsMounted();
    if (bMounted && PC->WasInputKeyJustPressed(EKeys::R)) ResetRun(); // пешком R — перезарядка
    if (PC->WasInputKeyJustPressed(EKeys::T)) AddHours(FMath::Fmod((Hours < 14 ? 18.8f : Hours < 21 ? 23.f : 12.f) - Hours + 24, 24.f));
    if (PC->WasInputKeyJustPressed(EKeys::Y)) bClock = !bClock;
    if (PC->WasInputKeyJustPressed(EKeys::G)) Sky->ToggleRain();
    static const FKey Keys[] = {EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine};
    static const FKey Pad[] = {EKeys::NumPadOne, EKeys::NumPadTwo, EKeys::NumPadThree, EKeys::NumPadFour, EKeys::NumPadFive, EKeys::NumPadSix, EKeys::NumPadSeven, EKeys::NumPadEight, EKeys::NumPadNine};
    for (int32 I = 0; I < FMath::Min(Places.Num(), 9); ++I)
    {
        // Пешком обычные цифры выбирают оружие.
        if (PC->WasInputKeyJustPressed(Pad[I]) || ((bMounted || PC->GetPawn() == Car) && PC->WasInputKeyJustPressed(Keys[I]))) Arrive(Places[I], Yaws[I]);
    }
    if (PC->WasInputKeyJustPressed(EKeys::B) && Ink) Ink->bEnabled = !Ink->bEnabled;
    if (PC->WasInputKeyJustPressed(EKeys::K) && PC->GetPawn() == Foot && Foot->Mount->IsOnFoot() && !bHolding && Houses.Num() == 14)
    {
        // Пары точек: где стоять и куда смотреть. Семь типов домов по кругу.
        House = (House + 1) % 7;
        const FVector2D Sight = Houses[2 * House + 1] - Houses[2 * House];
        PlaceOnFoot(Foot, Houses[2 * House], FMath::RadiansToDegrees(FMath::Atan2(Sight.Y, Sight.X)));
    }
}

FString AObolonCity::GetStatus() const
{
    const APlayerController* PC = GetWorld()->GetFirstPlayerController();
    const APawn* Player = PC ? PC->GetPawn() : nullptr;
    if (!Player || !bLoaded) return FString();
    const AObolonCharacter* Who = Cast<AObolonCharacter>(Player);
    const IObolonMountable* Mount = Who && Who->Mount->IsRiding() ? Cast<IObolonMountable>(Who->Mount->GetMount()) : nullptr;
    const bool bHorse = Mount && Mount->GetKind() == EObolonMountKind::Horse, bDriving = Player == Car;
    FString Text = Mount ? Mount->GetMountStatus().ToString() + TEXT("   ") : bDriving ? FString::Printf(TEXT("%.0f км/ч   "), FMath::Abs(Car->GetSpeed()) * 3.6f) : FString();
    // Тестовая трасса — только в режиме разработки.
    const bool bDevelop = UObolonGuide::IsDevelop();
    if (bDevelop) Text += (Stops.IsValidIndex(NextStop)
        ? FString::Printf(TEXT("Точка %d из %d, %.0f м"), NextStop, Stops.Num() - 1, FVector2D::Distance(Stops[NextStop], FVector2D(Player->GetActorLocation()) / 100))
        : FString(TEXT("Маршрут пройден"))) + TEXT("     ");
    const TCHAR* Route = bDevelop ? TEXT("   R маршрут заново   1-9 места") : TEXT("");
    if (Mount) return Text + (bHorse ? TEXT("E спешиться   W идти   Shift быстрее   S медленнее   Пробел прыжок   Ctrl стоп") : TEXT("E сойти   W газ   S тормоз   Shift быстрее   Пробел прыжок   Ctrl экстренный тормоз"))
        + Route + TEXT("   M карта");
    if (bDriving) return Text + TEXT("E выйти   T Y солнце   G дождь   B тушь   M карта") + Route;
    return Text + TEXT("E действие   Tab держать: оружие   1-5 быстрый выбор   Q прежнее   H лечение   X затяжка   V бросить окурок   F фонарик   F6 сохранить   F7 загрузить   G дождь");
}
void AObolonCity::RefreshCells(FVector Pos)
{
    StreamTimer = .29f;
    if (GetWorld()->GetWorldPartition()) return; // в карте World Partition ячейки расставлены в редакторе
    static const TBitArray<> Files = []
    {
        TBitArray<> Out(false, 18 * 18);
        for (int32 I = 0; I < 18; ++I) for (int32 J = 0; J < 18; ++J) Out[18 * I + J] = FPaths::FileExists(TileFile(I, J));
        return Out;
    }();
    Pos.Z = 0;
    const auto* Rooms = UObolonInteriorSubsystem::Get(this);
    const TSet<FIntPoint>* Held = Rooms ? &Rooms->GetHeldCells() : nullptr;
    for (int32 I = 0; I < 18; ++I) for (int32 J = 0; J < 18; ++J)
    {
        const int32 Key = 18 * I + J;
        const double D = FVector::Dist(Pos, OriginOf(I, J));
        if (D > 77500 && !(Held && Held->Contains(FIntPoint(I, J)))) // ячейка, в помещении которой игрок, и ячейки его выходов остаются
        {
            Reading.Remove(Key); // задача дочитает файл сама, результат не нужен
            TObjectPtr<AObolonCell> Old;
            if (Streaming.RemoveAndCopyValue(Key, Old) && Old)
            {
                Old->Leave(0); // о выгрузке реестр узнаёт сразу: при быстром возврате здесь уже строится новая ячейка
                Leaving.Add(Old);
            }
        }
        if (D < 63000 && Files[Key] && !Streaming.Contains(Key) && !Reading.Contains(Key))
        {
            Reading.Add(Key, UE::Tasks::Launch(TEXT("ObolonReadCell"), [I, J, Grid = Ground, bLayer = ObolonEnv::IsOn()] { return ReadCell(I, J, &Grid.Get(), bLayer, false); }, UE::Tasks::ETaskPriority::BackgroundNormal));
        }
    }
}

/** Метры от точки до края ячейки, внутри неё ноль. */
static double ToCell(FVector2D P, int32 Key)
{
    const FVector2D Off = (P - FVector2D(OriginOf(Key / 18, Key % 18)) / 100).GetAbs() - FVector2D(CellSide / 2);
    return FVector2D(FMath::Max(Off.X, 0.), FMath::Max(Off.Y, 0.)).Size();
}

double AObolonCity::NearestUnbuilt(FVector2D P) const
{
    double Best = 9999;
    for (const auto& Pair : Reading) Best = FMath::Min(Best, ToCell(P, Pair.Key));
    for (const auto& Pair : Streaming) if (Pair.Value && !Pair.Value->IsBuilt()) Best = FMath::Min(Best, ToCell(P, Pair.Key));
    return Best;
}

double AObolonCity::NearestPlain(FVector2D P) const
{
    double Best = 9999;
    for (const auto& Pair : Streaming)
        if (const AObolonCell* Cell = Pair.Value; Cell && Cell->Environment && !Cell->Environment->IsComplete())
            if (const double D = ToCell(P, Pair.Key); D < 110) Best = FMath::Min(Best, D);
    return Best;
}

void AObolonCity::Rush(FVector2D P)
{
    RefreshCells(FVector(P.X * 100, P.Y * 100, 0));
    EnvironmentIdle = 0;
    if (Reading.IsEmpty()) return; // перенос рядом: всё уже построено
    bArriving = true;
    RushUntil = FPlatformTime::Seconds() + 6;
}

void AObolonCity::Stream(FVector Pos)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(ObCity_Stream);
    // В обычной игре загрузке отдаётся около трети кадра вместе с PCG: 2,5 мс при 140 кадрах в секунду, 6 мс при 60. Рывка нет, и на медленном
    // компьютере город строится с той же скоростью. После переноса далеко важнее быстрее построить место.
    const bool bRush = bHolding || (bArriving && FPlatformTime::Seconds() < RushUntil);
    bRushed = bRush;
    FrameTime = FMath::Lerp(FrameTime, FMath::Min(FApp::GetDeltaTime(), .05), .05);
    const FString Graphs = FString::Printf(TEXT("%.1f"), bRush ? 8. : FMath::Clamp(FMath::RoundToDouble(FrameTime * 400) * .5, 1.5, 5.)); // пятая часть кадра, шаг 0,5 мс
    if (GraphTime != Graphs) { GraphTime = Graphs; Tune(TEXT("pcg.FrameTime"), Graphs); }
    const double Deadline = FPlatformTime::Seconds() + (bRush ? .010 : FMath::Clamp(FrameTime * .15, .001, .004));
    const bool bCells = StreamCells(Pos, Deadline), bLayer = StreamEnvironment(Pos, Deadline);
    EnvironmentIdle = bCells && bLayer ? EnvironmentIdle + 1 : 0;
    const bool bArrived = bArriving && EnvironmentIdle > 5;
    if (bArrived) bArriving = false;
    bGrew |= !bLayer;
    if (bGrew && bLayer && Leaving.IsEmpty() && Spent.IsEmpty())
    {
        bGrew = false;
        ObolonEnv::DropCache(GetWorld(), Spent);
    }
    while (Spent.Num())
    {
        if (UPCGPointData* Points = Spent.Pop(EAllowShrinking::No).Get()) ObolonEnv::Release(*Points);
        if (FPlatformTime::Seconds() >= Deadline) break;
    }
    CollectGarbageWhenNeeded(bArrived);
}

bool AObolonCity::StreamCells(FVector Pos, double Deadline)
{
    TArray<TPair<double, int32>> Order; // ближние первыми
    auto Add = [&](int32 Key) { Order.Emplace(FVector::DistSquared2D(Pos, OriginOf(Key / 18, Key % 18)), Key); };
    for (const auto& Pair : Reading) Add(Pair.Key);
    for (const auto& Pair : Streaming) if (Pair.Value && !Pair.Value->IsBuilt()) Add(Pair.Key);
    Order.Sort();
    for (const auto& Next : Order)
    {
        const int32 Key = Next.Value;
        if (UE::Tasks::TTask<TSharedPtr<FObolonCellData>>* Task = Reading.Find(Key))
        {
            if (!Task->IsCompleted()) continue;
            const TSharedPtr<FObolonCellData> Data = Task->GetResult();
            Reading.Remove(Key);
            AObolonCell* C = nullptr;
            if (Data)
            {
                TRACE_CPUPROFILER_EVENT_SCOPE(ObCell_Spawn);
                const FTransform At(OriginOf(Key / 18, Key % 18));
                C = GetWorld()->SpawnActorDeferred<AObolonCell>(AObolonCell::StaticClass(), At, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
                if (C)
                {
                    C->TileX = Key / 18;
                    C->TileY = Key % 18;
                    C->bExportSplines = false;
                    C->Feed(Data);
                    C->FinishSpawning(At);
                }
            }
            Streaming.Add(Key, C); // пусто — файл повреждён, второй раз не читаем
        }
        AObolonCell* C = Streaming[Key];
        if (C && C->Build(this, Deadline)) C->SetRain(Wet);
        if (FPlatformTime::Seconds() >= Deadline) return false;
    }
    while (Leaving.Num() && FPlatformTime::Seconds() < Deadline)
    {
        AObolonCell* C = Leaving[0];
        if (C && !C->Leave(Deadline)) return false;
        if (C) C->Destroy();
        Leaving.RemoveAt(0);
    }
    return Reading.IsEmpty() && Leaving.IsEmpty();
}

FString AObolonCity::DescribeWork() const
{
    FString Out = FString::Printf(TEXT("cells read %d, leaving %d"), Reading.Num(), Leaving.Num());
    for (const auto& Pair : Streaming)
    {
        const AObolonCell* C = Pair.Value.Get();
        if (!C || !C->IsBuilt()) { Out += TEXT("; cell not built ") + FString::FromInt(Pair.Key); continue; }
        if (C->Environment && C->Environment->IsBusy()) Out += TEXT("; ") + C->Environment->Describe();
    }
    return Out;
}

bool AObolonCity::StreamEnvironment(FVector Pos, double Deadline)
{
    TArray<TPair<double, UObolonCellEnvironment*>> Order; // ближние первыми
    for (const auto& Pair : Streaming)
    {
        const AObolonCell* C = Pair.Value.Get();
        if (!C || !C->IsBuilt() || !C->Environment) continue;
        const FVector2D Off = (FVector2D(Pos) - FVector2D(C->GetActorLocation())).GetAbs() - FVector2D(CellSide * 50);
        Order.Emplace(FVector2D(FMath::Max(Off.X, 0.), FMath::Max(Off.Y, 0.)).Size(), C->Environment);
    }
    Order.Sort([](const auto& A, const auto& B) { return A.Key < B.Key; });
    // Одновременно растут две ячейки, после переноса — восемь.
    int32 Busy = 0;
    for (const auto& Pair : Order)
    {
        Pair.Value->Work(Deadline);
        if (Pair.Value->IsBusy() || Pair.Value->Refresh(Pair.Key)) ++Busy;
        if (Busy >= (bRushed ? 8 : 2)) break;
    }
    return !Busy;
}

void AObolonCity::QuietMoment()
{
    // Чаще незачем: за полминуты убирать почти нечего.
    if (UObolonPreload::IsOld(TEXT("garbage")) || FPlatformTime::Seconds() - SweptAt < 45) return;
    CollectGarbageWhenNeeded(true);
}

void AObolonCity::CollectGarbageWhenNeeded(bool bNow)
{
    // Части убранных ячеек и пустые объекты PCG. Сборка мусора — это 10–15 мс одного кадра, поэтому она идёт сразу после переноса
    // или когда память выросла на 500 МБ, а не после каждой ячейки. Точки PCG освобождаются раньше и без неё (ObolonEnv::Release).
    // Выключить кэш (pcg.Cache.Enabled 0) нельзя: в UE 5.5 движок тогда просит полную сборку мусора в каждом кадре (FPCGGraphCache::EnforceMemoryBudget).
    const double Now = FPlatformTime::Seconds();
    if (!bNow && Now - GarbageAt < 5) return;
    const uint64 Used = FPlatformMemory::GetStats().UsedPhysical;
    GarbageAt = Now;
    if (!MemoryAfterGarbage || Used < MemoryAfterGarbage) MemoryAfterGarbage = Used;
    if (!bNow && Used < MemoryAfterGarbage + (500ull << 20)) return;
    UE_LOG(LogTemp, Log, TEXT("City: garbage collection at %llu MB, %s"), Used >> 20, bNow ? TEXT("after a jump") : TEXT("memory has grown"));
    MemoryAfterGarbage = 0;
    SweptAt = Now;
    GEngine->ForceGarbageCollection(false);
}

float AObolonCity::SunAngle() const { return FObolonHour::Angle(Hours); }

bool AObolonCity::IsStaged()
{
    static const bool bStaged = []
    {
        for (const TCHAR* Key : {TEXT("ObolonProbe"), TEXT("ObolonShots"), TEXT("ObolonPerf"), TEXT("ObolonArmsShots"), TEXT("ObolonRiderShots"), TEXT("ObolonWalkFilm"), TEXT("ObolonRoute")})
            if (FParse::Param(FCommandLine::Get(), Key)) return true;
        float Hour = 0;
        return FParse::Value(FCommandLine::Get(), TEXT("ObolonHour="), Hour);
    }();
    return bStaged;
}

void AObolonCity::Cut(const FString& What)
{
    if (What.Contains(TEXT("sky"))) Sky->Hide();
    if (What.Contains(TEXT("capture"))) Fill->SetRealTimeCapture(false);
    if (What.Contains(TEXT("moon"))) { Moon->SetAtmosphereSunLight(false); Moon->SetAffectGlobalIllumination(false); Moon->SetCastShadows(false); Moon->SetWorldScale3D(FVector(1)); Moon->bAffectsWorld = 0; Moon->MarkRenderStateDirty(); }
    if (What.Contains(TEXT("ink"))) Ink->bEnabled = false;
}

float AObolonCity::GetLampPower() const
{
    // Фары разгораются к вечеру: с пяти часов слабо, к темноте во всю силу.
    return FMath::Max(.3f * (1 - FMath::SmoothStep(.45f, .75f, SunAngle())), FObolonHour::Night(Hours)) * 1.5f;
}

float AObolonCity::GetDaylight(FVector& ToSun) const
{
    ToSun = -Sun->GetForwardVector();
    return FMath::Clamp((SunAngle() + .06f) / .4f, 0.f, 1.f) * FMath::Lerp(1.f, .75f, Sky ? Sky->Look().Gloom : 0.f);
}

void AObolonCity::AddHours(float By)
{
    Hours += FMath::Max(0.f, By);
    for (; Hours >= 24; Hours -= 24) if (Sky) Sky->NextDay();
    if (Sky && Sky->Advance(By, 0)) UpdateWet();
    UpdateSun();
}

void AObolonCity::SetWeather(FName State)
{
    if (!Sky) return;
    Sky->Set(State);
    UpdateWet();
    UpdateSun();
}

void AObolonCity::LoadWeather(const FObolonSkyState& State)
{
    if (!Sky) return;
    Sky->SetState(State);
    UpdateWet();
    UpdateSun();
}

void AObolonCity::UpdateWet()
{
    // Не каждый кадр: сорок ступеней от сухого до мокрого глаз не различает.
    const float To = Sky->Look().Wet;
    if (To == Wet || (FMath::Abs(To - Wet) < .025f && To > 0 && To < 1)) return;
    Wet = To;
    for (TActorIterator<AObolonCell> It(GetWorld()); It; ++It) It->SetRain(Wet);
    // Этап 1: общая влажность всех материалов города (MPC_ObolonWorld.Wetness).
    if (UMaterialParameterCollection* World = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/CityMaterials/MPC_ObolonWorld.MPC_ObolonWorld"), nullptr, LOAD_NoWarn | LOAD_Quiet))
        UKismetMaterialLibrary::SetScalarParameterValue(this, World, TEXT("Wetness"), Wet);
}

void AObolonCity::UpdateSun()
{
    const FObolonHour H(Hours, Sky ? Sky->Look().Gloom : 0, Sky ? Sky->Look().Mist : 0);
    if (Sky) Sky->Draw(H, Hours);
    // Поворот света пересчитывает все тени, поэтому он идёт шагами, мельче которых глаз не видит. Сила и цвет меняются каждый кадр.
    auto Light = [Step = FMath::Max(.001f, UObolonDaylight::Get().SunStep)](UDirectionalLightComponent* L, const FRotator& To, float Power, const FLinearColor& Color)
    {
        if (!L->GetComponentRotation().Equals(To, Step)) L->SetWorldRotation(To);
        L->SetIntensity(Power);
        L->SetLightColor(Color);
        if (const bool bOn = Power > .002f; L->IsVisible() != bOn) L->SetVisibility(bOn);
    };
    Light(Sun, H.Sun, H.SunPower, H.SunColor);
    Light(Moon, H.Moon, H.MoonPower, H.MoonColor);
    if (Car) Car->SetHeadlamps(GetLampPower());
    Fill->SetIntensity(H.Fill);
    Haze->SetFogDensity(H.Fog);
    Haze->SetFogInscatteringColor(H.FogColor);
}

void AObolonCity::UpdateEye(const APlayerController* PC, float Dt)
{
    if (!Eye || !PC->PlayerCameraManager) return;
    const FVector At = PC->PlayerCameraManager->GetCameraLocation();
    const auto* Rooms = UObolonInteriorSubsystem::Get(this);
    // Помещение или переход под землёй: ближайшая к камере поверхность города выше неё.
    const bool bRoom = (Rooms && !Rooms->InteriorAt(At).IsNone()) || At.Z < GroundZ(FVector2D(At) / 100, At.Z) - 60;
    const UObolonDaylight& Day = UObolonDaylight::Get();
    RoomShare = FMath::FInterpConstantTo(RoomShare, bRoom ? 1.f : 0.f, Dt, 1 / FMath::Max(.1f, Day.RoomSeconds));
    const FObolonHour H(Hours, Sky->Look().Gloom, Sky->Look().Mist);
    const float Share = FMath::SmoothStep(0.f, 1.f, RoomShare), Middle = FMath::Lerp(H.Ev, H.EvRoom, Share), Span = FMath::Lerp(H.Span, Day.RoomSpan, Share);
    FPostProcessSettings& S = Eye->Settings;
    S.bOverride_AutoExposureMinBrightness = S.bOverride_AutoExposureMaxBrightness = S.bOverride_AutoExposureSpeedUp = S.bOverride_AutoExposureSpeedDown = true;
    S.AutoExposureMinBrightness = Middle - Span;
    S.AutoExposureMaxBrightness = Middle + Span;
    S.AutoExposureSpeedUp = S.AutoExposureSpeedDown = 4;
}

// ---------------------------------------------------------------- Машина

AObolonPawn::AObolonPawn()
{
    PrimaryActorTick.bCanEverTick = true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("CarOrigin")));
    Arm = CreateDefaultSubobject<USpringArmComponent>(TEXT("Arm"));
    Arm->SetupAttachment(RootComponent);
    Arm->TargetArmLength = 835;
    Arm->bDoCollisionTest = true;
    Arm->SetRelativeLocation(FVector(0, 0, 176));
    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
    Camera->SetupAttachment(Arm, USpringArmComponent::SocketName);
    Camera->FieldOfView = 82;
    Vehicle = CreateDefaultSubobject<USceneComponent>(TEXT("Hatchback"));
    Vehicle->SetupAttachment(RootComponent);
    // Кузов держит игрока и пули и ловит луч кнопки «действие».
    Hull = CreateDefaultSubobject<UBoxComponent>(TEXT("Hull"));
    Hull->SetupAttachment(RootComponent);
    Hull->SetRelativeLocation(FVector(0, 0, 80));
    Hull->SetBoxExtent(FVector(216, 92, 76));
    Hull->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Hull->SetCollisionObjectType(ECC_WorldDynamic);
    Hull->SetCollisionResponseToAllChannels(ECR_Ignore);
    Hull->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
    Hull->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
    ObolonUse::Mark(Hull);
    Headlamps = CreateDefaultSubobject<USpotLightComponent>(TEXT("Headlamps"));
    Headlamps->SetupAttachment(RootComponent);
    Headlamps->SetRelativeLocationAndRotation(FVector(232, 0, 86), FRotator(-6, 0, 0));
    Headlamps->SetLightColor(FLinearColor(1, .81f, .48f));
    Headlamps->SetAttenuationRadius(6500);
    Headlamps->SetInnerConeAngle(10);
    Headlamps->SetOuterConeAngle(30);
    // Луч ровный по всей длине: у капота не выгорает и на тридцати метрах ещё светит.
    Headlamps->SetUseInverseSquaredFalloff(false);
    Headlamps->SetLightFalloffExponent(3);
    Headlamps->SetCastShadows(false);
    Headlamps->SetVisibility(false); // горят, пока в машине водитель
    CreateDefaultSubobject<UNavigationInvokerComponent>(TEXT("LocalNav"));
}

void AObolonPawn::BeginPlay()
{
    Super::BeginPlay();
    auto Model = [&](int32 Shape, FVector P, FVector Size, uint32 RGB, double Roll = 0)
    {
        UStaticMeshComponent* C = AddComp<UStaticMeshComponent>(this, Vehicle);
        C->SetStaticMesh(Primitive(Shape));
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->SetRelativeTransform(FTransform(FRotator(0, 0, Roll), P, Size));
        C->bReceivesDecals = false;
        Colour(C, RGB);
        C->RegisterComponent();
    };
    Model(0, {0, 0, 66}, {4.32, 1.84, .74}, 0xca4932);
    Model(0, {-24, 0, 119}, {2.29, 1.62, .57}, 0x263d50);
    Model(0, {-24, 0, 150}, {2.33, 1.69, .09}, 0xdc643b);
    for (int32 I : {-1, 1})
    {
        for (int32 J : {-1, 1}) Model(1, {I * 142., J * 89., 37}, {.72, .72, .23}, 0x222831, 90);
        Model(0, {-216, I * 62., 75}, {.04, .47, .16}, 0xffb265);
        Model(0, {216, I * 62., 75}, {.04, .47, .16}, 0xfff0cb);
    }
}

void AObolonPawn::SetHeadlamps(float Intensity) { if (Headlamps->Intensity != Intensity) Headlamps->SetIntensity(Intensity); }

void AObolonPawn::SetAt(FVector2D P, float NewYaw, double NearZ)
{
    Level = NearZ;
    XY = P;
    Yaw = NewYaw;
    Look = Speed = 0;
    Reposition();
}

void AObolonPawn::Reposition()
{
    const AObolonCity* City = AObolonCity::Get(this);
    if (!City) return;
    // Высота и наклон — по четырём колёсам, а не по одной точке под серединой.
    const FVector2D Ahead(FMath::Cos(FMath::DegreesToRadians(Yaw)), FMath::Sin(FMath::DegreesToRadians(Yaw))), Right(-Ahead.Y, Ahead.X);
    double Z[2][2];
    for (int32 I : {0, 1}) for (int32 J : {0, 1}) Z[I][J] = City->GroundZ(XY + Ahead * (I ? 1.42 : -1.42) + Right * (J ? .89 : -.89), Level);
    Level = (Z[0][0] + Z[0][1] + Z[1][0] + Z[1][1]) / 4;
    SetActorLocationAndRotation(FVector(XY.X * 100, XY.Y * 100, Level + 5), FRotator(0, Yaw, 0));
    const FRotator Tilt(FMath::RadiansToDegrees(FMath::Atan2((Z[1][0] + Z[1][1] - Z[0][0] - Z[0][1]) / 2, 284.)), 0, FMath::RadiansToDegrees(FMath::Atan2((Z[0][0] + Z[1][0] - Z[0][1] - Z[1][1]) / 2, 178.)));
    Lean = Speed == 0 ? Tilt : FMath::RInterpTo(Lean, Tilt.GetNormalized(), GetWorld()->GetDeltaSeconds(), 9);
    Vehicle->SetRelativeRotation(FRotator(FMath::Clamp(Lean.Pitch, -14, 14), 0, FMath::Clamp(-Lean.Roll, -10, 10)));
    Arm->SetRelativeRotation(FRotator(-13, Look, 0));
}

void AObolonPawn::OnUsed_Implementation(AActor* User)
{
    // Пересаживаемся в следующем кадре: сейчас движок ещё разбирает ввод персонажа.
    TWeakObjectPtr<AObolonCharacter> Who = Cast<AObolonCharacter>(User);
    GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this, Who] { if (Who.IsValid()) EnterVehicle(Who.Get()); }));
}

void AObolonPawn::GetInteractionData(const AActor* User, FObolonInteractionData& D) const
{
    const auto& S = UObolonInteractionSettings::Get();
    FText Why;
    D.DisplayName = FText::FromString(TEXT("Машина"));
    D.ObjectID = TEXT("Car");
    D.MaxDistance = S.VehicleDistance;
    D.Priority = S.PriorityVehicle;
    ObolonUse::Fill(D, TEXT("Car.Enter"), EObolonInteractionType::Drive, FText::FromString(TEXT("Сесть за руль")));
    if (!CanEnterVehicle(Cast<AObolonCharacter>(User), Why)) ObolonUse::Deny(D, Why);
}

void AObolonPawn::FillCard(const AActor* User, FObolonCard& Card) const
{
    const bool bLit = Headlamps->IsVisible();
    FText Why;
    CanEnterVehicle(Cast<AObolonCharacter>(User), Why);
    Card.Name = FText::FromString(TEXT("Машина"));
    Card.About = FText::FromString(TEXT("На ходу"));
    Card.State = FText::FromString(bLit ? TEXT("Фары горят") : TEXT("Фары выключены"));
    Card.Add(TEXT("Main"), EObolonInteractionType::Drive, FText::FromString(TEXT("Сесть за руль")), Why);
    Card.Add(TEXT("Lamps"), bLit ? EObolonInteractionType::SwitchOff : EObolonInteractionType::SwitchOn, FText::FromString(bLit ? TEXT("Выключить фары") : TEXT("Включить фары")), Driver ? Why : FText());
}

void AObolonPawn::PickAction(AActor* User, FName Id)
{
    if (Id != TEXT("Lamps") || Driver) return;
    Headlamps->SetVisibility(!Headlamps->IsVisible());
    ObolonState::Play(this, TEXT("Handle"), .3f);
}

void AObolonPawn::GetExitData(FObolonInteractionData& D) const
{
    FText Why;
    D.DisplayName = FText::FromString(TEXT("Машина"));
    D.ObjectID = TEXT("Car");
    ObolonUse::Fill(D, TEXT("Car.Exit"), EObolonInteractionType::Exit, FText::FromString(TEXT("Выйти")));
}

bool AObolonPawn::CanEnterVehicle(const AObolonCharacter* Who, FText& Why) const
{
    if (Driver) { Why = FText::FromString(TEXT("Занято")); return false; }
    return Who && Cast<APlayerController>(Who->GetController()) && !Who->Stats->IsDead();
}

bool AObolonPawn::EnterVehicle(AObolonCharacter* Who)
{
    FText Why;
    if (!CanEnterVehicle(Who, Why)) return false;
    APlayerController* PC = Cast<APlayerController>(Who->GetController());
    Driver = Who;
    Who->SetActorHiddenInGame(true);
    Who->SetActorEnableCollision(false);
    PC->Possess(this);
    Headlamps->SetVisibility(true);
    Who->GetCharacterMovement()->StopMovementImmediately();
    Who->GetCharacterMovement()->DisableMovement();
    EnterTime = GetWorld()->GetTimeSeconds();
    return true;
}

bool AObolonPawn::GetExitTransform(FTransform& Out) const
{
    const AObolonCity* City = AObolonCity::Get(this);
    if (!City || !Driver) return false;
    const FVector2D Dir(FMath::Cos(FMath::DegreesToRadians(Yaw)), FMath::Sin(FMath::DegreesToRadians(Yaw))), Side(-Dir.Y, Dir.X);
    FCollisionQueryParams Q(TEXT("ObolonExit"), true, this);
    Q.AddIgnoredActor(Driver);
    // Водительская дверь, пассажирская, сзади, спереди.
    for (const FVector2D& O : {FVector2D(0, -1.7), FVector2D(0, 1.7), FVector2D(-3, 0), FVector2D(3, 0)})
    {
        const FVector2D P = XY + Dir * O.X + Side * O.Y;
        const FVector From = GetActorLocation() + FVector(0, 0, 110), Over(P.X * 100, P.Y * 100, From.Z);
        FHitResult Wall, Floor;
        if (!City->Allows(P) || GetWorld()->LineTraceSingleByChannel(Wall, From, Over, ECC_Pawn, Q)) continue;
        if (!GetWorld()->LineTraceSingleByChannel(Floor, Over, Over - FVector(0, 0, 300), ECC_Pawn, Q)) continue;
        if (GetWorld()->OverlapBlockingTestByChannel(Floor.ImpactPoint + FVector(0, 0, 97), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(34, 90), Q)) continue;
        Out = FTransform(FRotator(0, Yaw, 0), Floor.ImpactPoint);
        return true;
    }
    return false;
}

bool AObolonPawn::CanExitVehicle(FText& Why) const
{
    FTransform At;
    if (Driver && GetExitTransform(At)) return true;
    Why = FText::FromString(TEXT("Выйти некуда"));
    return false;
}

bool AObolonPawn::ExitVehicle()
{
    AObolonCity* City = AObolonCity::Get(this);
    AController* PC = GetController();
    FTransform At;
    if (!City || !PC || !GetExitTransform(At)) return false;
    AObolonCharacter* Who = Driver;
    Driver = nullptr;
    Headlamps->SetVisibility(false);
    Speed = Look = 0;
    Reposition();
    Who->SetActorHiddenInGame(false);
    Who->SetActorEnableCollision(true);
    PC->Possess(Who);
    City->PlaceOnFoot(Who, FVector2D(At.GetLocation()) / 100, Yaw, At.GetLocation().Z);
    return true;
}

void AObolonPawn::Tick(float Dt)
{
    Super::Tick(Dt);
    APlayerController* PC = Cast<APlayerController>(GetController());
    AObolonCity* City = AObolonCity::Get(this);
    if (!PC || !City) return;
    Dt = FMath::Min(Dt, .1f);
    // Пауза, чтобы нажатие, которым сели, не высадило сразу же.
    const auto& Hands = UObolonInteractionSettings::Get();
    if (Hands.JustPressed(PC, Hands.InteractKeys) && GetWorld()->GetTimeSeconds() - EnterTime > .2)
    {
        FText Why;
        if (CanExitVehicle(Why) && ExitVehicle()) return;
        if (AObolonPlayer* Me = Cast<AObolonPlayer>(PC)) Me->Say(Why);
    }
    if (PC->WasInputKeyJustPressed(EKeys::R)) { City->ResetRun(); return; }

    auto Down = [&](FKey Key) { return PC->IsInputKeyDown(Key) ? 1.f : 0.f; };
    const float Throttle = Down(EKeys::W) - Down(EKeys::S), Steer = Down(EKeys::D) - Down(EKeys::A);
    const bool bBrake = PC->IsInputKeyDown(EKeys::SpaceBar);
    const float Max = (City->ReadGrid(XY) & 4096) ? 29.f : 9.f;
    Speed = FMath::FInterpConstantTo(Speed, bBrake ? 0.f : Throttle * (Throttle < 0 ? 10.f : Max), Dt, bBrake ? 24.f : Throttle == 0 ? 4.f : 9.f);
    // Углы кузова: можно ли им попасть из одного положения в другое. Ступень выше 35 см — подпорная стена, ограждение
    // путепровода или его опора: на неё не заехать и с неё не упасть.
    auto Fits = [&](const FVector2D& From, float FromYaw, const FVector2D& To, float ToYaw)
    {
        const FVector2D A(FMath::Cos(FMath::DegreesToRadians(FromYaw)), FMath::Sin(FMath::DegreesToRadians(FromYaw))), B(FMath::Cos(FMath::DegreesToRadians(ToYaw)), FMath::Sin(FMath::DegreesToRadians(ToYaw)));
        for (double U : {-2.25, 2.25}) for (double V : {-1.06, 1.06})
        {
            const FVector2D Old = From + A * U + FVector2D(-A.Y, A.X) * V, New = To + B * U + FVector2D(-B.Y, B.X) * V;
            if (!City->Allows(New) || FMath::Abs(City->GroundZ(New, Level) - City->GroundZ(Old, Level)) >= 35) return false;
        }
        return true;
    };
    // Поворот, при котором угол кузова зашёл бы в стену, не выполняется: иначе машину заклинивало насовсем.
    if (const float Turned = Yaw + Steer * Dt * FMath::Clamp(Speed * 13.f, -74.f, 74.f) / (1 + FMath::Abs(Speed) * .025f); Turned != Yaw && Fits(XY, Yaw, XY, Turned)) Yaw = Turned;
    Look = (Down(EKeys::Right) - Down(EKeys::Left)) * 78;

    const FVector2D Dir(FMath::Cos(FMath::DegreesToRadians(Yaw)), FMath::Sin(FMath::DegreesToRadians(Yaw)));
    const int32 Steps = FMath::Max(1, FMath::CeilToInt(FMath::Abs(Speed) * Dt / .34f));
    // Стены и воду знает сетка карты, а ворота и шлагбаумы бывают открыты и закрыты: их видит отдельный канал.
    const FCollisionQueryParams Q(TEXT("ObolonDrive"), false, this);
    auto Gate = [&](const FVector2D& P) { return GetWorld()->OverlapBlockingTestByChannel(FVector(P.X * 100, P.Y * 100, GetActorLocation().Z + 85), FRotator(0, Yaw, 0).Quaternion(), ObolonUse::Drive, FCollisionShape::MakeBox(FVector(222, 100, 60)), Q); };
    const bool bInGate = Speed != 0 && Gate(XY);
    for (int32 I = 0; I < Steps; ++I)
    {
        const FVector2D P = XY + Dir * (Speed * Dt / Steps);
        bool bOk = City->Allows(P) && Fits(XY, Yaw, P, Yaw);
        if (bOk && !bInGate && Speed != 0) bOk = !Gate(P);
        if (!bOk) { Speed = 0; break; }
        XY = P;
    }
    Reposition();
}
