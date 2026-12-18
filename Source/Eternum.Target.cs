using UnrealBuildTool;
public class EternumTarget : TargetRules {
 public EternumTarget(TargetInfo Target) : base(Target) {
 Type = TargetType.Game;
 DefaultBuildSettings = BuildSettingsVersion.Latest;
 ExtraModuleNames.Add("Eternum");
 }
}
