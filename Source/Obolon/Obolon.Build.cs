using UnrealBuildTool;
public class Obolon : ModuleRules
{
    public Obolon(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        // Every .cpp on its own: UBT regroups unity files after each edit, and names from anonymous namespaces of different files then collide.
        bUseUnity = false;
        PublicDependencyModuleNames.AddRange(new string[] {"Core","CoreUObject","Engine","InputCore","EnhancedInput","ProceduralMeshComponent","NavigationSystem","Landscape","PCG","UMG","Slate","SlateCore","AIModule","GameplayTasks","Niagara"});
        PrivateDependencyModuleNames.Add("AssetRegistry"); // folders read ahead of time (ObolonPreload.cpp)
        PrivateDependencyModuleNames.Add("JsonUtilities"); // Buildings.json, Interiors.json, Objects.json (ObolonInterior.cpp)
        // Landscape editing in the editor (Tools/UE_District.py): LandscapeEdit.h pulls in the foliage module.
        if (Target.bBuildEditor) PrivateDependencyModuleNames.Add("Foliage");
        if (Target.bBuildEditor) PrivateDependencyModuleNames.AddRange(new string[] {"MeshDescription", "StaticMeshDescription"}); // vertices of weapon models in the carry check (ObolonCarryCheck.cpp)
        PrivateDependencyModuleNames.Add("Json"); // Content/District/District.json: district probe and minimap
        PrivateDependencyModuleNames.Add("RenderCore"); // GWhiteTexture for the minimap triangles
        PrivateDependencyModuleNames.AddRange(new string[] {"Chaos", "PhysicsCore"}); // collision triangles of a cell in the map check (ObolonProbeStation.cpp)
        PrivateDependencyModuleNames.Add("ImageWrapper"); // JPEG frames of Tools/WalkFilm.bat (ObolonWalkFilm.cpp)
        PrivateDependencyModuleNames.Add("RHI"); // GPU frame time for Tools/Shots.ps1 (ObolonShots.cpp)
    }
}
