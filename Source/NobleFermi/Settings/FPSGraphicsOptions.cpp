#include "Settings/FPSGraphicsOptions.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "DynamicRHI.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Parse.h"
#include "Mission/FPSMissionActors.h"
#include "Mission/FPSMissionGameMode.h"
#include "RenderUtils.h"
#include "SceneManagement.h"
#include "RHIGlobals.h"
#include "RHIStats.h"

namespace
{
	const TCHAR* OptionsSection = TEXT("NobleFermi.Graphics");

	struct FOptionInfo
	{
		const TCHAR* Key;
		const TCHAR* Name;
		const TCHAR* What;
		const TCHAR* Cost;
		const TCHAR* Replacement;  // for what not every PC can do
	};

	// In the order of EFPSGraphicsOption.
	const FOptionInfo Options[] =
	{
		{ TEXT("Lumen"), TEXT("LUMEN GI"), TEXT("Light that bounces: a lamp colours the wall next to it, and surfaces reflect the room around them."), TEXT("Heavy. Meant for an RTX 2060 / RX 6600 or better."), TEXT("SCREEN-SPACE GI") },
		{ TEXT("RayTracing"), TEXT("LUMEN RAY TRACING"), TEXT("Lumen traces against the real geometry: sharper reflections and fewer light leaks."), TEXT("Very heavy. Needs Lumen on."), TEXT("LUMEN SOFTWARE TRACING") },
		{ TEXT("VirtualShadows"), TEXT("VIRTUAL SHADOW MAPS"), TEXT("Shadows that stay sharp up close and soften with distance, also from lamps."), TEXT("Heavy. Needs shadow maps on."), TEXT("CLASSIC SHADOW MAPS") },
		{ TEXT("Shadows"), TEXT("SHADOW MAPS"), TEXT("Trees, people and buildings throw shadows."), TEXT("Moderate; heavy on a laptop without its own graphics card."), nullptr },
		{ TEXT("VolumetricFog"), TEXT("VOLUMETRIC FOG"), TEXT("Fog that catches light: beams from your torch, glow around fires and lamps."), TEXT("Moderate; heavy on a laptop without its own graphics card."), nullptr },
		{ TEXT("ScreenSpaceGI"), TEXT("SCREEN-SPACE GI"), TEXT("Bounced light from what is on screen. The stand-in for Lumen; works on any card. Has no effect while Lumen runs."), TEXT("Heavy on a laptop without its own graphics card."), nullptr },
		{ TEXT("Reflections"), TEXT("SCREEN REFLECTIONS"), TEXT("Wet ground and water mirror what is on screen. Has no effect while Lumen runs; Lumen brings better ones."), TEXT("Moderate."), nullptr },
		{ TEXT("AmbientOcclusion"), TEXT("AMBIENT OCCLUSION"), TEXT("Soft shade in corners and where things touch the ground. Has no effect while Lumen runs."), TEXT("Moderate."), nullptr },
		{ TEXT("ContactShadows"), TEXT("CONTACT SHADOWS"), TEXT("Tiny shadows of small things, such as leaves and straps, that shadow maps miss."), TEXT("Light to moderate."), nullptr },
		{ TEXT("Bloom"), TEXT("BLOOM"), TEXT("Bright lights glow."), TEXT("Light."), nullptr },
		{ TEXT("SuperResolution"), TEXT("TSR ANTI-ALIASING"), TEXT("Builds a sharp, steady picture from several frames. Off: a simple and much cheaper edge filter."), TEXT("Moderate; heavy on a laptop without its own graphics card."), nullptr },
		{ TEXT("ShipRoll"), TEXT("ROLLING CAMERA"), TEXT("On a ship the view leans with the waves. Turn it off if it makes you queasy: lamps, water and the horizon keep moving, and nothing else changes."), TEXT("Costs nothing."), nullptr },
	};
	static_assert(UE_ARRAY_COUNT(Options) == (int32)EFPSGraphicsOption::Count, "one row per option");

	struct FPreset
	{
		int32 Scalability;
		float ScreenPercentage;
		int32 FpsLimit;
		const TCHAR* Settings;
	};
	const FPreset Presets[] =
	{
		{ 1, 70.0f, 60, TEXT("r.Shadow.CSM.MaxCascades 2|r.ShadowQuality 1|r.DistanceFieldShadowing 0|r.DistanceFieldAO 0|r.VolumetricFog 0|r.VolumetricCloud 0|r.SkyLight.RealTimeReflectionCapture 0|r.AmbientOcclusionLevels 1|r.DepthOfFieldQuality 0|r.MotionBlurQuality 0|r.ContactShadows 0|r.Nanite.MaxPixelsPerEdge 4") },
		{ 2, 85.0f, 120, TEXT("r.Shadow.CSM.MaxCascades 3|r.ShadowQuality 2|r.DistanceFieldShadowing 1|r.DistanceFieldAO 0|r.VolumetricFog 0|r.VolumetricCloud 0|r.SkyLight.RealTimeReflectionCapture 0|r.AmbientOcclusionLevels 2|r.DepthOfFieldQuality 0|r.MotionBlurQuality 1|r.ContactShadows 0") },
		{ 3, 100.0f, 144, TEXT("r.Shadow.CSM.MaxCascades 4|r.ShadowQuality 3|r.DistanceFieldShadowing 1|r.DistanceFieldAO 1|r.VolumetricFog 1|r.VolumetricCloud 1|r.SkyLight.RealTimeReflectionCapture 0|r.AmbientOcclusionLevels 2|r.DepthOfFieldQuality 1|r.MotionBlurQuality 1|r.ContactShadows 1") },
		{ 3, 100.0f, 0, TEXT("r.Shadow.CSM.MaxCascades 4|r.ShadowQuality 3|r.DistanceFieldShadowing 1|r.DistanceFieldAO 1|r.VolumetricFog 1|r.VolumetricCloud 1|r.SkyLight.RealTimeReflectionCapture 1|r.AmbientOcclusionLevels 3|r.DepthOfFieldQuality 2|r.MotionBlurQuality 2|r.ContactShadows 1|r.Nanite.MaxPixelsPerEdge 1") },
	};

	void RunPreset(UWorld* World, const FPreset& Preset, int32 FpsLimit)
	{
		TArray<FString> Commands;
		FString(Preset.Settings).ParseIntoArray(Commands, TEXT("|"));
		Commands.Add(FString::Printf(TEXT("r.ScreenPercentage %.0f"), Preset.ScreenPercentage));
		Commands.Add(FString::Printf(TEXT("t.MaxFPS %d"), FpsLimit));
		for (const FString& Command : Commands)
		{
			UKismetSystemLibrary::ExecuteConsoleCommand(World, Command);
		}
	}

	const FOptionInfo& Info(EFPSGraphicsOption Option)
	{
		return Options[(int32)Option];
	}

	int32 LiveValue(const TCHAR* Name)
	{
		const IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Name);
		return Variable ? Variable->GetInt() : 0;
	}

	/** The player's own choice for this switch, if there is one. */
	bool GetSaved(EFPSGraphicsOption Option, bool& bOutOn)
	{
		// -NFGfx=Lumen+Shadows: exactly these on and the rest off, for test runs. Nothing is saved then.
		static TArray<FString> Forced;
		static const bool bForced = []()
		{
			FString List;
			const bool bFound = FParse::Value(FCommandLine::Get(), TEXT("NFGfx="), List);
			List.ParseIntoArray(Forced, TEXT("+"));
			return bFound;
		}();
		if (bForced)
		{
			bOutOn = Forced.Contains(Info(Option).Key);
			return true;
		}
		return GConfig->GetBool(OptionsSection, Info(Option).Key, bOutOn, GGameUserSettingsIni);
	}

	void Save()
	{
		GConfig->Flush(false, GGameUserSettingsIni);
	}
}

// ------------------------------------------------------------------------------------------------------------- system

FString FFPSSystemProfile::Describe() const
{
	const FString Memory = bIntegrated ? TEXT("shares the computer's memory") : FString::Printf(TEXT("%.0f GB video memory"), VideoMemoryMB / 1024.0f);
	return FString::Printf(TEXT("%s  //  DirectX %d, shader model %d  //  %s"), *Adapter, bDirectX11 ? 11 : 12, bShaderModel6 ? 6 : 5, *Memory);
}

const FFPSSystemProfile& UFPSGraphicsOptions::GetSystem()
{
	static const FFPSSystemProfile System = []()
	{
		FFPSSystemProfile Found;
		Found.Adapter = GRHIAdapterName.IsEmpty() ? TEXT("Unknown graphics card") : GRHIAdapterName.TrimStartAndEnd();
		Found.bShaderModel6 = GMaxRHIFeatureLevel >= ERHIFeatureLevel::SM6;
		Found.bDirectX11 = RHIGetInterfaceType() == ERHIInterfaceType::D3D11;
		FTextureMemoryStats Memory;
		RHIGetTextureMemoryStats(Memory);
		Found.VideoMemoryMB = Memory.DedicatedVideoMemory > 0 ? (int32)(Memory.DedicatedVideoMemory / (1024 * 1024)) : 0;
		Found.bIntegrated = GRHIDeviceIsIntegrated || Found.VideoMemoryMB < 1024;
		Found.RecommendedPreset = Found.bIntegrated ? 0 : !Found.bShaderModel6 || Found.VideoMemoryMB < 5500 ? 1 : Found.VideoMemoryMB < 9500 ? 2 : 3;
		return Found;
	}();
	return System;
}

bool UFPSGraphicsOptions::IsSupported(EFPSGraphicsOption Option, FString* OutWhy)
{
	// -NFGfxPretend: show the settings as a strong PC sees them.
	static const bool bPretend = FParse::Param(FCommandLine::Get(), TEXT("NFGfxPretend"));
	if (bPretend || (Option != EFPSGraphicsOption::Lumen && Option != EFPSGraphicsOption::RayTracing && Option != EFPSGraphicsOption::VirtualShadows))
	{
		return true;
	}
	const FFPSSystemProfile& System = GetSystem();
	FString Why;
	if (!System.bShaderModel6)
	{
		Why = System.bDirectX11 && !System.bIntegrated
			? TEXT("The game was started in DirectX 11 mode. If your card can do DirectX 12 with shader model 6, start the game with Launch_Menu.bat and it uses that by itself.")
			: FString::Printf(TEXT("It needs a graphics card with DirectX 12 and shader model 6. %s does not have that."), *System.Adapter);
	}
	else if (Option == EFPSGraphicsOption::VirtualShadows)
	{
		if (!DoesPlatformSupportVirtualShadowMaps(GMaxRHIShaderPlatform) || !DoesPlatformSupportNanite(GMaxRHIShaderPlatform))
		{
			Why = FString::Printf(TEXT("%s cannot draw Nanite geometry, which it is built on."), *System.Adapter);
		}
	}
	else if (Option == EFPSGraphicsOption::RayTracing)
	{
		if (!GRHISupportsRayTracing)
		{
			Why = FString::Printf(TEXT("%s has no hardware for ray tracing."), *System.Adapter);
		}
		else if (!IsRayTracingAllowed())
		{
			Why = TEXT("The game was started without its ray-tracing data. Start it with Launch_Menu.bat.");
		}
	}
	else if (!DoesPlatformSupportLumenGI(GMaxRHIShaderPlatform))
	{
		Why = FString::Printf(TEXT("%s does not support it."), *System.Adapter);
	}
	else if (!DoesProjectSupportDistanceFields() && !IsRayTracingAllowed())
	{
		Why = TEXT("The game was started without the data Lumen traces against. Start it with Launch_Menu.bat.");
	}
	if (OutWhy)
	{
		*OutWhy = Why;
	}
	return Why.IsEmpty();
}

// ------------------------------------------------------------------------------------------------------------ choices

bool UFPSGraphicsOptions::IsWanted(EFPSGraphicsOption Option)
{
	bool bOn = false;
	if (GetSaved(Option, bOn))
	{
		return bOn;
	}
	switch (Option)
	{
	case EFPSGraphicsOption::Shadows: return LiveValue(TEXT("r.ShadowQuality")) > 0;
	case EFPSGraphicsOption::VolumetricFog: return LiveValue(TEXT("r.VolumetricFog")) > 0;
	case EFPSGraphicsOption::ScreenSpaceGI: return IsWanted(EFPSGraphicsOption::Lumen) && !IsSupported(EFPSGraphicsOption::Lumen);
	case EFPSGraphicsOption::Reflections: return LiveValue(TEXT("r.ReflectionMethod")) > 0 && LiveValue(TEXT("r.SSR.Quality")) > 0;
	case EFPSGraphicsOption::AmbientOcclusion: return LiveValue(TEXT("r.AmbientOcclusionLevels")) != 0;
	case EFPSGraphicsOption::ContactShadows: return LiveValue(TEXT("r.ContactShadows")) > 0;
	case EFPSGraphicsOption::Bloom: return LiveValue(TEXT("r.BloomQuality")) > 0;
	case EFPSGraphicsOption::SuperResolution: return LiveValue(TEXT("r.AntiAliasingMethod")) == 4;
	case EFPSGraphicsOption::ShipRoll: return true;
	default: return false;
	}
}

bool UFPSGraphicsOptions::IsActive(EFPSGraphicsOption Option)
{
	if (!IsWanted(Option) || !IsSupported(Option))
	{
		return false;
	}
	switch (Option)
	{
	case EFPSGraphicsOption::RayTracing: return IsActive(EFPSGraphicsOption::Lumen);
	case EFPSGraphicsOption::VirtualShadows: return IsActive(EFPSGraphicsOption::Shadows);
	case EFPSGraphicsOption::ScreenSpaceGI: return !IsActive(EFPSGraphicsOption::Lumen);
	default: return true;
	}
}

void UFPSGraphicsOptions::Set(UWorld* World, EFPSGraphicsOption Option, bool bOn)
{
	GConfig->SetBool(OptionsSection, Info(Option).Key, bOn, GGameUserSettingsIni);
	Save();
	Apply(World);
}

bool UFPSGraphicsOptions::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UFPSGraphicsOptions::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	// The preset of last time, once per session and before the game mode, which may set a baseline of its own.
	static bool bRestored = false;
	int32 Preset = -1;
	if (!bRestored && GConfig->GetInt(OptionsSection, TEXT("Preset"), Preset, GGameUserSettingsIni))
	{
		const UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings();
		RunPreset(&InWorld, Presets[FMath::Clamp(Preset, 0, 3)], Settings ? FMath::RoundToInt(Settings->GetFrameRateLimit()) : 60);
	}
	bRestored = true;
}

int32 UFPSGraphicsOptions::GetPreset()
{
	int32 Preset = 0;
	GConfig->GetInt(OptionsSection, TEXT("Preset"), Preset, GGameUserSettingsIni);
	return FMath::Clamp(Preset, 0, 3);
}

float UFPSGraphicsOptions::GetRenderScale()
{
	float Percentage = Presets[GetPreset()].ScreenPercentage;
	GConfig->GetFloat(OptionsSection, TEXT("RenderScale"), Percentage, GGameUserSettingsIni);
	return Percentage;
}

void UFPSGraphicsOptions::SetRenderScale(UWorld* World, float Percentage)
{
	GConfig->SetFloat(OptionsSection, TEXT("RenderScale"), Percentage, GGameUserSettingsIni);
	Save();
	Apply(World);
}

void UFPSGraphicsOptions::Tick(float DeltaTime)
{
	// The first tick: by then the game mode has set its own baseline, which this goes on top of.
	bApplied = true;
	Apply(GetWorld());
}

void UFPSGraphicsOptions::Apply(UWorld* World)
{
	if (!World || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const bool bSmall = GetSystem().bIntegrated;
	auto Var = [World](const TCHAR* Name, int32 Value)
	{
		UKismetSystemLibrary::ExecuteConsoleCommand(World, FString::Printf(TEXT("%s %d"), Name, Value));
	};
	// Only what the player touched; the rest stays as the preset or the level has it.
	auto Touched = [](EFPSGraphicsOption Option)
	{
		bool bOn;
		return GetSaved(Option, bOn);
	};
	float RenderScale = 0.0f;
	if (GConfig->GetFloat(OptionsSection, TEXT("RenderScale"), RenderScale, GGameUserSettingsIni))
	{
		Var(TEXT("r.ScreenPercentage"), FMath::RoundToInt(RenderScale));
	}
	const bool bLumen = IsActive(EFPSGraphicsOption::Lumen);
	const bool bScreenGI = IsActive(EFPSGraphicsOption::ScreenSpaceGI);
	const bool bReflections = IsWanted(EFPSGraphicsOption::Reflections);
	const bool bShadows = IsWanted(EFPSGraphicsOption::Shadows);
	const bool bFog = IsWanted(EFPSGraphicsOption::VolumetricFog);

	Var(TEXT("r.DynamicGlobalIlluminationMethod"), bLumen ? 1 : bScreenGI ? 2 : 0);
	Var(TEXT("r.Lumen.DiffuseIndirect.Allow"), bLumen);
	Var(TEXT("r.Lumen.ScreenProbeGather"), bLumen);
	Var(TEXT("r.Lumen.Reflections.Allow"), bLumen);
	Var(TEXT("r.Lumen.HardwareRayTracing"), IsActive(EFPSGraphicsOption::RayTracing));
	Var(TEXT("r.SSGI.Enable"), bScreenGI);
	if (bScreenGI)
	{
		Var(TEXT("r.SSGI.HalfRes"), bSmall);
		Var(TEXT("r.SSGI.Quality"), bSmall ? 1 : 3);
	}
	if (bLumen)
	{
		Var(TEXT("r.ReflectionMethod"), 1);
	}
	else if (Touched(EFPSGraphicsOption::Reflections))
	{
		Var(TEXT("r.ReflectionMethod"), bReflections ? 2 : 0);
		Var(TEXT("r.SSR.Quality"), !bReflections ? 0 : bSmall ? 1 : 3);
	}
	else if (LiveValue(TEXT("r.ReflectionMethod")) == 1)
	{
		Var(TEXT("r.ReflectionMethod"), 2);
	}

	Var(TEXT("r.Shadow.Virtual.Enable"), IsActive(EFPSGraphicsOption::VirtualShadows));
	if (Touched(EFPSGraphicsOption::Shadows))
	{
		Var(TEXT("r.ShadowQuality"), !bShadows ? 0 : bSmall ? 2 : 4);
		if (bShadows && bSmall)
		{
			Var(TEXT("r.Shadow.CSM.MaxCascades"), 2);
			Var(TEXT("r.Shadow.MaxCSMResolution"), 1024);
			Var(TEXT("r.Shadow.MaxResolution"), 512);
		}
	}
	Var(TEXT("r.VolumetricFog"), bFog);
	if (bFog && bSmall)
	{
		Var(TEXT("r.VolumetricFog.GridPixelSize"), 16);
		Var(TEXT("r.VolumetricFog.GridSizeZ"), 48);
	}
	if (Touched(EFPSGraphicsOption::AmbientOcclusion))
	{
		Var(TEXT("r.AmbientOcclusionLevels"), !IsWanted(EFPSGraphicsOption::AmbientOcclusion) ? 0 : bSmall ? 1 : 3);
	}
	if (Touched(EFPSGraphicsOption::ContactShadows))
	{
		Var(TEXT("r.ContactShadows"), IsWanted(EFPSGraphicsOption::ContactShadows));
	}
	if (Touched(EFPSGraphicsOption::Bloom))
	{
		Var(TEXT("r.BloomQuality"), !IsWanted(EFPSGraphicsOption::Bloom) ? 0 : bSmall ? 2 : 5);
	}
	if (Touched(EFPSGraphicsOption::SuperResolution))
	{
		Var(TEXT("r.AntiAliasingMethod"), IsWanted(EFPSGraphicsOption::SuperResolution) ? 4 : bSmall ? 1 : 2);
	}

	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (UExponentialHeightFogComponent* Fog = It->FindComponentByClass<UExponentialHeightFogComponent>())
		{
			Fog->SetVolumetricFog(bFog);
		}
		if (UDirectionalLightComponent* Sun = It->FindComponentByClass<UDirectionalLightComponent>(); Sun && Sun->ContactShadowLength != 0.04f)
		{
			Sun->ContactShadowLength = 0.04f;  // only drawn while r.ContactShadows is on
			Sun->MarkRenderStateDirty();
		}
		if (AFPSMissionAtmosphere* Atmosphere = Cast<AFPSMissionAtmosphere>(*It))
		{
			Atmosphere->SetGraphics(bShadows, bFog, !bSmall);
		}
	}

	FString On;
	for (int32 Index = 0; Index < (int32)EFPSGraphicsOption::Count; ++Index)
	{
		const EFPSGraphicsOption Option = (EFPSGraphicsOption)Index;
		On += IsActive(Option) ? FString(TEXT(" ")) + Info(Option).Key : IsWanted(Option) ? FString::Printf(TEXT(" (%s)"), Info(Option).Key) : FString();
	}
	UE_LOG(LogTemp, Log, TEXT("[Graphics] %s  //  on:%s"), *GetSystem().Describe(), *On);
}

// ------------------------------------------------------------------------------------------------------------ presets

void UFPSGraphicsOptions::ApplyPreset(UWorld* World, int32 Preset, float& OutScreenPercentage, int32& OutFpsLimit)
{
	Preset = FMath::Clamp(Preset, 0, 3);
	const FPreset& Chosen = Presets[Preset];
	OutScreenPercentage = Chosen.ScreenPercentage;
	OutFpsLimit = Chosen.FpsLimit;

	if (UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings())
	{
		Settings->SetOverallScalabilityLevel(Chosen.Scalability);
		Settings->SetResolutionScaleValueEx(Chosen.ScreenPercentage);
		Settings->SetFrameRateLimit((float)Chosen.FpsLimit);
		Settings->ApplySettings(false);
		Settings->SaveSettings();
	}
	RunPreset(World, Chosen, Chosen.FpsLimit);
	if (AFPSMissionGameMode* Mission = Preset == 0 ? World->GetAuthGameMode<AFPSMissionGameMode>() : nullptr)
	{
		Mission->ApplyLaptopBaseline();  // the mission has a still lighter one
	}

	// The switches follow the preset again: bounced light from High up, virtual shadows and ray tracing on Ultra.
	for (const FOptionInfo& Option : Options)
	{
		if (&Option == &Info(EFPSGraphicsOption::ShipRoll))
		{
			continue;
		}
		GConfig->RemoveKey(OptionsSection, Option.Key, GGameUserSettingsIni);
	}
	GConfig->RemoveKey(OptionsSection, TEXT("RenderScale"), GGameUserSettingsIni);
	GConfig->SetInt(OptionsSection, TEXT("Preset"), Preset, GGameUserSettingsIni);
	GConfig->SetBool(OptionsSection, Info(EFPSGraphicsOption::Lumen).Key, Preset >= 2, GGameUserSettingsIni);
	GConfig->SetBool(OptionsSection, Info(EFPSGraphicsOption::VirtualShadows).Key, Preset == 3, GGameUserSettingsIni);
	GConfig->SetBool(OptionsSection, Info(EFPSGraphicsOption::RayTracing).Key, Preset == 3, GGameUserSettingsIni);
	Save();

	Apply(World);
	UE_LOG(LogTemp, Log, TEXT("[Graphics] preset %d"), Preset);
}

bool UFPSGraphicsOptions::CheckSystem(UWorld* World)
{
	const FFPSSystemProfile& System = GetSystem();
	const FString Signature = FString::Printf(TEXT("%s SM%d"), *System.Adapter, System.bShaderModel6 ? 6 : 5);
	FString Known;
	GConfig->GetString(OptionsSection, TEXT("CheckedSystem"), Known, GGameUserSettingsIni);
	const bool bNew = Known != Signature;
	if (bNew)
	{
		GConfig->SetString(OptionsSection, TEXT("CheckedSystem"), *Signature, GGameUserSettingsIni);
		GConfig->SetBool(OptionsSection, TEXT("CheckSeen"), false, GGameUserSettingsIni);
		Save();
		float ScreenPercentage;
		int32 FpsLimit;
		ApplyPreset(World, System.RecommendedPreset, ScreenPercentage, FpsLimit);
	}
	bool bSeen = false;
	GConfig->GetBool(OptionsSection, TEXT("CheckSeen"), bSeen, GGameUserSettingsIni);
	const bool bAllSupported = IsSupported(EFPSGraphicsOption::Lumen) && IsSupported(EFPSGraphicsOption::RayTracing) && IsSupported(EFPSGraphicsOption::VirtualShadows);
	UE_LOG(LogTemp, Log, TEXT("[Graphics] system check: %s, recommended preset %d%s%s"), *System.Describe(), System.RecommendedPreset,
		bNew ? TEXT(", first time on this card") : TEXT(""), bAllSupported ? TEXT(", everything supported") : TEXT(""));
	return !bSeen && !bAllSupported;
}

void UFPSGraphicsOptions::MarkSystemCheckSeen()
{
	GConfig->SetBool(OptionsSection, TEXT("CheckSeen"), true, GGameUserSettingsIni);
	Save();
}

// -------------------------------------------------------------------------------------------------------------- words

FString UFPSGraphicsOptions::GetName(EFPSGraphicsOption Option)
{
	return Info(Option).Name;
}

FString UFPSGraphicsOptions::GetReplacement(EFPSGraphicsOption Option)
{
	if (Option == EFPSGraphicsOption::RayTracing && !IsSupported(EFPSGraphicsOption::Lumen))
	{
		return Info(EFPSGraphicsOption::Reflections).Name;  // there is no Lumen to trace for
	}
	return Info(Option).Replacement ? Info(Option).Replacement : TEXT("");
}

FText UFPSGraphicsOptions::GetLabel(EFPSGraphicsOption Option)
{
	const TCHAR* State = !IsSupported(Option) ? TEXT("NOT ON THIS PC") : IsWanted(Option) ? TEXT("ON") : TEXT("OFF");
	return FText::FromString(FString::Printf(TEXT("%s: [ %s ]"), Info(Option).Name, State));
}

FText UFPSGraphicsOptions::GetTooltip(EFPSGraphicsOption Option)
{
	const FOptionInfo& Row = Info(Option);
	FString Text = FString::Printf(TEXT("%s\n%s\n\n%s"), Row.Name, Row.What, Row.Cost);
	FString Why;
	if (!IsSupported(Option, &Why))
	{
		Text += FString::Printf(TEXT("\n\nNOT AVAILABLE: %s"), *Why);
		Text += FString::Printf(TEXT("\nThe game uses %s instead."), *GetReplacement(Option));
	}
	return FText::FromString(Text);
}
