#pragma once

#include "CoreMinimal.h"
#include "Engine/NetSerialization.h"
#include "Mission/FPSMissionSetPieces.h"
#include "FPSMissionHelicopter.generated.h"

class AFPSCharacter;
class UAudioComponent;
class USpotLightComponent;
class UStaticMeshComponent;

/** From this event on the helicopter flies round these points. */
USTRUCT(BlueprintType)
struct FFPSHelicopterStation
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FName Event;

	/** World, in this order and round again. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	TArray<FVector> Points;

	/** It looks for you with its light and shoots. Off: it only flies. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	bool bHunts = true;
};

/**
 * A helicopter over the roofs. Its light feels its way around you; stay in the light, or in the open for long, and it has you: then
 * the man in the door shoots in bursts and the guards around you know where you are. A roof, a wall or smoke between you and it makes
 * it lose you. Bullets do nothing to it.
 *
 * The server flies it and shoots. Where it is, where its light points and each shot go to the other PCs.
 */
UCLASS()
class NOBLEFERMI_API AFPSMissionHelicopter : public AFPSMissionSetPiece
{
	GENERATED_BODY()

public:
	AFPSMissionHelicopter();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void OnMissionEvent(FName Event) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mission")
	TObjectPtr<UStaticMeshComponent> Body;

	/** Long blades that turn over the model's own. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mission")
	TObjectPtr<USceneComponent> Rotor;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mission")
	TObjectPtr<USpotLightComponent> Light;

	/** The beam itself, which you also see by day and in smoke. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mission")
	TObjectPtr<UStaticMeshComponent> Beam;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mission")
	TObjectPtr<UAudioComponent> Noise;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	TArray<FFPSHelicopterStation> Stations;

	/** It flies away and is gone. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FName LeaveEvent;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	TObjectPtr<USoundBase> RotorLoop;

	/** cm/s */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float Speed = 1300.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float Sight = 5500.0f;

	/** In its light this long and it has you; next to the light but in the open it takes several times longer. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float Patience = 1.3f;

	/** Out of its sight this long and it has lost you. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float LosesAfter = 1.8f;

	/** Per bullet. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float Damage = 11.0f;

	/** For level scripts. Front: which way the model's nose points (degrees from +X). */
	UFUNCTION(BlueprintCallable, Category = "Mission")
	void SetLook(UStaticMesh* Model, float Front, UMaterialInterface* BladeMaterial);

	/** How sure the helicopters are of somebody: 1 = they shoot. */
	static float GetDetection(const UWorld* World);

private:
	void Fly(float DeltaSeconds);
	void Look(float DeltaSeconds);
	void Shoot(float DeltaSeconds);
	void Show(float DeltaSeconds);
	void Spot(const AFPSCharacter& Person);
	bool CanSee(const AFPSCharacter& Person) const;
	AFPSCharacter* PickTarget() const;

	/** One bullet, for the eyes and ears of every PC. */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastShot(FVector_NetQuantize From, FVector_NetQuantize To, bool bHitPerson);

	/** Where the light points. */
	UPROPERTY(Replicated)
	FVector_NetQuantize LookAt = FVector::ZeroVector;

	/** How sure it is, in hundredths. */
	UPROPERTY(Replicated)
	uint8 SureStep = 0;

	UPROPERTY(Replicated)
	bool bLampOn = false;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> GunSound;

	int32 Station = -1;
	int32 Point = 0;
	float PointTimer = 0.0f;
	FVector Flight = FVector::ZeroVector;  // cm/s
	TWeakObjectPtr<AFPSCharacter> Target;
	FVector LastSeen = FVector::ZeroVector;
	float LookTimer = 0.0f;
	float Sure = 0.0f;      // 0..1
	float Unseen = 100.0f;  // seconds since it saw its target
	bool bSpotted = false;
	bool bSees = false;
	float BurstTimer = 0.0f;
	int32 BulletsLeft = 0;
	float LeavingFor = -1.0f;
	FVector ShownLookAt = FVector::ZeroVector;
};
