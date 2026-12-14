#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "FPSGraphicsOptions.generated.h"

enum class EFPSGraphicsOption : uint8
{
	Lumen,
	RayTracing,
	VirtualShadows,
	Shadows,
	VolumetricFog,
	ScreenSpaceGI,
	Reflections,
	AmbientOcclusion,
	ContactShadows,
	Bloom,
	SuperResolution,
	ShipRoll,  // comfort, not looks: no preset touches it
	Count
};

/** What the graphics card and the way the game was started can do. */
struct FFPSSystemProfile
{
	FString Adapter;
	bool bIntegrated = false;
	bool bShaderModel6 = false;
	bool bDirectX11 = false;
	int32 VideoMemoryMB = 0;
	int32 RecommendedPreset = 0;  // 0 laptop, 1 balanced, 2 high, 3 ultra

	FString Describe() const;
};

/**
 * Every graphics effect the player can switch, the four presets, and what this PC can do of it.
 *
 * Full quality is the rule: Lumen, hardware ray tracing and virtual shadow maps are used wherever the card has them. Where
 * it has not, the switch is greyed out in the settings with the reason (GetTooltip), and something that does work takes its
 * place (GetReplacement). The choice is kept, so the same settings file shows everything on a better PC.
 *
 * A switch the player never touched follows the preset, and a level may set its own baseline under it (the mission does, for
 * integrated graphics). A switch that was touched wins from both. Kept in GameUserSettings.ini, applied when a level starts.
 */
UCLASS()
class NOBLEFERMI_API UFPSGraphicsOptions : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaTime) override;
	virtual bool IsTickable() const override { return !bApplied && Super::IsTickable(); }
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UFPSGraphicsOptions, STATGROUP_Tickables); }

	static const FFPSSystemProfile& GetSystem();

	/** Can this PC do it at all? If not, why. */
	static bool IsSupported(EFPSGraphicsOption Option, FString* OutWhy = nullptr);

	/** The switch is on, whether or not this PC can do it. */
	static bool IsWanted(EFPSGraphicsOption Option);

	/** On, possible, and not overruled by another switch: what you actually see. */
	static bool IsActive(EFPSGraphicsOption Option);

	static void Set(UWorld* World, EFPSGraphicsOption Option, bool bOn);

	/** Console variables, and the lights and fog of this level. */
	static void Apply(UWorld* World);

	/** 0 laptop, 1 balanced, 2 high, 3 ultra. */
	static void ApplyPreset(UWorld* World, int32 Preset, float& OutScreenPercentage, int32& OutFpsLimit);

	/** The preset chosen last, kept between sessions. */
	static int32 GetPreset();

	/** Render scale in percent: the player's own, else the preset's. */
	static float GetRenderScale();
	static void SetRenderScale(UWorld* World, float Percentage);

	static FString GetName(EFPSGraphicsOption Option);
	static FString GetReplacement(EFPSGraphicsOption Option);
	static FText GetLabel(EFPSGraphicsOption Option);
	static FText GetTooltip(EFPSGraphicsOption Option);

	/** First start on this card: picks the preset that suits it. True if the player should see what is replaced. */
	static bool CheckSystem(UWorld* World);
	static void MarkSystemCheckSeen();

private:
	bool bApplied = false;
};
