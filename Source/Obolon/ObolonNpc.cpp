#include "ObolonNpc.h"
#include "ObolonVoice.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInterface.h"
#include "Rendering/SkeletalMeshRenderData.h"

UObolonNpc* UObolonNpc::Find(FName Id)
{
    if (Id.IsNone()) return nullptr;
    const FString Name = FString::Printf(TEXT("DA_NPC_%s"), *Id.ToString());
    return LoadObject<UObolonNpc>(nullptr, *FString::Printf(TEXT("/Game/Obolon/NPC/%s.%s"), *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
}

int32 UObolonNpc::CountTriangles(const USkeletalMesh* Mesh, int32 Lod)
{
    const FSkeletalMeshRenderData* D = Mesh ? Mesh->GetResourceForRendering() : nullptr;
    return D && D->LODRenderData.IsValidIndex(Lod) ? D->LODRenderData[Lod].GetTotalFaces() : 0;
}
