using UnrealBuildTool;
public class EternumEditorTarget : TargetRules {
 public EternumEditorTarget(TargetInfo Target) : base(Target) {
 Type = TargetType.Editor;
 DefaultBuildSettings = BuildSettingsVersion.Latest;
 ExtraModuleNames.Add("Eternum");
 }
}
