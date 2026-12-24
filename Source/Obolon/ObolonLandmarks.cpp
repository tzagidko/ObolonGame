#include "ObolonLandmarks.h"
#include "Obolon.h"
#include "ObolonEnvironment.h"
#include "Misc/CommandLine.h"
#include "Misc/Crc.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Serialization/MemoryReader.h"

DEFINE_LOG_CATEGORY_STATIC(LogObolonSites, Log, All);

namespace
{
    FString SitePath(const FString& Name) { return FPaths::ProjectContentDir() / TEXT("Obolon/Sites") / Name; }

    bool InSiteRing(const TArray<FVector2D>& Ring, const FVector2D& P)
    {
        bool bIn = false;
        for (int32 I = 0, J = Ring.Num() - 1; I < Ring.Num(); J = I++)
        {
            const FVector2D A = Ring[I], B = Ring[J];
            if ((A.Y > P.Y) != (B.Y > P.Y) && P.X < (B.X - A.X) * (P.Y - A.Y) / (B.Y - A.Y) + A.X) bIn = !bIn;
        }
        return bIn;
    }
}

bool ObolonSites::IsOn()
{
    static const bool bOff = FParse::Param(FCommandLine::Get(), TEXT("ObolonNoSites"));
    return !bOff;
}

TSharedPtr<ObolonSites::FCell> ObolonSites::LoadCell(int32 X, int32 Y, const TArray<uint8>& BaseCell, const FVector& Origin)
{
    const FString File = SitePath(FString::Printf(TEXT("Cells/s%02d_%02d.bin"), X, Y));
    TArray<uint8> Bytes;
    if (!IsOn() || !FPaths::FileExists(File) || !FFileHelper::LoadFileToArray(Bytes, *File)) return nullptr;
    auto Bad = [&File] { UE_LOG(LogObolonSites, Error, TEXT("%s: damaged file"), *File); return TSharedPtr<FCell>(); };
    FMemoryReader R(Bytes);
    auto Fits = [&R](int64 Count, int64 Each) { return !R.IsError() && Count * Each <= R.TotalSize() - R.Tell(); };
    uint32 Magic = 0, Size = 0, Crc = 0, N = 0;
    int32 I = 0, J = 0;
    R << Magic << I << J << Size << Crc << N;
    if (Magic != 0x3153424F || I != X || J != Y || !Fits(N, 12)) return Bad();
    if (Size != uint32(BaseCell.Num()) || Crc != FCrc::MemCrc32(BaseCell.GetData(), BaseCell.Num()))
    {
        UE_LOG(LogObolonSites, Warning, TEXT("%s was baked for another version of the cell. Run Tools/Landmarks/bake.py."), *File);
        return nullptr;
    }
    auto Out = MakeShared<FCell>();
    for (uint32 K = 0; K < N; ++K) { uint32 Slot = 0, From = 0, To = 0; R << Slot << From << To; Out->Tris.FindOrAdd(Slot).Emplace(int32(From), int32(To)); }
    R << N;
    if (!Fits(N, 4)) return Bad();
    for (uint32 K = 0; K < N; ++K) { uint32 Id = 0; R << Id; Out->Instances.Add(Id); }
    R << N;
    if (!Fits(N, 4)) return Bad();
    for (uint32 K = 0; K < N; ++K)
    {
        uint32 Count = 0;
        R << Count;
        if (!Fits(Count, 8)) return Bad();
        TArray<FVector2D>& Ring = Out->Free.AddDefaulted_GetRef();
        for (uint32 U = 0; U < Count; ++U) { float Px = 0, Py = 0; R << Px << Py; Ring.Emplace(Px, Py); }
    }
    R << N;
    if (!Fits(N, 12)) return Bad();
    for (uint32 K = 0; K < N; ++K)
    {
        uint32 Section = 0, V = 0, L = 0;
        R << Section << V << L;
        if (Section < 16 || Section > 31 || L % 3 || !Fits(V, 24) || !Fits(L, 4) || !Fits(24LL * V + 4LL * L, 1)) return Bad();
        FPart& Part = Out->Parts.AddDefaulted_GetRef();
        Part.Section = int32(Section);
        Part.Mesh.bEnableCollision = (1u << (Section - 16) & 0x5D81) != 0; // 16, 23, 24, 26, 27, 28, 30: стены, крыши, ступени, окна и двери; мелкие детали и вывески проходимы
        Part.Mesh.ProcVertexBuffer.SetNum(V);
        for (FProcMeshVertex& Q : Part.Mesh.ProcVertexBuffer)
        {
            float Px = 0, Py = 0, Pz = 0, U0 = 0, V0 = 0;
            uint8 A = 0, B = 0, C = 0, D = 0;
            R << Px << Py << Pz << U0 << V0 << A << B << C << D;
            Q.Position = FVector(Px * 100., Py * 100., Pz * 100.) - Origin;
            Q.Normal = FVector::ZeroVector;
            Q.UV0 = FVector2D(U0, V0);
            Q.Color = FLinearColor::FromSRGBColor(FColor(A, B, C, D)).ToFColor(false);
            Part.Mesh.SectionLocalBox += Q.Position;
        }
        auto& P = Part.Mesh.ProcVertexBuffer;
        Part.Mesh.ProcIndexBuffer.Reserve(L);
        for (uint32 U = 0; U < L; U += 3)
        {
            uint32 A = 0, B = 0, D = 0;
            R << A << B << D;
            if (A >= V || B >= V || D >= V) return Bad();
            const FVector Face = FVector::CrossProduct(P[B].Position - P[A].Position, P[D].Position - P[A].Position).GetSafeNormal();
            P[A].Normal += Face; P[B].Normal += Face; P[D].Normal += Face;
            if (A != B && A != D && B != D) Part.Mesh.ProcIndexBuffer.Append({A, D, B}); // порядок вершин как в ReadCell
        }
        for (FProcMeshVertex& Q : P) if (!Q.Normal.Normalize()) Q.Normal = FVector::UpVector;
    }
    return R.IsError() ? Bad() : TSharedPtr<FCell>(Out);
}

void ObolonSites::Clear(const FCell& Site, ObolonEnv::FCell& Layer, FIntPoint Tile)
{
    if (Site.Free.IsEmpty()) return;
    auto Taken = [&Site](const FVector2D& P) { for (const auto& Ring : Site.Free) if (InSiteRing(Ring, P)) return true; return false; };
    auto At = [](const FVector3f& P) { return FVector2D(P.X, P.Y) / 100; };
    Layer.Items.RemoveAll([&](const ObolonEnv::FItem& O) { return !(O.Flags & ObolonEnv::Under) && Taken(At(O.P)); });
    Layer.Lights.RemoveAll([&](const ObolonEnv::FLight& O) { return Taken(At(O.P)); });
    Layer.Decals.RemoveAll([&](const ObolonEnv::FDecal& O) { return Taken(At(O.P)); });

    FVector2D Corner;
    double Side = 0;
    int32 Num = 0;
    AObolonCity::GetCells(Corner, Side, Num);
    Corner += FVector2D(Tile) * Side;
    constexpr int32 Cells = ObolonEnv::FCell::Side;
    const double Pitch = Side / Cells;
    if (Layer.Raster.Num() != Cells * Cells * 2) return;
    for (const auto& Ring : Site.Free)
    {
        const FBox2D Box(Ring);
        const int32 I0 = FMath::Max(0, FMath::FloorToInt32((Box.Min.X - Corner.X) / Pitch)), I1 = FMath::Min(Cells - 1, FMath::FloorToInt32((Box.Max.X - Corner.X) / Pitch));
        const int32 J0 = FMath::Max(0, FMath::FloorToInt32((Box.Min.Y - Corner.Y) / Pitch)), J1 = FMath::Min(Cells - 1, FMath::FloorToInt32((Box.Max.Y - Corner.Y) / Pitch));
        for (int32 J = J0; J <= J1; ++J) for (int32 I = I0; I <= I1; ++I)
        {
            if (!InSiteRing(Ring, Corner + FVector2D(I + .5, J + .5) * Pitch)) continue;
            uint8& Surface = Layer.Raster[2 * (J * Cells + I)]; // младшие 4 бита — поверхность, старшие — территория
            Surface = (Surface & 0xf0) | uint8(ObolonEnv::Blocked);
        }
    }
}

void ObolonSites::PatchGround(TArray<uint8>& Grid)
{
    const FString File = SitePath(TEXT("Ground.bin"));
    TArray<uint8> Bytes;
    if (!IsOn() || !FPaths::FileExists(File) || !FFileHelper::LoadFileToArray(Bytes, *File)) return;
    FMemoryReader R(Bytes);
    uint32 Magic = 0, N = 0;
    R << Magic << N;
    if (Magic != 0x3147424F || int64(N) * 8 != R.TotalSize() - R.Tell()) { UE_LOG(LogObolonSites, Error, TEXT("%s: damaged file"), *File); return; }
    for (uint32 K = 0; K < N; ++K)
    {
        uint32 At = 0;
        uint16 On = 0, Off = 0;
        R << At << On << Off;
        const int64 Byte = int64(At) * 2;
        if (Byte + 1 >= Grid.Num()) continue;
        uint16 V = uint16(Grid[Byte] | uint16(Grid[Byte + 1]) << 8);
        V = uint16((V & ~Off) | On);
        Grid[Byte] = uint8(V & 255);
        Grid[Byte + 1] = uint8(V >> 8);
    }
}
