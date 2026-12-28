using UnrealBuildTool;
public class Eternum : ModuleRules {
 public Eternum(ReadOnlyTargetRules Target) : base(Target) {
 PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
 PublicDependencyModuleNames.AddRange(new string[]{"Core","CoreUObject","Engine","InputCore","AIModule","NetCore","PhysicsCore","RenderCore","SlateCore","Slate"});
 }
}

