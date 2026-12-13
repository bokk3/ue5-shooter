#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FPSProjectileBase.generated.h"

class USphereComponent;
class UProjectileMovementComponent;
class UParticleSystem;
class USoundBase;

UENUM(BlueprintType)
enum class EFPSProjectileType : uint8
{
	FragGrenade     UMETA(DisplayName = "Cookable Frag Grenade"),
	Semtex          UMETA(DisplayName = "Sticky Semtex"),
	Flashbang       UMETA(DisplayName = "Concussive Flashbang"),
	SmokeGrenade    UMETA(DisplayName = "Volumetric Smoke Grenade"),
	ThrowingKnife   UMETA(DisplayName = "Throwing Knife")
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnProjectileDetonatedSignature, const FVector&, ExplosionLocation);

/**
 * AAA FPS Tactical Projectile Base Actor
 * Handles cookable grenade fuses, sticky Semtex physics, flashbang LOS blinding, and radial damage.
 */
UCLASS()
class NOBLEFERMI_API AFPSProjectileBase : public AActor
{
	GENERATED_BODY()

public:
	AFPSProjectileBase();

	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Projectile|Components")
	TObjectPtr<USphereComponent> CollisionSphere;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Projectile|Components")
	TObjectPtr<UProjectileMovementComponent> ProjectileMovement;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Projectile|Components")
	TObjectPtr<UStaticMeshComponent> ProjectileMesh;

	UPROPERTY(BlueprintAssignable, Category = "Projectile|Events")
	FOnProjectileDetonatedSignature OnDetonated;

	// Projectile Parameters
	UPROPERTY(ReplicatedUsing = OnRep_ProjectileType, EditDefaultsOnly, BlueprintReadOnly, Category = "Projectile|Type")
	EFPSProjectileType ProjectileType = EFPSProjectileType::FragGrenade;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Projectile|Fuse")
	float FuseTimeRemaining = 4.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Projectile|Damage")
	float BaseExplosionDamage = 220.0f;  // an operator takes 200 (health and plates)

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Projectile|Damage")
	float MinimumDamage = 20.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Projectile|Damage")
	float InnerDamageRadius = 250.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Projectile|Damage")
	float OuterDamageRadius = 750.0f;

	/** Flashbang: blinds fully up to the first distance, and not at all beyond the second. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Projectile|Flash")
	float FlashInnerRadius = 600.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Projectile|Flash")
	float FlashOuterRadius = 1800.0f;

	/** Seconds blind for a player who looks straight into it; a bot stays out of the fight a little longer. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Projectile|Flash")
	float FlashSeconds = 3.4f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Projectile|Flash")
	float BotFlashSeconds = 5.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Projectile|Effects")
	TObjectPtr<USoundBase> DetonationSound;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Projectile|Effects")
	TObjectPtr<USoundBase> SemtexBeepSound;

	UFUNCTION(BlueprintCallable, Category = "Projectile")
	void SetProjectileType(EFPSProjectileType NewType);

	UFUNCTION(BlueprintCallable, Category = "Projectile")
	void InitializeFuse(float CustomFuseTime, AController* InstigatingController);

	UFUNCTION(BlueprintCallable, Category = "Projectile")
	void Detonate();

	virtual void Tick(float DeltaTime) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	UFUNCTION()
	void OnRep_ProjectileType();

	UFUNCTION()
	void OnBounce(const FHitResult& ImpactResult, const FVector& ImpactVelocity);

	UFUNCTION()
	void OnStopped(const FHitResult& ImpactResult);

	/** What everyone sees and hears; damage and blinding are the server's. */
	UFUNCTION(NetMulticast, Reliable)
	void MulticastDetonated(FVector_NetQuantize Where);

	UPROPERTY()
	TObjectPtr<UStaticMesh> FragMesh;

	UPROPERTY()
	TObjectPtr<UStaticMesh> FlashMesh;

	UPROPERTY()
	TObjectPtr<UStaticMesh> SmokeMesh;

	UPROPERTY()
	TObjectPtr<USoundBase> BounceSound;

	UFUNCTION()
	void OnProjectileHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);

	void PlaySemtexBeep();
	void BlindEveryone(const FVector& Where);

private:
	FTimerHandle FuseTimerHandle;
	FTimerHandle SemtexBeepTimerHandle;
	bool bHasStuck = false;
	bool bHasDetonated = false;
	FRotator Spin = FRotator::ZeroRotator;
};
