using UnrealBuildTool;
public class EternumServerTarget : TargetRules {
 public EternumServerTarget(TargetInfo Target) : base(Target) {
 Type = TargetType.Server;
 DefaultBuildSettings = BuildSettingsVersion.Latest;
 ExtraModuleNames.Add("Eternum");
 }
}
