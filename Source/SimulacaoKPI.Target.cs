using UnrealBuildTool;

public class SimulacaoKPITarget : TargetRules
{
	public SimulacaoKPITarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V5;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("SimulacaoKPI");
	}
}
