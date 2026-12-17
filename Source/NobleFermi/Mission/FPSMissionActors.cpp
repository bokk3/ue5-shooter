#include "Mission/FPSMissionActors.h"
#include "Mission/FPSMissionGameState.h"
#include "Mission/FPSMissionSetPieces.h"
#include "Camera/PlayerCameraManager.h"
#include "Character/FPSCharacter.h"
#include "Components/AudioComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Environment/FPSWeatherManager.h"
#include "EngineUtils.h"
#include "Engine/StaticMesh.h"
#include "Algo/AnyOf.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"
#include "Weapons/FPSWeaponBase.h"

AFPSMissionZone::AFPSMissionZone()
{
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

bool AFPSMissionZone::Contains(const FVector& WorldPoint, float Scale) const
{
	const FVector Local = GetActorTransform().InverseTransformPositionNoScale(WorldPoint).GetAbs();
	return Local.X <= Extent.X * Scale && Local.Y <= Extent.Y * Scale && Local.Z <= Extent.Z * Scale;
}

AFPSMissionGuardSpawn::AFPSMissionGuardSpawn()
{
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

AFPSMissionInstances::AFPSMissionInstances()
{
	Instances = CreateDefaultSubobject<UHierarchicalInstancedStaticMeshComponent>(TEXT("Instances"));
	Instances->SetMobility(EComponentMobility::Static);
	SetRootComponent(Instances);
}

void AFPSMissionInstances::AddCopies(const TArray<FTransform>& Transforms, int32 NumCustom, const TArray<float>& Custom)
{
	Modify();
	Instances->Modify();
	if (NumCustom > 0)
	{
		Instances->SetNumCustomDataFloats(NumCustom);
	}
	const int32 First = Instances->GetInstanceCount();
	Instances->AddInstances(Transforms, /*bShouldReturnIndices=*/ false, /*bWorldSpace=*/ true);
	for (int32 Index = 0; Index < Transforms.Num() && (Index + 1) * NumCustom <= Custom.Num(); ++Index)
	{
		Instances->SetCustomData(First + Index, MakeArrayView(Custom.GetData() + Index * NumCustom, NumCustom), false);
	}
	Instances->MarkRenderStateDirty();
}

AFPSMissionRoute::AFPSMissionRoute()
{
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

AFPSMissionAtmosphere::AFPSMissionAtmosphere()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	PostProcess = CreateDefaultSubobject<UPostProcessComponent>(TEXT("PostProcess"));
	PostProcess->SetupAttachment(RootComponent);
	PostProcess->bUnbound = true;
	PostProcess->Priority = 10.0f;

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Heat(TEXT("/Game/NobleFermi/FX/M_FX_Heat.M_FX_Heat"));
	HeatMaterial = Heat.Object;
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Rain(TEXT("/Game/NobleFermi/FX/M_FX_Rain.M_FX_Rain"));
	RainMaterial = Rain.Object;
}

void AFPSMissionAtmosphere::BeginPlay()
{
	Super::BeginPlay();

	UWorld* World = GetWorld();
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (!KeyLight.IsValid())
		{
			KeyLight = It->FindComponentByClass<UDirectionalLightComponent>();
		}
		if (!SkyLight.IsValid())
		{
			SkyLight = It->FindComponentByClass<USkyLightComponent>();
		}
		if (!Fog.IsValid())
		{
			Fog = It->FindComponentByClass<UExponentialHeightFogComponent>();
		}
		if (It->ActorHasTag(TEXT("MissionSky")))
		{
			if (UStaticMeshComponent* Mesh = It->FindComponentByClass<UStaticMeshComponent>())
			{
				if (UMaterialInstanceDynamic* Material = Mesh->CreateDynamicMaterialInstance(0))
				{
					SkyMaterials.Add(Material);
				}
			}
		}
		if (UStaticMeshComponent* Prop = It->FindComponentByClass<UStaticMeshComponent>(); Prop && Prop->GetStaticMesh())
		{
			// What is warm by itself: running generators, the wreck that still burns, lit lamps, the fires.
			const FString Name = Prop->GetStaticMesh()->GetName();
			const float Heat = Name.Contains(TEXT("Generator")) ? 0.8f : Name.Contains(TEXT("TransportHelicopter")) ? 0.22f
				: Name.Contains(TEXT("ControlCabinet")) || Name.Contains(TEXT("FieldRadio")) ? 0.3f : Name.Contains(TEXT("SM_Mis_Flame")) ? 1.5f : 0.0f;
			if (Heat > 0.0f)
			{
				HotProps.Emplace(Prop, Heat);
			}
		}
		for (const FName& Tag : It->Tags)
		{
			FString Kind, Value;
			if (Tag.ToString().Split(TEXT(":"), &Kind, &Value))
			{
				if (Kind == TEXT("Spin"))
				{
					Spinning.Emplace(*It, FCString::Atof(*Value));
				}
				else if (Kind == TEXT("Heat") && It->FindComponentByClass<UMeshComponent>())
				{
					HotProps.Emplace(It->FindComponentByClass<UMeshComponent>(), FCString::Atof(*Value));
				}
			}
		}
		const bool bTube = It->ActorHasTag(TEXT("Tube")), bAlarm = It->ActorHasTag(TEXT("Alarm"));
		if (bTube || bAlarm || It->ActorHasTag(TEXT("Flicker")))
		{
			if (UPointLightComponent* Light = It->FindComponentByClass<UPointLightComponent>())
			{
				FFlicker& Flicker = Flickers.AddDefaulted_GetRef();
				Flicker.Light = Light;
				Flicker.Kind = bTube ? EFlicker::Tube : bAlarm ? EFlicker::Alarm : EFlicker::Fire;
				Flicker.BaseIntensity = Light->Intensity;
				Flicker.Phase = FMath::FRandRange(0.0f, 50.0f);
			}
		}
	}

	for (const FFPSMissionMood& Mood : Moods)
	{
		bRains |= Mood.Rain > 0.0f;
	}
	if (bRains)
	{
		Weather = World->SpawnActor<AFPSWeatherManager>();
		if (Weather.IsValid())
		{
			Weather->RainIntensity = 0.0f;
			Weather->UseNightRain(RainMaterial, 620);
			Weather->IsSheltered = [World](const FVector& Point) { return AFPSMissionRoom::At(World, Point) != nullptr; };
		}
	}
	NextFlash = LightningEvery * 0.4f;

	auto StartLoop = [this](USoundBase* Sound) -> UAudioComponent*
	{
		// Start just above silence: a component started at zero volume may be culled and never play.
		return Sound ? UGameplayStatics::SpawnSound2D(this, Sound, 0.01f, 1.0f, 0.0f, nullptr,
			/*bPersistAcrossLevelTransition=*/ false, /*bAutoDestroy=*/ false) : nullptr;
	};
	JungleAudio = StartLoop(JungleLoop);
	TownAudio = StartLoop(TownLoop);
	SeaAudio = StartLoop(SeaLoop);
	TensionAudio = StartLoop(TensionLoop);
	CombatAudio = StartLoop(CombatLoop);

	UE_LOG(LogTemp, Log, TEXT("[Mission] atmosphere: key light %d, sky light %d, fog %d, %d sky materials, %d flickering lights, %d moods"),
		KeyLight.IsValid() ? 1 : 0, SkyLight.IsValid() ? 1 : 0, Fog.IsValid() ? 1 : 0, SkyMaterials.Num(), Flickers.Num(), Moods.Num());
}

FFPSMissionMood FFPSMissionMood::Blend(const FFPSMissionMood& A, const FFPSMissionMood& B, float T)
{
		FFPSMissionMood Out;
		Out.X = FMath::Lerp(A.X, B.X, T);
		Out.FogDensity = FMath::Lerp(A.FogDensity, B.FogDensity, T);
		Out.FogStart = FMath::Lerp(A.FogStart, B.FogStart, T);
		Out.FogColor = FMath::Lerp(A.FogColor, B.FogColor, T);
		Out.KeyLight = FMath::Lerp(A.KeyLight, B.KeyLight, T);
		Out.KeyColor = FMath::Lerp(A.KeyColor, B.KeyColor, T);
		Out.SkyLight = FMath::Lerp(A.SkyLight, B.SkyLight, T);
		Out.Dawn = FMath::Lerp(A.Dawn, B.Dawn, T);
		Out.Exposure = FMath::Lerp(A.Exposure, B.Exposure, T);
		Out.JungleSound = FMath::Lerp(A.JungleSound, B.JungleSound, T);
		Out.TownSound = FMath::Lerp(A.TownSound, B.TownSound, T);
		Out.SeaSound = FMath::Lerp(A.SeaSound, B.SeaSound, T);
		Out.Rain = FMath::Lerp(A.Rain, B.Rain, T);
		Out.Lightning = FMath::Lerp(A.Lightning, B.Lightning, T);
		return Out;
}

FFPSMissionMood AFPSMissionAtmosphere::SampleMood(float X) const
{
	if (Moods.Num() == 0)
	{
		return FFPSMissionMood();
	}
	if (X <= Moods[0].X)
	{
		return Moods[0];
	}
	for (int32 Index = 1; Index < Moods.Num(); ++Index)
	{
		const FFPSMissionMood& A = Moods[Index - 1];
		const FFPSMissionMood& B = Moods[Index];
		if (X <= B.X)
		{
			return FFPSMissionMood::Blend(A, B, FMath::SmoothStep(0.0f, 1.0f, (X - A.X) / FMath::Max(1.0f, B.X - A.X)));
		}
	}
	return Moods.Last();
}

FFPSMissionMood AFPSMissionAtmosphere::MoodAt(const FVector& View)
{
	const UWorld* World = GetWorld();
	const FFPSMissionMood Open = SampleMood(View.X);
	FFPSMissionMood Mood = Open;

	// Between two rooms (a thick wall, the camera in a door frame) the last one still counts; out of doors is only where no
	// room is anywhere near.
	AFPSMissionRoom* Now = AFPSMissionRoom::At(World, View);
	if (Now != Room.Get())
	{
		if (AFPSMissionRoom* Old = Room.Get())
		{
			Old->SetHeard(false);
		}
		if (Now)
		{
			Now->SetHeard(true);
		}
		Room = Now;
	}
	float Draft = 0.0f;
	if (Now)
	{
		Mood = Now->GetMood();
		// An open door lets the weather in.
		Draft = AFPSMissionDoor::OpenNear(World, View, true);
		Mood.JungleSound = FMath::Lerp(Mood.JungleSound, Open.JungleSound, Draft * 0.7f);
		Mood.TownSound = FMath::Lerp(Mood.TownSound, Open.TownSound, Draft * 0.7f);
		Mood.SeaSound = FMath::Lerp(Mood.SeaSound, Open.SeaSound, Draft * 0.7f);
		Mood.Lightning = FMath::Max(Mood.Lightning, Open.Lightning * Draft * 0.4f);
	}
	Mood.Rain = !Now || Now->bSeesOutside || Draft > 0.0f ? Open.Rain : 0.0f;

	if (const AFPSMissionSteam* Steam = AFPSMissionSteam::At(World, View))
	{
		const float Light = AFPSMissionSteam::GetLight(Mood.SkyLight);
		const float Density = Steam->GetDensity();
		Mood.FogDensity = FMath::Lerp(Mood.FogDensity, Steam->FogDensity, Density * Density);
		Mood.FogStart = FMath::Lerp(Mood.FogStart, 0.0f, Density);
		Mood.FogColor = FMath::Lerp(Mood.FogColor, Steam->Color * Light, FMath::Sqrt(Density));
	}
	if (AFPSMissionWater::DepthAt(World, View) > 0.0f)
	{
		Mood.FogDensity = 3.0f;
		Mood.FogStart = 0.0f;
		Mood.FogColor = FLinearColor(0.004f, 0.016f, 0.018f);
		SnapFrames = FMath::Max(SnapFrames, 1);  // through the surface is not a gradual thing
	}
	return Mood;
}

void AFPSMissionAtmosphere::Strike()
{
	FlashAge = 0.0f;
	ThunderDelay = FMath::FRandRange(0.5f, 2.8f);
	NextFlash = LightningEvery * FMath::FRandRange(0.5f, 1.6f);
}

void AFPSMissionAtmosphere::OnMissionEvent(FName Event)
{
	if (Event == TEXT("Lightning"))
	{
		Strike();
	}
}

void AFPSMissionAtmosphere::UpdateStorm(const FVector& View, float DeltaSeconds)
{
	if (AFPSWeatherManager* Rain = Weather.Get())
	{
		Rain->RainIntensity = Current.Rain;
		Rain->SetRainGlow(1.0f + 5.0f * Flash);
	}
	if (LightningEvery > 0.0f)
	{
		NextFlash -= DeltaSeconds;
		if (NextFlash <= 0.0f)
		{
			Strike();
		}
	}
	// Two strokes close together and a third, weaker one.
	FlashAge += DeltaSeconds;
	Flash = 0.0f;
	for (const FVector2f& Stroke : { FVector2f(0.0f, 0.75f), FVector2f(0.13f, 1.0f), FVector2f(0.42f, 0.45f) })
	{
		Flash = FMath::Max(Flash, FlashAge >= Stroke.X ? Stroke.Y * FMath::Exp(-(FlashAge - Stroke.X) * 11.0f) : 0.0f);
	}
	if (ThunderDelay >= 0.0f)
	{
		ThunderDelay -= DeltaSeconds;
		if (ThunderDelay < 0.0f && Thunder.Num() > 0)
		{
			UGameplayStatics::PlaySound2D(this, Thunder[FMath::RandRange(0, Thunder.Num() - 1)], FMath::Lerp(0.35f, 1.0f, Room.IsValid() ? Current.Lightning : 1.0f),
				FMath::FRandRange(0.85f, 1.05f) * (Room.IsValid() ? 0.8f : 1.0f));
		}
	}
}

void AFPSMissionAtmosphere::ApplyMood(const FFPSMissionMood& Mood)
{
	const float Bolt = Flash * Mood.Lightning;
	const FLinearColor BoltColor(0.72f, 0.84f, 1.0f);
	if (UExponentialHeightFogComponent* FogComponent = Fog.Get())
	{
		FogComponent->SetFogDensity(Mood.FogDensity);
		FogComponent->SetStartDistance(Mood.FogStart);
		FogComponent->SetFogInscatteringColor(Mood.FogColor + BoltColor * (Bolt * 0.10f));
		if (bVolumetric)
		{
			// The volume takes its colour from the lights; this is the part of the night sky that it would miss.
			FogComponent->SetVolumetricFogEmissive(Mood.FogColor * Mood.FogDensity * 0.02f);
		}
	}
	if (UDirectionalLightComponent* Light = KeyLight.Get())
	{
		Light->SetIntensity(Mood.KeyLight + Bolt * LightningPower);
		Light->SetLightColor(FMath::Lerp(Mood.KeyColor, BoltColor, FMath::Min(1.0f, Bolt * 3.0f)));
		// The moon stands behind the player in the jungle; the sun comes up over the sea ahead.
		const FVector MoonDirection(0.35, -0.55, -0.62), SunDirection(-0.92, -0.26, -0.30);
		Light->SetWorldRotation(FMath::Lerp(MoonDirection, SunDirection, FMath::SmoothStep(0.45f, 0.95f, Mood.Dawn)).Rotation());
	}
	if (USkyLightComponent* Sky = SkyLight.Get())
	{
		Sky->SetIntensity(Mood.SkyLight + Bolt * LightningPower * 0.25f);
		Sky->SetLightColor(FMath::Lerp(FLinearColor(0.30f, 0.52f, 1.0f), FLinearColor(1.0f, 0.74f, 0.66f), Mood.Dawn * Mood.Dawn));
	}
	for (UMaterialInstanceDynamic* Material : SkyMaterials)
	{
		Material->SetScalarParameterValue(TEXT("Dawn"), Mood.Dawn);
	}

	// Manual exposure: a night level must stay dark, and eye adaptation costs GPU time.
	FPostProcessSettings& Settings = PostProcess->Settings;
	Settings.bOverride_AutoExposureMethod = true;
	Settings.AutoExposureMethod = AEM_Manual;
	Settings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	Settings.AutoExposureApplyPhysicalCameraExposure = false;
	Settings.bOverride_AutoExposureBias = true;
	Settings.AutoExposureBias = Mood.Exposure + (bNightVision ? NightVisionStops : 0.0f);
	Settings.bOverride_VignetteIntensity = true;
	Settings.VignetteIntensity = bNightVision ? 1.25f : 0.3f;
	Settings.bOverride_ColorSaturation = bNightVision;
	Settings.bOverride_ColorGain = bNightVision;
	Settings.ColorSaturation = FVector4(0.0, 0.0, 0.0, 1.0);
	Settings.ColorGain = FVector4(0.45, 1.25, 0.55, 1.0);
}

void AFPSMissionAtmosphere::SetNightVision(bool bEnabled)
{
	bNightVision = bEnabled;
	HeatTimer = 0.0f;
	UpdateHeat(0.0f);
	ApplyMood(Current);
}

void AFPSMissionAtmosphere::SetHeat(UMeshComponent* Mesh, float Heat)
{
	if (!Mesh)
	{
		return;
	}
	constexpr float StepSize = 0.05f;
	const int32 Step = FMath::RoundToInt(Heat / StepSize);
	if (Mesh->IsA<USkeletalMeshComponent>())
	{
		// The clothes stand off the skin (M_Outfit moves them in the vertex shader), so an overlay would lie hidden under them:
		// the outfit has a heat of its own.
		static const FName HeatName(TEXT("Heat"));
		UMaterialInterface* Worn = Mesh->GetMaterial(0);
		float Now = 0.0f;
		if (Worn && Worn->GetScalarParameterValue(HeatName, Now) && !FMath::IsNearlyEqual(Now, Step * StepSize, 0.01f))
		{
			UMaterialInstanceDynamic* Own = Cast<UMaterialInstanceDynamic>(Worn);
			if (!Own)
			{
				Own = Mesh->CreateDynamicMaterialInstance(0);
			}
			if (Own)
			{
				Own->SetScalarParameterValue(HeatName, Step * StepSize);
				HotMeshes.AddUnique(Mesh);
			}
		}
		return;
	}
	UMaterialInstanceDynamic* Material = nullptr;
	if (Step > 0 && HeatMaterial)
	{
		if (HeatSteps.Num() <= Step)
		{
			HeatSteps.SetNum(Step + 1);
		}
		if (!HeatSteps[Step])
		{
			HeatSteps[Step] = UMaterialInstanceDynamic::Create(HeatMaterial, this);
			HeatSteps[Step]->SetScalarParameterValue(TEXT("Heat"), Step * StepSize);
		}
		Material = HeatSteps[Step];
	}
	if (Mesh->GetOverlayMaterial() != Material)
	{
		Mesh->SetOverlayMaterial(Material);
		HotMeshes.AddUnique(Mesh);
	}
}

void AFPSMissionAtmosphere::UpdateHeat(float DeltaSeconds)
{
	constexpr float CoolSeconds = 22.0f;  // a body is gone soon after that
	constexpr float Interval = 0.2f;
	HeatTimer -= DeltaSeconds;
	if (HeatTimer > 0.0f)
	{
		return;
	}
	const float Passed = Interval;
	HeatTimer = Interval;

	for (TActorIterator<AFPSCharacter> It(GetWorld()); It; ++It)
	{
		AFPSCharacter* Person = *It;
		float Warm = 1.0f;
		if (Person->IsDead())
		{
			float& Dead = Cooling.FindOrAdd(Person);
			Dead += Passed;
			Warm = 1.0f - 0.85f * FMath::Clamp(Dead / CoolSeconds, 0.0f, 1.0f);
		}
		if (!bNightVision)
		{
			continue;
		}
		if (Person->IsPlayerControlled() && Person->IsLocallyControlled())
		{
			Warm *= 0.16f;  // you, right in front of the camera: just enough to look alive
		}
		TInlineComponentArray<UMeshComponent*> Meshes(Person);
		for (UMeshComponent* Mesh : Meshes)
		{
			// Skin and clothes glow; plates, helmet and pouches keep the heat in.
			SetHeat(Mesh, Warm * (Mesh->IsA<USkeletalMeshComponent>() ? 0.95f : 0.30f));
		}
	}
	for (auto It = Cooling.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			It.RemoveCurrent();
		}
	}
	if (bNightVision)
	{
		for (const TPair<TWeakObjectPtr<UMeshComponent>, float>& Prop : HotProps)
		{
			SetHeat(Prop.Key.Get(), Prop.Value);
		}
	}
	else
	{
		for (const TWeakObjectPtr<UMeshComponent>& Mesh : HotMeshes)
		{
			SetHeat(Mesh.Get(), 0.0f);
		}
		HotMeshes.Reset();
	}
}

void AFPSMissionAtmosphere::SetGraphics(bool bShadows, bool bVolumetricFog, bool bFullQuality)
{
	if (UDirectionalLightComponent* Light = KeyLight.Get())
	{
		Light->SetDynamicShadowDistanceMovableLight(bFullQuality ? 9000.0f : 3800.0f);
		Light->SetDynamicShadowCascades(bFullQuality ? 4 : 2);
		Light->SetCascadeDistributionExponent(2.5f);
		Light->SetShadowAmount(0.85f);
		Light->SetCastShadows(bShadows);
		Light->SetVolumetricScatteringIntensity(0.5f);
	}
	if (USkyLightComponent* Sky = SkyLight.Get())
	{
		// The fog is there to show the lamps, fires and torches; lit by the whole sky it turns the night into milk.
		Sky->SetVolumetricScatteringIntensity(0.10f);
	}
	for (TActorIterator<AFPSCharacter> It(GetWorld()); It; ++It)
	{
		if (USpotLightComponent* Torch = FindObjectFast<USpotLightComponent>(*It, TEXT("MissionFlashlight")))
		{
			Torch->SetCastShadows(bShadows);
			Torch->SetVolumetricScatteringIntensity(2.0f);
		}
	}
	// Only what throws a shadow worth its price: no ground, sky, ferns, grass or the thousand window shutters.
	static const TCHAR* Skip[] = { TEXT("Terrain"), TEXT("Grass"), TEXT("Fern"), TEXT("Broadleaf"), TEXT("Flame"), TEXT("Sea"), TEXT("SkyDome"), TEXT("Island"), TEXT("WindowShutter"), TEXT("WindowBars"), TEXT("Cable") };
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (It->IsA<APawn>() || It->IsA<AFPSWeaponBase>() || It->ActorHasTag(TEXT("MissionSky")))
		{
			continue;
		}
		if (UPointLightComponent* Lamp = Cast<UPointLightComponent>(It->GetRootComponent()))
		{
			Lamp->SetCastShadows(bShadows && bFullQuality);  // every lamp and fire: only on a card of its own
			Lamp->SetVolumetricScatteringIntensity(4.0f);
			continue;
		}
		UStaticMeshComponent* Mesh = Cast<UStaticMeshComponent>(It->GetRootComponent());
		if (!Mesh || !Mesh->GetStaticMesh() || Mesh->CastShadow == bShadows)
		{
			continue;
		}
		const FString Name = Mesh->GetStaticMesh()->GetName();
		if (!bShadows || !Algo::AnyOf(Skip, [&Name](const TCHAR* Part) { return Name.Contains(Part); }))
		{
			Mesh->SetCastShadow(bShadows);
		}
	}
	bVolumetric = bVolumetricFog;
	if (UExponentialHeightFogComponent* FogComponent = Fog.Get())
	{
		FogComponent->SetVolumetricFogDistance(4500.0f);
		FogComponent->SetVolumetricFogScatteringDistribution(0.35f);
		FogComponent->SetVolumetricFogExtinctionScale(1.0f);
	}
	ApplyMood(Current);
}

void AFPSMissionAtmosphere::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!PC || !PC->PlayerCameraManager)
	{
		return;
	}
	const FVector View = PC->PlayerCameraManager->GetCameraLocation();
	const bool bWasInside = Room.IsValid();
	const FFPSMissionMood Target = MoodAt(View);
	// Along the jungle path the light changes slowly; through a door it is there in under a second.
	const float Pace = bWasInside || Room.IsValid() ? 4.0f : 1.2f;
	Current = SnapFrames > 0 ? Target : FFPSMissionMood::Blend(Current, Target, FMath::Clamp(DeltaSeconds * Pace, 0.0f, 1.0f));
	SnapFrames = FMath::Max(0, SnapFrames - 1);
	UpdateStorm(View, DeltaSeconds);
	ApplyMood(Current);

	const AFPSMissionGameState* State = AFPSMissionGameState::Get(this);
	const bool bFight = State && State->GetTension() >= 0.75f;
	MusicTension = FMath::FInterpTo(MusicTension, bFight ? 0.15f : 0.55f, DeltaSeconds, 0.6f);
	MusicCombat = FMath::FInterpTo(MusicCombat, bFight ? 0.75f : 0.0f, DeltaSeconds, bFight ? 2.0f : 0.35f);
	auto SetVolume = [](UAudioComponent* Audio, float Volume)
	{
		if (Audio)
		{
			Audio->SetVolumeMultiplier(FMath::Max(Volume, 0.001f));
		}
	};
	SetVolume(JungleAudio, Current.JungleSound);
	SetVolume(TownAudio, Current.TownSound);
	SetVolume(SeaAudio, Current.SeaSound);
	SetVolume(TensionAudio, MusicTension);
	SetVolume(CombatAudio, MusicCombat);

	UpdateHeat(DeltaSeconds);

	for (const TPair<TWeakObjectPtr<AActor>, float>& Spin : Spinning)
	{
		if (AActor* Actor = Spin.Key.Get(); Actor && !Actor->IsHidden())
		{
			Actor->AddActorWorldRotation(FRotator(0.0f, Spin.Value * DeltaSeconds, 0.0f));
		}
	}

	const float Time = GetWorld()->GetTimeSeconds();
	for (const FFlicker& Flicker : Flickers)
	{
		UPointLightComponent* Light = Flicker.Light.Get();
		if (Light && FVector::DistSquared(Light->GetComponentLocation(), View) < FMath::Square(4000.0f))
		{
			if (Flicker.Kind != EFlicker::Fire)
			{
				// A tube drops out now and then, with a few stutters; an alarm light breathes.
				const float Slow = FMath::PerlinNoise1D(Time * 0.9f + Flicker.Phase), Fast = FMath::PerlinNoise1D(Time * 19.0f + Flicker.Phase);
				const float Level = Flicker.Kind == EFlicker::Alarm ? FMath::Square(0.5f + 0.5f * FMath::Sin(Time * 6.0f)) : Slow > 0.18f ? (Fast > 0.0f ? 0.08f : 0.8f) : 1.0f;
				Light->SetIntensity(Flicker.BaseIntensity * Level * (bNightVision ? 1.7f : 1.0f));
				continue;
			}
			const float Noise = FMath::PerlinNoise1D(Time * 5.0f + Flicker.Phase) * 0.35f
				+ FMath::PerlinNoise1D(Time * 13.0f + Flicker.Phase) * 0.15f;
			Light->SetIntensity(Flicker.BaseIntensity * (1.0f + Noise) * (bNightVision ? 1.7f : 1.0f));
		}
	}
}
