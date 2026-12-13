#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FPSMissionActors.generated.h"

class UAudioComponent;
class USoundBase;
class UMaterialInstanceDynamic;
class UPointLightComponent;

/** What the player has to do inside a zone before the mission moves on. */
UENUM(BlueprintType)
enum class EFPSMissionGoal : uint8
{
	None,      // reaching the next zone is enough
	Interact,  // hold E at GoalPoint for GoalSeconds
	HoldOut    // stay in the zone for GoalSeconds
};

/**
 * One leg of a mission. Zones are visited in order of Index. Reaching a zone sets a checkpoint (the PlayerStart tagged
 * Checkpoint<Index>), shows the area name and the objective, and raises the event "Zone<Index>". A zone with a goal holds
 * the mission until the goal is done, then raises DoneEvent. Finishing the last zone's goal wins the mission.
 */
UCLASS()
class NOBLEFERMI_API AFPSMissionZone : public AActor
{
	GENERATED_BODY()

public:
	AFPSMissionZone();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	int32 Index = 0;

	/** Half size of the zone box, in the actor's own axes (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FVector Extent = FVector(600.0f, 600.0f, 400.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FString AreaName;

	/** Objective shown once this zone is reached. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FString Objective;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	EFPSMissionGoal Goal = EFPSMissionGoal::None;

	/** World position of the goal (the radio to sabotage, the boat to board). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FVector GoalPoint = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float GoalSeconds = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FString GoalPrompt;

	/** Objective shown after the goal is done. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FString ObjectiveAfterGoal;

	/** Event raised when the goal is done. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FName DoneEvent;

	bool Contains(const FVector& WorldPoint, float Scale = 1.0f) const;
};

/** Where a guard appears, what wakes it up and how it behaves. */
UCLASS()
class NOBLEFERMI_API AFPSMissionGuardSpawn : public AActor
{
	GENERATED_BODY()

public:
	AFPSMissionGuardSpawn();

	/** Mission event that spawns this guard: "Zone0", "Zone1", ... or a zone's DoneEvent. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FName SpawnEvent = TEXT("Zone0");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float SpawnDelay = 0.0f;

	/** World points the guard walks between, in order. Empty: stands guard at the spawn. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	TArray<FVector> PatrolPoints;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float SightRange = 2600.0f;

	/** How far the guard leaves its post in a fight. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float LeashRadius = 900.0f;

	/** Attackers know where the player is and push towards them (reinforcements). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	bool bAssault = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FString Callsign = TEXT("MARE GUARD");

	/** Wearable names (DA_Wear_<Name>) the guard puts on. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	TArray<FString> Outfit;
};

/** Many copies of one mesh in one actor, filled by the map script: plants, trees, house boxes, windows. */
UCLASS()
class NOBLEFERMI_API AFPSMissionInstances : public AActor
{
	GENERATED_BODY()

public:
	AFPSMissionInstances();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mission")
	TObjectPtr<class UHierarchicalInstancedStaticMeshComponent> Instances;

	/**
	 * Adds copies. Custom holds NumCustom values per instance (per-instance custom data; M_Favela_Surface reads tint RGB,
	 * paint peel and base height).
	 */
	UFUNCTION(BlueprintCallable, Category = "Mission")
	void AddCopies(const TArray<FTransform>& Transforms, int32 NumCustom, const TArray<float>& Custom);
};

/** The walkable line through the mission, used by the automatic playthrough (-NFMissionPlay). */
UCLASS()
class NOBLEFERMI_API AFPSMissionRoute : public AActor
{
	GENERATED_BODY()

public:
	AFPSMissionRoute();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	TArray<FVector> Points;
};

/** Look and sound of the mission at one point along X. Values between keys are interpolated. */
USTRUCT(BlueprintType)
struct FFPSMissionMood
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mood")
	float X = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mood")
	float FogDensity = 0.03f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mood")
	float FogStart = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mood")
	FLinearColor FogColor = FLinearColor(0.01f, 0.02f, 0.03f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mood")
	float KeyLight = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mood")
	FLinearColor KeyColor = FLinearColor(0.5f, 0.7f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mood")
	float SkyLight = 0.5f;

	/** 0 = deep night, 1 = first light over the sea. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mood")
	float Dawn = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mood")
	float Exposure = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mood")
	float JungleSound = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mood")
	float TownSound = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mood")
	float SeaSound = 0.0f;
};

/**
 * Blends fog, light, sky and ambience along the mission's X axis as the player moves, so one level runs from a night
 * jungle to dawn at the sea. Drives the level's own directional light, sky light, height fog and the sky and water
 * meshes tagged "MissionSky". Point lights on actors tagged "Flicker" burn like a fire.
 */
UCLASS()
class NOBLEFERMI_API AFPSMissionAtmosphere : public AActor
{
	GENERATED_BODY()

public:
	AFPSMissionAtmosphere();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	TArray<FFPSMissionMood> Moods;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission|Sound")
	TObjectPtr<USoundBase> JungleLoop;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission|Sound")
	TObjectPtr<USoundBase> TownLoop;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission|Sound")
	TObjectPtr<USoundBase> SeaLoop;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission|Sound")
	TObjectPtr<USoundBase> TensionLoop;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission|Sound")
	TObjectPtr<USoundBase> CombatLoop;

	/** The player's light ([F]), in unitless light units. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float FlashlightIntensity = 9000.0f;

	/** Exposure added by night vision ([N]), in stops. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float NightVisionStops = 1.15f;

	/** Snap to the mood at the viewer instead of blending (after a respawn or a camera cut). */
	void SnapNextFrame() { bSnap = true; }

	/** 0 = nobody knows, 1 = open fight. Drives the music. */
	float CombatLevel = 0.0f;

	/** Night vision: a little brighter, green, and everything warm stands out. */
	void SetNightVision(bool bEnabled);
	bool IsNightVisionOn() const { return bNightVision; }

	/** The level is lit without shadows and with plain fog; the graphics settings can add both. */
	void SetGraphics(bool bShadows, bool bVolumetricFog, bool bFullQuality);

private:
	FFPSMissionMood SampleMood(float X) const;
	void ApplyMood(const FFPSMissionMood& Mood);

	/** Lays the heat glow over everyone (the dead cool down) and over running engines and fires; takes it off again when off. */
	void UpdateHeat(float DeltaSeconds);
	void SetHeat(class UMeshComponent* Mesh, float Heat);

	UPROPERTY()
	TObjectPtr<class UMaterialInterface> HeatMaterial;

	/** One material per step of heat, shared by everything that warm. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> HeatSteps;

	TArray<TWeakObjectPtr<class UMeshComponent>> HotMeshes;
	TArray<TPair<TWeakObjectPtr<class UMeshComponent>, float>> HotProps;
	TMap<TWeakObjectPtr<class AFPSCharacter>, float> Cooling;
	float HeatTimer = 0.0f;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> JungleAudio;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> TownAudio;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> SeaAudio;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> TensionAudio;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> CombatAudio;

	UPROPERTY(VisibleAnywhere, Category = "Mission")
	TObjectPtr<class UPostProcessComponent> PostProcess;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> SkyMaterials;

	TWeakObjectPtr<class UDirectionalLightComponent> KeyLight;
	TWeakObjectPtr<class USkyLightComponent> SkyLight;
	TWeakObjectPtr<class UExponentialHeightFogComponent> Fog;

	struct FFlicker
	{
		TWeakObjectPtr<UPointLightComponent> Light;
		float BaseIntensity = 0.0f;
		float Phase = 0.0f;
	};
	TArray<FFlicker> Flickers;

	FFPSMissionMood Current;
	float MusicTension = 0.0f;
	float MusicCombat = 0.0f;
	bool bSnap = true;
	bool bNightVision = false;
	bool bVolumetric = false;
};
