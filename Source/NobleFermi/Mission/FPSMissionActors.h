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
	HoldOut,   // stay in the zone for GoalSeconds
	Collect    // find every AFPSMissionFind of this zone, in any order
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

	/** Shown while the player is outside the zone of a hold-out. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FString StayText = TEXT("GET BACK TO THE PIER");

	/** Event raised when the goal is done. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FName DoneEvent;

	/** The goal waits until the one you bring along (UFPSCompanionComponent) is there too. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	bool bNeedsCompanion = false;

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

	/** Carries a shotgun. Once he knows where you are he runs at you, fires up close, and never falls back. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	bool bRusher = false;

	/** Walks with a light that swings from side to side. He sees well in it and badly next to it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	bool bLamp = false;

	/** Not none: carries a radio. Once he knows where you are he stands still and calls; left alone, he raises this event. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FName CallEvent;

	/** Stays at his post with a long rifle, sees very far and shows it: a red line, then a shot (UFPSSniperLaserComponent). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	bool bSniper = false;

	/** Thick armour, also around the head: slow, hard to shake and he fires long bursts. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	bool bHeavy = false;

	/** Only comes if this has happened already, or only if it has not. For legs that can be done in any order. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FName IfEvent;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FName UnlessEvent;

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

	/** 0 = dry, 1 = downpour. Rooms keep it out by themselves. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mood")
	float Rain = 0.0f;

	/** How much of a lightning flash reaches this place: 1 = open deck, 0.2 = through a porthole. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mood")
	float Lightning = 0.0f;

	static FFPSMissionMood Blend(const FFPSMissionMood& A, const FFPSMissionMood& B, float T);
};

/**
 * Blends fog, light, sky and ambience along the mission's X axis as the player moves, so one level runs from a night
 * jungle to dawn at the sea. Drives the level's own directional light, sky light, height fog and the sky and water
 * meshes tagged "MissionSky". Inside an AFPSMissionRoom the room's own mood counts instead.
 *
 * Lights can be tagged "Flicker" (burns like a fire), "Tube" (a fluorescent tube that is failing) or "Alarm" (pulses). An
 * actor tagged "Spin:<degrees per second>" turns round, "Heat:<0..1.5>" glows in night vision.
 * The mission event "Lightning" strikes at once.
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

	/** A flash about this often (seconds), 0 = never. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission|Storm")
	float LightningEvery = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission|Storm")
	TArray<TObjectPtr<USoundBase>> Thunder;

	/** Key light of a full flash. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission|Storm")
	float LightningPower = 9.0f;

	/** The opening title. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FString Title = TEXT("MARÉ ESCURA");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FString Subtitle = TEXT("04:12  //  OUTSIDE ROCHA VELHA");

	/** The player's light ([F]), in unitless light units. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float FlashlightIntensity = 9000.0f;

	/** Exposure added by night vision ([N]), in stops. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float NightVisionStops = 1.15f;

	/** Snap to the mood at the viewer instead of blending (after a respawn or a camera cut). */
	void SnapNextFrame() { SnapFrames = 3; }  // the camera itself may be a frame behind

	void OnMissionEvent(FName Event);

	/** Night vision: a little brighter, green, and everything warm stands out. */
	void SetNightVision(bool bEnabled);
	bool IsNightVisionOn() const { return bNightVision; }

	/** The level is lit without shadows and with plain fog; the graphics settings can add both. */
	void SetGraphics(bool bShadows, bool bVolumetricFog, bool bFullQuality);

private:
	FFPSMissionMood SampleMood(float X) const;

	/** The mood for this viewpoint: along X or of the room, with the steam or water the camera is in. */
	FFPSMissionMood MoodAt(const FVector& View);
	void UpdateStorm(const FVector& View, float DeltaSeconds);
	void Strike();
	void ApplyMood(const FFPSMissionMood& Mood);

	/** Lays the heat glow over everyone (the dead cool down) and over running engines and fires; takes it off again when off. */
	void UpdateHeat(float DeltaSeconds);
	void SetHeat(class UMeshComponent* Mesh, float Heat);

	UPROPERTY()
	TObjectPtr<class UMaterialInterface> HeatMaterial;

	UPROPERTY()
	TObjectPtr<class UMaterialInterface> RainMaterial;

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

	TWeakObjectPtr<class AFPSMissionRoom> Room;
	TWeakObjectPtr<class AFPSWeatherManager> Weather;
	bool bRains = false;
	float NextFlash = 8.0f;
	float FlashAge = 100.0f;
	float Flash = 0.0f;
	float ThunderDelay = -1.0f;

	enum class EFlicker : uint8 { Fire, Tube, Alarm };
	TArray<TPair<TWeakObjectPtr<AActor>, float>> Spinning;

	struct FFlicker
	{
		EFlicker Kind = EFlicker::Fire;
		TWeakObjectPtr<UPointLightComponent> Light;
		float BaseIntensity = 0.0f;
		float Phase = 0.0f;
	};
	TArray<FFlicker> Flickers;

	FFPSMissionMood Current;
	float MusicTension = 0.0f;
	float MusicCombat = 0.0f;
	int32 SnapFrames = 3;
	bool bNightVision = false;
	bool bVolumetric = false;
};
