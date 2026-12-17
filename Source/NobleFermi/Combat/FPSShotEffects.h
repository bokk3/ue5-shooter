#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraShakeBase.h"
#include "Subsystems/WorldSubsystem.h"
#include "FPSShotEffects.generated.h"

class AFPSWeaponBase;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UPointLightComponent;
class USoundBase;
class UStaticMesh;

/**
 * What a shot looks like: muzzle flash and its light, empty cases, sparks, dust and bullet holes (assets: Scripts/create_shot_effects.py).
 * Everything lives in fixed pools of instances, one draw call per kind, so a firefight costs the same as a single shooter.
 */
UCLASS()
class NOBLEFERMI_API UFPSShotEffects : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	UFPSShotEffects();

	static UFPSShotEffects* Get(const UObject* Context);

	/** Lights up the muzzle for a frame or three. */
	void MuzzleFlash(const AFPSWeaponBase* Weapon, bool bSuppressed);

	/** An empty case flies out, bounces with a clink and stays lying there until the pool needs it again. */
	void EjectCase(const AFPSWeaponBase* Weapon);

	/** Sparks or dust where a bullet lands, and a bullet hole in anything that doesn't move. */
	void Impact(const FHitResult& Hit, const FVector& ShotDirection);

	/** The same for a replicated shot, where only the end point is known. */
	void ImpactAt(const FVector& Muzzle, const FVector& Point, const AActor* Shooter);

	/** A frag going off: fireball, light, sparks, smoke, soot on the ground, shock and sound. */
	void Explosion(const FVector& Where);

	/** Something very heavy lands: dust all around, sparks, shock and a bang, but no fire. Radius: half its length. */
	void Crash(const FVector& Where, float Radius);

	/** A flashbang going off, as seen from outside. Blinding is up to AFPSCharacter::Flash. */
	void FlashBang(const FVector& Where);

	/** The dotted line that shows where a grenade in the hand will land. Call it every frame; it disappears by itself. */
	void ShowArc(const TArray<FVector>& Points, bool bLands);

	/** How many grenades have gone off in this world, and where the last one did. For the test runs. */
	int32 GetBlastCount() const { return BlastCount; }

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

private:
	struct FFlash
	{
		TWeakObjectPtr<const AFPSWeaponBase> Weapon;
		float Age = 1.0f;
		int32 Frames = 0;
		float Size = 0.0f;
		float Roll = 0.0f;
		float Seed = 0.0f;
		float Light = 0.0f;
		bool bActive = false;
	};
	struct FParticle
	{
		FVector Position = FVector::ZeroVector;
		FVector Velocity = FVector::ZeroVector;
		FVector3f Color = FVector3f::ZeroVector;
		float Age = 0.0f;
		float Life = 0.0f;
		float Size = 0.0f;
		float Seed = 0.0f;
		float Rise = 12.0f;
	};

	struct FCase
	{
		TWeakObjectPtr<const AFPSWeaponBase> Weapon;  // for its sound
		FVector Position = FVector::ZeroVector;
		FVector Velocity = FVector::ZeroVector;
		FVector SpinAxis = FVector::UpVector;
		FQuat Rotation = FQuat::Identity;
		FVector Scale = FVector::OneVector;
		float Spin = 0.0f;  // radians per second
		float Age = 0.0f;
		int32 Bounces = 0;
		bool bFlying = false;
	};

	struct FBlast
	{
		FVector Where = FVector::ZeroVector;
		float Age = 0.0f;
		float Life = 0.0f;
		float Light = 0.0f;
		float StarLife = 0.0f;
		float StarSize = 0.0f;
		float Seed = 0.0f;
		int32 Frames = 0;
	};

	bool EnsureComponents();
	void StartBlast(const FVector& Where, const FLinearColor& Color, float Light, float Radius, float Life, float StarSize, float StarLife);
	void AddSpark(const FVector& Where, const FVector& Velocity, float Life, float Size);
	void AddPuff(const FVector& Where, const FVector& Velocity, const FVector3f& Color, float Life, float Size, float Rise);
	void ShakeFrom(const FVector& Where, float Strength, float Radius);
	void UpdateBlasts(float DeltaTime, const FVector& Eye);
	void UpdateFire(float DeltaTime, const FVector& Eye);
	void TickGrenadeTest(float DeltaTime);
	UInstancedStaticMeshComponent* MakePool(UStaticMesh* Mesh, UMaterialInterface* Material, int32 Count, int32 CustomFloats, bool bCastShadow);
	void UpdateFlashes(float DeltaTime, const FVector& Eye);
	void UpdateSparks(float DeltaTime);
	void UpdateCases(float DeltaTime);
	void UpdateDust(float DeltaTime, const FVector& Eye);
	void TickShotTest(float DeltaTime);

	UPROPERTY()
	TObjectPtr<UStaticMesh> CubeMesh;
	UPROPERTY()
	TObjectPtr<UStaticMesh> PlaneMesh;
	UPROPERTY()
	TObjectPtr<UStaticMesh> CylinderMesh;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> FlashMaterial;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> SparkMaterial;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> DustMaterial;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> HoleMaterial;
	UPROPERTY()
	TObjectPtr<UStaticMesh> SphereMesh;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> FireMaterial;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> ScorchMaterial;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> ArcMaterial;
	UPROPERTY()
	TObjectPtr<USoundBase> ImpactSound;
	UPROPERTY()
	TObjectPtr<USoundBase> ExplosionSound;
	UPROPERTY()
	TObjectPtr<USoundBase> FlashBangSound;

	UPROPERTY(Transient)
	TObjectPtr<AActor> Host;
	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> FlashPool;
	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> SparkPool;
	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> CasePool;
	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> DustPool;
	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> HolePool;
	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> FirePool;
	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> ScorchPool;
	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> ArcPool;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UPointLightComponent>> Lights;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UPointLightComponent>> BlastLights;

	TArray<FFlash> Flashes;
	TArray<FParticle> Sparks;
	TArray<FParticle> Dust;
	TArray<FCase> Cases;
	TArray<FParticle> Fire;
	TArray<FBlast> Blasts;
	int32 NextFlash = 0;
	int32 NextSpark = 0;
	int32 NextCase = 0;
	int32 NextDust = 0;
	int32 NextHole = 0;
	int32 NextFire = 0;
	int32 NextScorch = 0;
	int32 NextBlast = 0;
	int32 BlastCount = 0;
	int32 ArcShown = 0;
	uint64 ArcFrame = 0;
	bool bSparksLive = false;
	bool bCasesLive = false;
	bool bDustLive = false;
	bool bFireLive = false;

	// -NFGrenadeTest: the same for a frag and a flashbang
	int32 TestBlasts = 0;
	int32 TestSince = -1;

	// -NFShotTest: frame-by-frame pictures of one shot on the range
	float TestTime = 0.0f;
	int32 TestFrame = -1;
};

/** A short, dry kick: up at once, back within 0.12 s. Restarts with every shot instead of piling up. */
UCLASS()
class NOBLEFERMI_API UFPSFireShakePattern : public UCameraShakePattern
{
	GENERATED_BODY()

public:
	/** Degrees. The weapon's own recoil comes on top of this and is what actually moves the aim. */
	UPROPERTY(EditAnywhere, Category = "Shake")
	float PitchKick = 1.5f;
	UPROPERTY(EditAnywhere, Category = "Shake")
	float SideNoise = 0.5f;
	UPROPERTY(EditAnywhere, Category = "Shake")
	float Frequency = 18.0f;
	UPROPERTY(EditAnywhere, Category = "Shake")
	float Duration = 0.12f;
	UPROPERTY(EditAnywhere, Category = "Shake")
	float BlendIn = 0.01f;

private:
	virtual void GetShakePatternInfoImpl(FCameraShakeInfo& OutInfo) const override;
	virtual void StartShakePatternImpl(const FCameraShakePatternStartParams& Params) override;
	virtual void UpdateShakePatternImpl(const FCameraShakePatternUpdateParams& Params, FCameraShakePatternUpdateResult& OutResult) override;
	virtual bool IsFinishedImpl() const override;
	virtual void TeardownShakePatternImpl() override;

	float Time = 0.0f;
	float Seed = 0.0f;
	bool bFirstUpdate = true;
};

/** The shock of a grenade nearby: the same pattern, longer and rougher. */
UCLASS()
class NOBLEFERMI_API UFPSBlastShake : public UCameraShakeBase
{
	GENERATED_BODY()

public:
	UFPSBlastShake(const FObjectInitializer& ObjectInitializer);

	static void Play(class APlayerController* Controller, float Scale);
};

UCLASS()
class NOBLEFERMI_API UFPSFireShake : public UCameraShakeBase
{
	GENERATED_BODY()

public:
	UFPSFireShake(const FObjectInitializer& ObjectInitializer);

	static void Play(class APlayerController* Controller, float Scale);

	/**
	 * How far the shake has turned this camera right now. Shots leave along the view without it: the shake is for the eyes
	 * only and must not throw off the next round of a burst.
	 */
	static FRotator GetOffset(const class APlayerController* Controller);
};
