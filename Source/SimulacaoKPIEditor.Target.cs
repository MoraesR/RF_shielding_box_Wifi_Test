using UnrealBuildTool;

public class SimulacaoKPIEditorTarget : TargetRules
{
	public SimulacaoKPIEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V5;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("SimulacaoKPI");
	}
}
