using UnrealBuildTool;
using System.IO;
public class ApexGT : ModuleRules
{
    public ApexGT(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[]{"Core","CoreUObject","Engine","InputCore","ProceduralMeshComponent"});
        PrivateDependencyModuleNames.AddRange(new[]{"Json","Slate","SlateCore","ApplicationCore","RenderCore","RHI","ImageWrapper","ImageCore","AudioMixer","VorbisAudioDecoder"});
        if (Target.bBuildEditor)
            PrivateDependencyModuleNames.AddRange(new[]{"UnrealEd","MeshDescription","StaticMeshDescription","AssetRegistry","MaterialEditor"});
        string thirdParty = Path.GetFullPath(Path.Combine(ModuleDirectory, "../../ThirdParty"));
        PrivateIncludePaths.Add(thirdParty);
        PublicAdditionalLibraries.Add(Path.Combine(thirdParty,"DriveJS.lib"));
        PublicSystemLibraries.AddRange(new[]{"dinput8.lib","dxguid.lib"});
    }
}
