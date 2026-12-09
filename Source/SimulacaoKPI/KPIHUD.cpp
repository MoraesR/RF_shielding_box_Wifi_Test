#include "KPIHUD.h"
#include "KPIBenchActor.h"
#include "KPIPlayerController.h"
#include "KPISetupModule.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	const FLinearColor ColGlassFill(0.04f, 0.08f, 0.13f, 0.78f);
	const FLinearColor ColGlassHeader(0.07f, 0.14f, 0.22f, 0.85f);
	const FLinearColor ColCyanBorder(0.30f, 0.74f, 0.94f, 0.62f);
	const FLinearColor ColCyanBright(0.28f, 0.88f, 1.00f, 0.95f);
	const FLinearColor ColTextMain(0.92f, 0.96f, 1.00f, 1.00f);
	const FLinearColor ColTextMuted(0.66f, 0.78f, 0.88f, 0.95f);
	const FLinearColor ColDivider(0.35f, 0.62f, 0.80f, 0.28f);
}

AKPIBenchActor* AKPIHUD::FindBench()
{
	if (AKPIPlayerController* PC = Cast<AKPIPlayerController>(GetOwningPlayerController()))
	{
		if (AKPIBenchActor* Active = PC->GetActiveBench())
		{
			return Active;
		}
	}
	if (!CachedBench.IsValid())
	{
		CachedBench = Cast<AKPIBenchActor>(UGameplayStatics::GetActorOfClass(GetWorld(), AKPIBenchActor::StaticClass()));
	}
	return CachedBench.Get();
}

bool AKPIHUD::HandleMouseClick(const FVector2D& MousePos)
{
	AKPIBenchActor* Bench = FindBench();
	if (!Bench)
	{
		return false;
	}

	for (const FKPIModuleHitBox& Box : ModuleHitBoxes)
	{
		if (Box.Bounds.IsInside(MousePos))
		{
			const TArray<TObjectPtr<UKPISetupModule>>& Modules = Bench->GetRegisteredModules();
			if (Modules.IsValidIndex(Box.ModuleIndex) && IsValid(Modules[Box.ModuleIndex]))
			{
				UKPISetupModule* Mod = Modules[Box.ModuleIndex];
				if (Mod->IsCoupled())
				{
					Bench->DecoupleModule(Mod);
				}
				else
				{
					Bench->CoupleModule(Mod);
				}
				return true;
			}
		}
	}
	return false;
}

void AKPIHUD::DrawGlassPanel(float X, float Y, float W, float H, const FLinearColor& BorderCol, const FLinearColor& FillCol, bool bTopAccent)
{
	// Main translucent glass body
	DrawRect(FillCol, X, Y, W, H);

	// Subtle top glass sheen
	DrawRect(FLinearColor(0.20f, 0.45f, 0.65f, 0.08f), X + 1.0f, Y + 1.0f, W - 2.0f, FMath::Min(28.0f, H * 0.35f));

	// Outer crisp glowing border
	const float T = 1.4f;
	DrawLine(X, Y, X + W, Y, BorderCol, T);
	DrawLine(X, Y + H, X + W, Y + H, BorderCol, T);
	DrawLine(X, Y, X, Y + H, BorderCol, T);
	DrawLine(X + W, Y, X + W, Y + H, BorderCol, T);

	// Bright cyan corner accents + top highlight bar
	if (bTopAccent)
	{
		const FLinearColor AccentCol(BorderCol.R * 1.15f, BorderCol.G * 1.15f, BorderCol.B * 1.15f, 0.85f);
		const float CornerLen = FMath::Min(18.0f, W * 0.15f);
		DrawLine(X, Y, X + CornerLen, Y, AccentCol, 2.2f);
		DrawLine(X + W - CornerLen, Y, X + W, Y, AccentCol, 2.2f);
		DrawLine(X, Y + H, X + CornerLen, Y + H, AccentCol, 2.0f);
		DrawLine(X + W - CornerLen, Y + H, X + W, Y + H, AccentCol, 2.0f);
	}
}

void AKPIHUD::DrawDivider(float X, float Y, float W)
{
	DrawLine(X, Y, X + W, Y, ColDivider, 1.0f);
}

void AKPIHUD::DrawKeycap(float X, float Y, float W, float H, const FString& KeyText, const FString& DescText)
{
	// Pill frame for the hotkey + description
	DrawRect(FLinearColor(0.09f, 0.16f, 0.24f, 0.72f), X, Y, W, H);
	DrawLine(X, Y, X + W, Y, FLinearColor(0.32f, 0.62f, 0.82f, 0.35f), 1.0f);
	DrawLine(X, Y + H, X + W, Y + H, FLinearColor(0.32f, 0.62f, 0.82f, 0.35f), 1.0f);
	DrawLine(X, Y, X, Y + H, FLinearColor(0.32f, 0.62f, 0.82f, 0.35f), 1.0f);
	DrawLine(X + W, Y, X + W, Y + H, FLinearColor(0.32f, 0.62f, 0.82f, 0.35f), 1.0f);

	DrawText(KeyText, ColCyanBright, X + 5.0f, Y + 3.0f, GEngine->GetSmallFont(), 0.82f);

	float KeyW = 0.0f, KeyH = 0.0f;
	GetTextSize(KeyText, KeyW, KeyH, GEngine->GetSmallFont(), 0.82f);
	DrawText(DescText, ColTextMain, X + 8.0f + KeyW, Y + 3.0f, GEngine->GetSmallFont(), 0.82f);
}

void AKPIHUD::DrawToggleSwitch(float X, float Y, float W, float H, bool bOn, bool bHighlighted)
{
	const FLinearColor TrackCol = bOn
		? FLinearColor(0.10f, 0.58f, 0.42f, 0.90f)
		: FLinearColor(0.14f, 0.18f, 0.24f, 0.85f);
	const FLinearColor BorderCol = bHighlighted
		? ColCyanBright
		: (bOn ? FLinearColor(0.28f, 0.95f, 0.68f, 0.85f) : FLinearColor(0.40f, 0.48f, 0.56f, 0.55f));

	DrawRect(TrackCol, X, Y, W, H);
	DrawLine(X, Y, X + W, Y, BorderCol, 1.2f);
	DrawLine(X, Y + H, X + W, Y + H, BorderCol, 1.2f);
	DrawLine(X, Y, X, Y + H, BorderCol, 1.2f);
	DrawLine(X + W, Y, X + W, Y + H, BorderCol, 1.2f);

	// Sliding knob
	const float Pad = 2.0f;
	const float KnobSize = H - Pad * 2.0f;
	const float KnobX = bOn ? (X + W - KnobSize - Pad) : (X + Pad);
	const FLinearColor KnobCol = bOn ? FLinearColor(0.88f, 1.0f, 0.95f, 1.0f) : FLinearColor(0.55f, 0.62f, 0.70f, 0.95f);
	DrawRect(KnobCol, KnobX, Y + Pad, KnobSize, KnobSize);
}

void AKPIHUD::DrawSignalBars(float X, float Y, float RSSIDBm)
{
	const int32 ActiveBars = (RSSIDBm > -50.0f) ? 4 : ((RSSIDBm > -65.0f) ? 3 : ((RSSIDBm > -78.0f) ? 2 : ((RSSIDBm > -88.0f) ? 1 : 0)));
	const FLinearColor ActiveCol = (ActiveBars >= 3) ? FLinearColor(0.25f, 0.95f, 0.58f, 1.0f)
		: ((ActiveBars == 2) ? FLinearColor(1.0f, 0.78f, 0.22f, 1.0f) : FLinearColor(1.0f, 0.30f, 0.22f, 1.0f));

	for (int32 i = 0; i < 4; ++i)
	{
		const float BarH = 4.0f + i * 3.5f;
		const float BarX = X + i * 6.0f;
		const float BarY = Y + (14.5f - BarH);
		const FLinearColor Col = (i < ActiveBars) ? ActiveCol : FLinearColor(0.25f, 0.34f, 0.42f, 0.55f);
		DrawRect(Col, BarX, BarY, 4.0f, BarH);
	}
}

void AKPIHUD::DrawWiFiIcon(float CenterX, float CenterY, float Scale, const FLinearColor& Color)
{
	// Center dot
	DrawRect(Color, CenterX - 2.2f * Scale, CenterY - 2.2f * Scale, 4.4f * Scale, 4.4f * Scale);

	// 3 concentric upper arcs
	const float Radii[3] = { 8.0f * Scale, 14.5f * Scale, 21.0f * Scale };
	const int32 Segs = 12;
	const float StartDeg = -138.0f;
	const float EndDeg = -42.0f;

	for (int32 r = 0; r < 3; ++r)
	{
		const float Rad = Radii[r];
		for (int32 s = 0; s < Segs; ++s)
		{
			const float A0 = FMath::DegreesToRadians(FMath::Lerp(StartDeg, EndDeg, static_cast<float>(s) / Segs));
			const float A1 = FMath::DegreesToRadians(FMath::Lerp(StartDeg, EndDeg, static_cast<float>(s + 1) / Segs));
			const float X0 = CenterX + FMath::Cos(A0) * Rad;
			const float Y0 = CenterY + FMath::Sin(A0) * Rad;
			const float X1 = CenterX + FMath::Cos(A1) * Rad;
			const float Y1 = CenterY + FMath::Sin(A1) * Rad;
			DrawLine(X0, Y0, X1, Y1, Color, 2.2f * Scale);
		}
	}
}

void AKPIHUD::DrawHUD()
{
	Super::DrawHUD();

	if (!Canvas)
	{
		return;
	}

	AKPIBenchActor* Bench = FindBench();
	if (!Bench)
	{
		return;
	}

	// 1. 3D-projected AR Callouts & Floating Banner behind the 2D side panels
	DrawWorldARCallouts(Bench);

	// 2. Top Centered Floating Glass Pills
	DrawTopHeaderPills(Bench);

	// 3. Left Telemetry + Data Quality Gate Cards
	DrawTelemetryPanel(Bench);

	// 4. Right Controls (Keycaps) + Modular Setup (Toggle Switches) Cards
	DrawControlsPanel(Bench);
	DrawModulesPanel(Bench);

	// 5. Bottom Centered Holographic Real-Time Graph
	DrawLiveGraph(Bench);
}

void AKPIHUD::DrawTopHeaderPills(AKPIBenchActor* Bench)
{
	const FKPIConfig& Cfg = Bench->GetConfig();
	const FKPITelemetrySample& Sample = Bench->GetCurrentSample();

	// Primary Top Floating Pill
	const FString Header = FString::Printf(
		TEXT("FOCO: %s   |   PRESET: %s   |   BANDA: %s   |   VEL: %.0fx   |   RODADA #%d   |   t = %.0fs"),
		*Bench->BenchLabel,
		*KPIHelpers::PresetToString(Cfg.ActivePreset),
		*KPIHelpers::BandToString(Cfg.Band),
		Cfg.TimeScale,
		Sample.RunIndex,
		Sample.SimTimeSec
	);

	float TextW = 0.0f, TextH = 0.0f;
	GetTextSize(Header, TextW, TextH, GEngine->GetSmallFont(), 0.98f);
	const float PillW = FMath::Clamp(TextW + 38.0f, 520.0f, Canvas->SizeX - 40.0f);
	const float PillH = 30.0f;
	const float PillX = (Canvas->SizeX - PillW) * 0.5f;
	const float PillY = 12.0f;

	DrawGlassPanel(PillX, PillY, PillW, PillH, ColCyanBorder, FLinearColor(0.03f, 0.07f, 0.12f, 0.84f), true);
	DrawText(Header, ColTextMain, PillX + (PillW - TextW) * 0.5f, PillY + 7.0f, GEngine->GetSmallFont(), 0.98f);

	// Secondary Sub-Pill: Toast > A/B Comparison > Quick DUT/Module Hint
	FString SubText;
	FLinearColor SubColor = ColTextMuted;
	FLinearColor SubBorder = FLinearColor(0.30f, 0.65f, 0.85f, 0.45f);

	if (Bench->GetToastTimer() > 0.0f && !Bench->GetToastMessage().IsEmpty())
	{
		SubText = Bench->GetToastMessage();
		SubColor = FLinearColor(0.95f, 0.99f, 1.0f);
		SubBorder = ColCyanBright;
	}
	else if (AKPIPlayerController* PC = Cast<AKPIPlayerController>(GetOwningPlayerController()))
	{
		TArray<AKPIBenchActor*> AllBenches;
		PC->GetAllBenches(AllBenches);
		if (AllBenches.Num() >= 2)
		{
			const FKPITelemetrySample& SA = AllBenches[0]->GetCurrentSample();
			const FKPITelemetrySample& SB = AllBenches[1]->GetCurrentSample();
			const float DeltaMbps = SB.ThroughputMbps - SA.ThroughputMbps;
			const float DeltaBatC = SB.BatteryTempC - SA.BatteryTempC;

			SubText = FString::Printf(
				TEXT("A/B: [%s] %.0f Mbps (%.1f C)   VS   [%s] %.0f Mbps (%.1f C)   |   DELTA: %+.0f Mbps (%+.1f C)   |   [TAB] Foco"),
				*AllBenches[0]->BenchLabel, SA.ThroughputMbps, SA.BatteryTempC,
				*AllBenches[1]->BenchLabel, SB.ThroughputMbps, SB.BatteryTempC,
				DeltaMbps, DeltaBatC
			);
			SubColor = (DeltaMbps >= 0.0f) ? FLinearColor(0.45f, 0.96f, 0.65f) : FLinearColor(1.0f, 0.78f, 0.35f);
		}
	}

	if (SubText.IsEmpty())
	{
		SubText = FString::Printf(
			TEXT("%s   |   DUT: %s (%s)   |   [J/K] DUT   |   [ [ / ] ]+[O] Modulos   |   [M] Cursor Mouse"),
			*Bench->BenchLabel, *Cfg.ActiveDUT.ProfileId, *Cfg.ActiveDUT.Tier
		);
	}

	float SubW = 0.0f, SubH = 0.0f;
	GetTextSize(SubText, SubW, SubH, GEngine->GetSmallFont(), 0.88f);
	const float SubPillW = FMath::Clamp(SubW + 34.0f, 440.0f, Canvas->SizeX - 60.0f);
	const float SubPillH = 24.0f;
	const float SubPillX = (Canvas->SizeX - SubPillW) * 0.5f;
	const float SubPillY = PillY + PillH + 6.0f;

	DrawGlassPanel(SubPillX, SubPillY, SubPillW, SubPillH, SubBorder, FLinearColor(0.04f, 0.09f, 0.15f, 0.76f), false);
	DrawText(SubText, SubColor, SubPillX + (SubPillW - SubW) * 0.5f, SubPillY + 5.0f, GEngine->GetSmallFont(), 0.88f);
}

void AKPIHUD::DrawWorldARCallouts(AKPIBenchActor* Bench)
{
	const FKPIConfig& Cfg = Bench->GetConfig();
	const FKPITelemetrySample& S = Bench->GetCurrentSample();

	auto IsInSafeViewport = [&](const FVector& Proj) -> bool
	{
		return Proj.Z > 0.0f && Proj.X > 180.0f && Proj.X < (Canvas->SizeX - 180.0f) && Proj.Y > 65.0f && Proj.Y < (Canvas->SizeY - 140.0f);
	};

	// 1. Floating AR Center Title Badge with Wi-Fi Icon above Shield Box
	const FVector BannerWorld = Bench->GetActorTransform().TransformPosition(FVector(0.0f, 0.0f, 166.0f));
	const FVector BannerProj = Canvas->Project(BannerWorld);
	if (IsInSafeViewport(BannerProj))
	{
		const float BW = 275.0f;
		const float BH = 50.0f;
		const float BX = BannerProj.X - BW * 0.5f;
		const float BY = BannerProj.Y - BH * 0.5f;

		DrawWiFiIcon(BannerProj.X, BY - 10.0f, 1.0f, ColCyanBright);
		DrawGlassPanel(BX, BY, BW, BH, FLinearColor(0.26f, 0.84f, 1.0f, 0.75f), FLinearColor(0.04f, 0.14f, 0.22f, 0.78f), true);

		const FString TitleStr = Bench->BenchLabel;
		float TW = 0.0f, TH = 0.0f;
		GetTextSize(TitleStr, TW, TH, GEngine->GetMediumFont(), 1.0f);
		DrawText(TitleStr, FLinearColor::White, BannerProj.X - TW * 0.5f, BY + 7.0f, GEngine->GetMediumFont(), 1.0f);

		const FString SubStr = FString::Printf(TEXT("DUT: %s (%s) | %s"), *Cfg.ActiveDUT.ProfileId, *Cfg.ActiveDUT.Tier, *Cfg.ActiveDUT.SoCFamily);
		float SW = 0.0f, SH = 0.0f;
		GetTextSize(SubStr, SW, SH, GEngine->GetSmallFont(), 0.78f);
		DrawText(SubStr, ColTextMuted, BannerProj.X - SW * 0.5f, BY + 30.0f, GEngine->GetSmallFont(), 0.78f);
	}

	// 2. AR Leader Callout Tags anchored to DUT (T_box, T_bat, T_soc)
	const FVector DUTWorld = Bench->GetDUTWorldPosition();
	const FVector DUTProj = Canvas->Project(DUTWorld);
	if (IsInSafeViewport(DUTProj))
	{
		const float TagW = 138.0f;
		const float TagH = 20.0f;
		const float BaseX = FMath::Clamp(DUTProj.X - 185.0f, 415.0f, Canvas->SizeX - 540.0f);

		// Leader anchor dot on DUT
		DrawRect(ColCyanBright, DUTProj.X - 3.0f, DUTProj.Y - 3.0f, 6.0f, 6.0f);

		// T_box tag
		const float Y1 = DUTProj.Y - 46.0f;
		DrawLine(BaseX + TagW, Y1 + TagH * 0.5f, DUTProj.X, DUTProj.Y, FLinearColor(0.45f, 0.85f, 1.0f, 0.65f), 1.1f);
		DrawGlassPanel(BaseX, Y1, TagW + 18.0f, TagH, ColCyanBorder, FLinearColor(0.04f, 0.08f, 0.13f, 0.82f), false);
		DrawText(FString::Printf(TEXT("T_box: %.1f / %.1f C"), S.BoxTempC, S.ShellTempC), FLinearColor(0.95f, 0.88f, 0.70f), BaseX + 6.0f, Y1 + 3.0f, GEngine->GetSmallFont(), 0.80f);

		// T_bat tag
		const float Y2 = DUTProj.Y - 12.0f;
		const FLinearColor BatCol = (S.BatteryTempC >= 41.5f) ? FLinearColor(1.0f, 0.30f, 0.22f) : ((S.BatteryTempC >= 38.0f) ? FLinearColor(1.0f, 0.78f, 0.22f) : FLinearColor(0.35f, 0.95f, 0.65f));
		DrawLine(BaseX + TagW, Y2 + TagH * 0.5f, DUTProj.X, DUTProj.Y, FLinearColor(0.45f, 0.85f, 1.0f, 0.65f), 1.1f);
		DrawGlassPanel(BaseX, Y2, TagW, TagH, BatCol * 0.85f, FLinearColor(0.04f, 0.08f, 0.13f, 0.82f), false);
		DrawText(FString::Printf(TEXT("T_bat: %.1f C"), S.BatteryTempC), BatCol, BaseX + 6.0f, Y2 + 3.0f, GEngine->GetSmallFont(), 0.82f);

		// T_soc tag
		const float Y3 = DUTProj.Y + 14.0f;
		DrawLine(BaseX + TagW, Y3 + TagH * 0.5f, DUTProj.X, DUTProj.Y, FLinearColor(0.45f, 0.85f, 1.0f, 0.65f), 1.1f);
		DrawGlassPanel(BaseX, Y3, TagW, TagH, ColCyanBorder, FLinearColor(0.04f, 0.08f, 0.13f, 0.82f), false);
		DrawText(FString::Printf(TEXT("T_soc: %.1f C"), S.SoCTempC), ColTextMain, BaseX + 6.0f, Y3 + 3.0f, GEngine->GetSmallFont(), 0.82f);
	}

	// 3. AR Leader Callout Tags anchored to AP (RSSI DL + AP State)
	FVector APWorld = Bench->GetSMAWorldPosition();
	if (const UKPIAccessPointModule* APMod = Cast<UKPIAccessPointModule>(Bench->FindModuleBySlot(EKPISetupModuleSlot::AccessPoint)))
	{
		if (APMod->IsCoupled())
		{
			APWorld = APMod->GetAPWorldPosition();
		}
	}
	const FVector APProj = Canvas->Project(APWorld);
	if (IsInSafeViewport(APProj))
	{
		const float TagW = 148.0f;
		const float TagH = 20.0f;
		const float BaseX = FMath::Clamp(APProj.X + 46.0f, 430.0f, Canvas->SizeX - 525.0f);

		DrawRect(ColCyanBright, APProj.X - 3.0f, APProj.Y - 3.0f, 6.0f, 6.0f);

		const float Y1 = APProj.Y - 44.0f;
		DrawLine(APProj.X, APProj.Y, BaseX, Y1 + TagH * 0.5f, FLinearColor(0.45f, 0.85f, 1.0f, 0.65f), 1.1f);
		DrawGlassPanel(BaseX, Y1, TagW, TagH, ColCyanBorder, FLinearColor(0.04f, 0.08f, 0.13f, 0.82f), false);
		DrawText(FString::Printf(TEXT("RSSI DL: %.1f dBm"), S.RSSIDBm), ColTextMain, BaseX + 6.0f, Y1 + 3.0f, GEngine->GetSmallFont(), 0.80f);

		const float Y2 = APProj.Y - 18.0f;
		DrawLine(APProj.X, APProj.Y, BaseX, Y2 + TagH * 0.5f, FLinearColor(0.45f, 0.85f, 1.0f, 0.65f), 1.1f);
		DrawGlassPanel(BaseX, Y2, TagW, TagH, ColCyanBorder, FLinearColor(0.04f, 0.08f, 0.13f, 0.82f), false);
		DrawText(Cfg.bAPInsideBox ? TEXT("AP: DENTRO (26W)") : TEXT("AP: FORA (SMA)"),
			Cfg.bAPInsideBox ? FLinearColor(1.0f, 0.62f, 0.25f) : FLinearColor(0.35f, 0.92f, 0.72f),
			BaseX + 6.0f, Y2 + 3.0f, GEngine->GetSmallFont(), 0.80f);
	}

	// 4. Floating AR Alert Callout Pill (Amber / Red) anchored to Shield Box right edge
	struct FAlertItem { FString Msg; FLinearColor Border; FLinearColor Fill; };
	TArray<FAlertItem> Alerts;

	if (S.SampleQuality == EKPISampleQuality::ThermalConfounded)
	{
		Alerts.Add({ TEXT("THERMAL_CONFOUNDED (Falso Negativo de RF!)"), FLinearColor(1.0f, 0.28f, 0.22f, 0.95f), FLinearColor(0.35f, 0.06f, 0.05f, 0.86f) });
	}
	else if (S.SampleQuality == EKPISampleQuality::Gated)
	{
		Alerts.Add({ TEXT("GATED: Trafego pausado (Cooldown ativo)"), FLinearColor(0.30f, 0.78f, 1.0f, 0.95f), FLinearColor(0.05f, 0.18f, 0.34f, 0.86f) });
	}
	if (S.bNearFieldSaturated)
	{
		Alerts.Add({ TEXT("ALERTA: SATURACAO NEAR-FIELD (> -22 dBm / EVM)"), FLinearColor(1.0f, 0.62f, 0.16f, 0.95f), FLinearColor(0.32f, 0.16f, 0.04f, 0.86f) });
	}
	if (S.bBackhaulCapped)
	{
		Alerts.Add({ TEXT("AVISO: GARGALO DE BACKHAUL 1GbE (~940 Mbps)"), FLinearColor(0.96f, 0.82f, 0.20f, 0.92f), FLinearColor(0.28f, 0.22f, 0.04f, 0.84f) });
	}
	if (!Cfg.ActiveDUT.bRootAvailable)
	{
		Alerts.Add({ TEXT("BUILD SECURE (SEM ROOT): corte VBUS exige uhubctl"), FLinearColor(0.78f, 0.42f, 1.0f, 0.92f), FLinearColor(0.22f, 0.08f, 0.30f, 0.84f) });
	}
	if (Cfg.Band == EWiFiBand::Band_6GHz && !Cfg.ActiveDUT.bSupports6GHz)
	{
		Alerts.Add({ TEXT("AVISO: DUT BASICO NAO SUPORTA BANDA 6 GHz"), FLinearColor(1.0f, 0.32f, 0.28f, 0.92f), FLinearColor(0.32f, 0.06f, 0.06f, 0.84f) });
	}

	if (Alerts.Num() > 0)
	{
		const FVector BoxEdgeWorld = Bench->GetActorTransform().TransformPosition(FVector(36.0f, 0.0f, 122.0f));
		const FVector EdgeProj = Canvas->Project(BoxEdgeWorld);
		float AlertX = IsInSafeViewport(EdgeProj) ? FMath::Clamp(EdgeProj.X + 26.0f, 440.0f, Canvas->SizeX - 660.0f) : (Canvas->SizeX * 0.5f - 140.0f);
		float AlertY = IsInSafeViewport(EdgeProj) ? FMath::Clamp(EdgeProj.Y - 12.0f, 110.0f, Canvas->SizeY - 260.0f) : 115.0f;

		if (IsInSafeViewport(EdgeProj))
		{
			DrawLine(EdgeProj.X, EdgeProj.Y, AlertX, AlertY + 11.0f, Alerts[0].Border, 1.4f);
			DrawRect(Alerts[0].Border, EdgeProj.X - 3.0f, EdgeProj.Y - 3.0f, 6.0f, 6.0f);
		}

		for (const FAlertItem& Item : Alerts)
		{
			float AW = 0.0f, AH = 0.0f;
			GetTextSize(Item.Msg, AW, AH, GEngine->GetSmallFont(), 0.82f);
			const float BoxW = AW + 18.0f;
			DrawGlassPanel(AlertX, AlertY, BoxW, 22.0f, Item.Border, Item.Fill, false);
			DrawText(Item.Msg, FLinearColor::White, AlertX + 9.0f, AlertY + 4.0f, GEngine->GetSmallFont(), 0.82f);
			AlertY += 26.0f;
		}
	}
}

void AKPIHUD::DrawTelemetryPanel(AKPIBenchActor* Bench)
{
	const FKPIConfig& Cfg = Bench->GetConfig();
	const FKPITelemetrySample& S = Bench->GetCurrentSample();

	const float X = 18.0f;
	const float Y = 86.0f;
	const float W = 385.0f;
	const float H = 374.0f;

	DrawGlassPanel(X, Y, W, H, ColCyanBorder, ColGlassFill, true);

	// Header strip + Signal Bars icon
	float Cy = Y + 10.0f;
	DrawText(TEXT("TELEMETRIA AO VIVO (1 Hz)"), ColCyanBright, X + 14.0f, Cy, GEngine->GetMediumFont(), 0.96f);
	DrawSignalBars(X + W - 38.0f, Cy + 2.0f, S.RSSIDBm);
	Cy += 24.0f;

	DrawText(FString::Printf(TEXT("DUT: %s [%s | %s | %s | %dGB]"),
		*Cfg.ActiveDUT.ProfileId, *Cfg.ActiveDUT.Tier, *Cfg.ActiveDUT.SoCFamily, *Cfg.ActiveDUT.HWPhase, Cfg.ActiveDUT.RamGB),
		ColTextMuted, X + 14.0f, Cy, GEngine->GetSmallFont(), 0.84f);
	Cy += 20.0f;

	// Headline Throughput DL + Sleek Framed Bar
	const FLinearColor TpColor = S.bInCooldown ? FLinearColor(0.35f, 0.72f, 1.0f)
		: (S.bThermalConfounded ? FLinearColor(1.0f, 0.30f, 0.22f) : FLinearColor(0.22f, 0.95f, 0.62f));
	DrawText(FString::Printf(TEXT("Throughput DL: %.1f Mbps"), S.ThroughputMbps), TpColor, X + 14.0f, Cy, GEngine->GetLargeFont(), 1.0f);
	Cy += 26.0f;

	const float BarX = X + 14.0f;
	const float BarW = W - 28.0f;
	const float BarH = 11.0f;
	const float TpNorm = FMath::Clamp(S.ThroughputMbps / 2000.0f, 0.0f, 1.0f);
	DrawRect(FLinearColor(0.08f, 0.13f, 0.19f, 0.95f), BarX, Cy, BarW, BarH);
	DrawRect(TpColor, BarX + 1.0f, Cy + 1.0f, (BarW - 2.0f) * TpNorm, BarH - 2.0f);
	DrawLine(BarX, Cy, BarX + BarW, Cy, ColDivider, 1.0f);
	DrawLine(BarX, Cy + BarH, BarX + BarW, Cy + BarH, ColDivider, 1.0f);
	Cy += 19.0f;

	DrawText(FString::Printf(TEXT("Throughput UL: %.1f Mbps"), S.ThroughputULMbps), FLinearColor(0.58f, 0.88f, 0.98f), X + 14.0f, Cy, GEngine->GetSmallFont(), 0.92f);
	Cy += 20.0f;
	DrawDivider(X + 14.0f, Cy, W - 28.0f);
	Cy += 8.0f;

	// RF Link section
	DrawText(FString::Printf(TEXT("RSSI DL: %.1f dBm   |   Atenuacao: %.0f dB"), S.RSSIDBm, S.AttenuationDB), ColTextMain, X + 14.0f, Cy, GEngine->GetSmallFont(), 0.90f);
	Cy += 18.0f;
	DrawText(FString::Printf(TEXT("RSSI UL: %.1f dBm   |   TX Backoff: -%.0f dB"), S.RSSIUplinkDBm, S.ThermalTxBackoffDB),
		S.ThermalTxBackoffDB > 0.0f ? FLinearColor(1.0f, 0.76f, 0.22f) : ColTextMain, X + 14.0f, Cy, GEngine->GetSmallFont(), 0.90f);
	Cy += 18.0f;
	DrawText(FString::Printf(TEXT("MCS DL/UL: %d/%d   |   MIMO: %dx%d   |   LAN: %s"),
		S.MCSIndex, S.MCSIndexUL, S.NSS, S.NSS, Cfg.bUse25GbEBackhaul ? TEXT("2.5GbE") : TEXT("1GbE")),
		ColTextMuted, X + 14.0f, Cy, GEngine->GetSmallFont(), 0.90f);
	Cy += 21.0f;
	DrawDivider(X + 14.0f, Cy, W - 28.0f);
	Cy += 8.0f;

	// Thermal section
	const FLinearColor BatCol = (S.BatteryTempC >= 41.5f) ? FLinearColor(1.0f, 0.28f, 0.22f)
		: ((S.BatteryTempC >= 38.0f) ? FLinearColor(1.0f, 0.76f, 0.22f) : FLinearColor(0.30f, 0.94f, 0.62f));
	DrawText(FString::Printf(TEXT("T_box (Ar/Casca): %.1f C / %.1f C"), S.BoxTempC, S.ShellTempC), FLinearColor(0.95f, 0.86f, 0.68f), X + 14.0f, Cy, GEngine->GetSmallFont(), 0.92f);
	Cy += 18.0f;
	DrawText(FString::Printf(TEXT("T_bat (Bateria): %.1f C   (Gate <= 33 C)"), S.BatteryTempC), BatCol, X + 14.0f, Cy, GEngine->GetSmallFont(), 0.92f);
	Cy += 18.0f;
	DrawText(FString::Printf(TEXT("T_soc (SoC): %.1f C"), S.SoCTempC), BatCol, X + 14.0f, Cy, GEngine->GetSmallFont(), 0.92f);
	Cy += 20.0f;
	DrawText(FString::Printf(TEXT("Android ThermalHAL: %s"), *KPIHelpers::ThermalStatusToString(S.ThermalStatus)), BatCol, X + 14.0f, Cy, GEngine->GetMediumFont(), 0.90f);
	Cy += 24.0f;
	DrawDivider(X + 14.0f, Cy, W - 28.0f);
	Cy += 8.0f;

	// Compact Setup summary
	DrawText(FString::Printf(TEXT("AP: %s  |  USB Carga: %s  |  Fans: %s"),
		Cfg.bAPInsideBox ? TEXT("DENTRO") : TEXT("FORA"),
		Cfg.bUSBChargingActive ? TEXT("ON") : TEXT("OFF"),
		Cfg.bHoneycombFansEnabled ? TEXT("ON") : TEXT("OFF")),
		ColTextMuted, X + 14.0f, Cy, GEngine->GetSmallFont(), 0.86f);
	Cy += 17.0f;
	DrawText(FString::Printf(TEXT("Gate Termico: %s  |  RvR Auto: %s  |  CSV: %d linhas"),
		Cfg.bThermalGateEnabled ? TEXT("ON") : TEXT("OFF"),
		Cfg.bAutoRvRSweep ? TEXT("ON") : TEXT("OFF"),
		Bench->GetCSVRows()),
		ColTextMuted, X + 14.0f, Cy, GEngine->GetSmallFont(), 0.86f);

	// Separate Glass Card below: DATA QUALITY GATE
	const float GateY = Y + H + 10.0f;
	const float GateH = 68.0f;
	DrawGlassPanel(X, GateY, W, GateH, ColCyanBorder, ColGlassFill, true);

	DrawText(TEXT("DATA QUALITY GATE (orcamento de tempo da rodada)"), ColCyanBright, X + 14.0f, GateY + 8.0f, GEngine->GetSmallFont(), 0.86f);

	const int32 ValidS = Bench->GetValidSeconds();
	const int32 ConfS = Bench->GetConfoundedSeconds();
	const int32 GatedS = Bench->GetGatedSeconds();
	const int32 TotalS = FMath::Max(1, ValidS + ConfS + GatedS);

	DrawText(FString::Printf(TEXT("VALID: %d s (%.0f%%)  |  CONFOUNDED: %d s  |  GATED: %d s"),
		ValidS, 100.0f * ValidS / TotalS, ConfS, GatedS),
		(ConfS > 0 || GatedS > 0) ? FLinearColor(1.0f, 0.60f, 0.25f) : FLinearColor(0.38f, 0.96f, 0.60f),
		X + 14.0f, GateY + 27.0f, GEngine->GetSmallFont(), 0.86f);

	// Stacked quality bar
	const float QBarX = X + 14.0f;
	const float QBarY = GateY + 48.0f;
	const float QBarW = W - 28.0f;
	const float QBarH = 8.0f;
	DrawRect(FLinearColor(0.10f, 0.14f, 0.20f, 0.95f), QBarX, QBarY, QBarW, QBarH);

	const float ValidW = QBarW * (static_cast<float>(ValidS) / TotalS);
	const float ConfW = QBarW * (static_cast<float>(ConfS) / TotalS);
	const float GatedW = QBarW * (static_cast<float>(GatedS) / TotalS);
	if (ValidW > 0.5f) DrawRect(FLinearColor(0.22f, 0.92f, 0.58f, 0.95f), QBarX, QBarY, ValidW, QBarH);
	if (ConfW > 0.5f)  DrawRect(FLinearColor(1.0f, 0.28f, 0.22f, 0.95f), QBarX + ValidW, QBarY, ConfW, QBarH);
	if (GatedW > 0.5f) DrawRect(FLinearColor(0.28f, 0.68f, 1.0f, 0.95f), QBarX + ValidW + ConfW, QBarY, GatedW, QBarH);
}

void AKPIHUD::DrawControlsPanel(AKPIBenchActor* Bench)
{
	const float W = 348.0f;
	const float H = 224.0f;
	const float X = Canvas->SizeX - W - 18.0f;
	const float Y = 86.0f;

	DrawGlassPanel(X, Y, W, H, ColCyanBorder, ColGlassFill, true);

	DrawText(TEXT("CONTROLES DA BANCADA"), ColCyanBright, X + 14.0f, Y + 10.0f, GEngine->GetMediumFont(), 0.94f);
	DrawDivider(X + 14.0f, Y + 32.0f, W - 28.0f);

	const float Pad = 12.0f;
	const float Gap = 6.0f;
	const float FullW = W - Pad * 2.0f;
	const float HalfW = (FullW - Gap) * 0.5f;
	const float RowH = 20.0f;
	const float RowStep = 24.0f;
	float Cy = Y + 39.0f;

	DrawKeycap(X + Pad, Cy, FullW, RowH, TEXT("[1..4]"), TEXT("Presets (Base / F1 / F2 / F3)"));
	Cy += RowStep;

	DrawKeycap(X + Pad, Cy, HalfW, RowH, TEXT("[P]"), TEXT("AP Dentro/Fora"));
	DrawKeycap(X + Pad + HalfW + Gap, Cy, HalfW, RowH, TEXT("[U]"), TEXT("VBUS ON/OFF"));
	Cy += RowStep;

	DrawKeycap(X + Pad, Cy, HalfW, RowH, TEXT("[I]"), TEXT("USB 2.0/3.0"));
	DrawKeycap(X + Pad + HalfW + Gap, Cy, HalfW, RowH, TEXT("[H]"), TEXT("Fixture RF"));
	Cy += RowStep;

	DrawKeycap(X + Pad, Cy, HalfW, RowH, TEXT("[F]"), TEXT("Fans Honeycomb"));
	DrawKeycap(X + Pad + HalfW + Gap, Cy, HalfW, RowH, TEXT("[G]"), TEXT("Gate Termico"));
	Cy += RowStep;

	DrawKeycap(X + Pad, Cy, HalfW, RowH, TEXT("[B]"), TEXT("Banda Wi-Fi"));
	DrawKeycap(X + Pad + HalfW + Gap, Cy, HalfW, RowH, TEXT("[N]"), TEXT("LAN 1G/2.5G"));
	Cy += RowStep;

	DrawKeycap(X + Pad, Cy, HalfW, RowH, TEXT("[Q/E]"), TEXT("Atenuacao +-5dB"));
	DrawKeycap(X + Pad + HalfW + Gap, Cy, HalfW, RowH, TEXT("[V/X]"), TEXT("RvR / Tampa"));
	Cy += RowStep;

	DrawKeycap(X + Pad, Cy, HalfW, RowH, TEXT("[J/K]"), TEXT("Trocar DUT"));
	DrawKeycap(X + Pad + HalfW + Gap, Cy, HalfW, RowH, TEXT("[C/R]"), TEXT("CSV / Rodada"));
}

void AKPIHUD::DrawModulesPanel(AKPIBenchActor* Bench)
{
	ModuleHitBoxes.Reset();

	const TArray<TObjectPtr<UKPISetupModule>>& Modules = Bench->GetRegisteredModules();
	if (Modules.Num() == 0)
	{
		return;
	}

	const float W = 348.0f;
	const float RowStep = 22.0f;
	const float H = 44.0f + Modules.Num() * RowStep;
	const float X = Canvas->SizeX - W - 18.0f;
	const float Y = 320.0f;

	DrawGlassPanel(X, Y, W, H, ColCyanBorder, ColGlassFill, true);

	DrawText(TEXT("MODULOS DO SETUP (E4.9)   [ [ / ] + O ]"), FLinearColor(0.32f, 0.96f, 0.78f), X + 14.0f, Y + 10.0f, GEngine->GetSmallFont(), 0.90f);
	DrawDivider(X + 14.0f, Y + 30.0f, W - 28.0f);

	float Cy = Y + 36.0f;
	const int32 SelectedIdx = Bench->GetSelectedModuleIndex();

	for (int32 i = 0; i < Modules.Num(); ++i)
	{
		const UKPISetupModule* Mod = Modules[i];
		if (!IsValid(Mod))
		{
			continue;
		}

		const bool bSel = (i == SelectedIdx);
		const bool bOn = Mod->IsCoupled();

		if (bSel)
		{
			DrawRect(FLinearColor(0.12f, 0.28f, 0.42f, 0.82f), X + 8.0f, Cy - 2.0f, W - 16.0f, RowStep - 2.0f);
			DrawLine(X + 8.0f, Cy - 2.0f, X + 8.0f, Cy + RowStep - 4.0f, ColCyanBright, 2.2f);
		}

		const FString Tag = bOn ? TEXT("[ON]") : TEXT("[OFF]");
		const FLinearColor TagCol = bOn ? FLinearColor(0.30f, 0.96f, 0.65f) : FLinearColor(0.55f, 0.60f, 0.66f);
		DrawText(Tag, TagCol, X + 14.0f, Cy + 1.0f, GEngine->GetSmallFont(), 0.84f);

		const FString Label = FString::Printf(TEXT("%s: %s"), *Mod->ModuleDisplayName, *Mod->GetStatusSummary());
		const FLinearColor LabelCol = bOn ? ColTextMain : ColTextMuted;
		DrawText(Label, LabelCol, X + 52.0f, Cy + 1.0f, GEngine->GetSmallFont(), 0.84f);

		// Graphical Toggle Switch Pill on the right
		const float SwW = 30.0f;
		const float SwH = 14.0f;
		const float SwX = X + W - SwW - 14.0f;
		const float SwY = Cy + 2.0f;
		DrawToggleSwitch(SwX, SwY, SwW, SwH, bOn, bSel);

		// Register click hitbox covering the entire row (for [M] mouse-click interaction)
		FKPIModuleHitBox Hit;
		Hit.Bounds = FBox2D(FVector2D(X + 8.0f, Cy - 2.0f), FVector2D(X + W - 8.0f, Cy + RowStep - 2.0f));
		Hit.ModuleIndex = i;
		ModuleHitBoxes.Add(Hit);

		Cy += RowStep;
	}
}

void AKPIHUD::DrawLiveGraph(AKPIBenchActor* Bench)
{
	const TArray<FKPITelemetrySample>& Hist = Bench->GetHistory();
	if (Hist.Num() < 2)
	{
		return;
	}

	const float W = FMath::Min(700.0f, Canvas->SizeX - 40.0f);
	const float H = 158.0f;
	const float X = (Canvas->SizeX - W) * 0.5f;
	const float Y = Canvas->SizeY - H - 14.0f;

	DrawGlassPanel(X, Y, W, H, ColCyanBorder, FLinearColor(0.03f, 0.06f, 0.11f, 0.84f), true);

	// Color-coded legend header
	DrawText(TEXT("CURVA EM TEMPO REAL (Ultimos 240s)  |"), ColTextMain, X + 14.0f, Y + 7.0f, GEngine->GetSmallFont(), 0.84f);
	DrawText(TEXT("CIANO: Throughput (0-2000 Mbps)"), FLinearColor(0.22f, 0.92f, 1.0f), X + 235.0f, Y + 7.0f, GEngine->GetSmallFont(), 0.84f);
	DrawText(TEXT("LARANJA: T_bat (20-55 C)"), FLinearColor(1.0f, 0.55f, 0.20f), X + 432.0f, Y + 7.0f, GEngine->GetSmallFont(), 0.84f);
	DrawText(TEXT("VERDE: RSSI (-95 a -10 dBm)"), FLinearColor(0.30f, 0.94f, 0.52f), X + 575.0f, Y + 7.0f, GEngine->GetSmallFont(), 0.84f);

	const float PlotX = X + 14.0f;
	const float PlotY = Y + 27.0f;
	const float PlotW = W - 28.0f;
	const float PlotH = H - 38.0f;

	// Subtle horizontal & vertical holographic grid
	for (int32 g = 0; g <= 4; ++g)
	{
		const float Gy = PlotY + PlotH * (static_cast<float>(g) / 4.0f);
		DrawLine(PlotX, Gy, PlotX + PlotW, Gy, FLinearColor(0.22f, 0.36f, 0.48f, 0.32f), 1.0f);
	}
	for (int32 v = 1; v < 8; ++v)
	{
		const float Gx = PlotX + PlotW * (static_cast<float>(v) / 8.0f);
		DrawLine(Gx, PlotY, Gx, PlotY + PlotH, FLinearColor(0.22f, 0.36f, 0.48f, 0.20f), 1.0f);
	}

	// Thermal throttling threshold line (41.5 C on 20..55 scale)
	const float ThreshNorm = FMath::Clamp((41.5f - 20.0f) / 35.0f, 0.0f, 1.0f);
	const float ThreshY = PlotY + PlotH * (1.0f - ThreshNorm);
	DrawLine(PlotX, ThreshY, PlotX + PlotW, ThreshY, FLinearColor(1.0f, 0.24f, 0.20f, 0.55f), 1.2f);

	const int32 Count = Hist.Num();
	const float StepX = PlotW / static_cast<float>(FMath::Max(1, Count - 1));

	for (int32 i = 1; i < Count; ++i)
	{
		const float X0 = PlotX + StepX * static_cast<float>(i - 1);
		const float X1 = PlotX + StepX * static_cast<float>(i);

		// Throughput (Cyan) + translucent holographic area fill underneath
		const float TpY0 = PlotY + PlotH * (1.0f - FMath::Clamp(Hist[i - 1].ThroughputMbps / 2000.0f, 0.0f, 1.0f));
		const float TpY1 = PlotY + PlotH * (1.0f - FMath::Clamp(Hist[i].ThroughputMbps / 2000.0f, 0.0f, 1.0f));
		const float FillTop = (TpY0 + TpY1) * 0.5f;
		const float FillH = (PlotY + PlotH) - FillTop;
		if (FillH > 1.0f)
		{
			DrawRect(FLinearColor(0.12f, 0.78f, 0.95f, 0.14f), X0, FillTop, FMath::Max(1.0f, X1 - X0), FillH);
		}
		DrawLine(X0, TpY0, X1, TpY1, FLinearColor(0.20f, 0.92f, 1.0f, 1.0f), 2.2f);

		// Battery Temp (Orange)
		const float BatY0 = PlotY + PlotH * (1.0f - FMath::Clamp((Hist[i - 1].BatteryTempC - 20.0f) / 35.0f, 0.0f, 1.0f));
		const float BatY1 = PlotY + PlotH * (1.0f - FMath::Clamp((Hist[i].BatteryTempC - 20.0f) / 35.0f, 0.0f, 1.0f));
		DrawLine(X0, BatY0, X1, BatY1, FLinearColor(1.0f, 0.50f, 0.16f, 0.95f), 1.9f);

		// RSSI (Green)
		const float RssiY0 = PlotY + PlotH * (1.0f - FMath::Clamp((Hist[i - 1].RSSIDBm + 95.0f) / 85.0f, 0.0f, 1.0f));
		const float RssiY1 = PlotY + PlotH * (1.0f - FMath::Clamp((Hist[i].RSSIDBm + 95.0f) / 85.0f, 0.0f, 1.0f));
		DrawLine(X0, RssiY0, X1, RssiY1, FLinearColor(0.28f, 0.92f, 0.48f, 0.85f), 1.5f);
	}

	// Glowing marker dot on latest Throughput point
	const float LastTpY = PlotY + PlotH * (1.0f - FMath::Clamp(Hist.Last().ThroughputMbps / 2000.0f, 0.0f, 1.0f));
	DrawRect(FLinearColor(0.85f, 0.98f, 1.0f, 1.0f), PlotX + PlotW - 3.0f, LastTpY - 3.0f, 6.0f, 6.0f);
}
