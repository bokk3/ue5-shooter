#pragma once

#include "CoreMinimal.h"
#include "Mission/FPSMissionSetPieces.h"
#include "FPSMissionMachines.generated.h"

class UInstancedStaticMeshComponent;
class UPointLightComponent;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * A crane that carries a load over the heads of the players. It works by itself, on the server's clock, between two places on the
 * ground, so it shuts one way and opens another; or (DropEvent) it waits with its load in the air and lets go of it once.
 *
 * Nobody is crushed by the working crane: whoever stands under the load is pushed out from under it, and it hurts. The load that is
 * dropped does crush.
 */
UCLASS()
class NOBLEFERMI_API AFPSMissionCrane : public AFPSMissionSetPiece
{
	GENERATED_BODY()

public:
	AFPSMissionCrane();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void OnMissionEvent(FName Event) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mission")
	TObjectPtr<UStaticMeshComponent> Cargo;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mission")
	TObjectPtr<UStaticMeshComponent> Hook;

	/** Runs along the beam, right above the load. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mission")
	TObjectPtr<UStaticMeshComponent> Trolley;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mission")
	TObjectPtr<UStaticMeshComponent> Cable;

	/** Blinks while the load moves. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mission")
	TObjectPtr<UPointLightComponent> Beacon;

	/** The two places, world: the middle of the load's underside when it stands there. A dropped load goes from A to B. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FVector PlaceA = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FVector PlaceB = FVector::ZeroVector;

	/** World Z of the load's underside while it travels, and of the beam above it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float TravelZ = 700.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float BeamZ = 1300.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float RestSeconds = 9.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float LiftSeconds = 4.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float MoveSeconds = 7.0f;

	/** Seconds ahead of the other cranes. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float Phase = 0.0f;

	/** Not none: hangs in the air above A until this event, then swings over to B and lets go. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FName DropEvent;

	/** Raised when the dropped load lands. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FName LandedEvent;

	/** The working crane stands still from this event on. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FName StopEvent;

	/** For level scripts. */
	UFUNCTION(BlueprintCallable, Category = "Mission")
	void SetLook(UStaticMesh* LoadMesh, UStaticMesh* HookMesh, UMaterialInterface* Steel);

private:
	/** Where the underside of the load is at this time. */
	FVector PlaceAt(double Time, bool& bOutMoving, bool& bOutLowering) const;
	void Put(const FVector& Underside);
	void PushOut(const FVector& Underside);
	void Land();

	double DroppedAt = -1.0;
	double StoppedAt = -1.0;
	bool bLanded = false;
	float PushTimer = 0.0f;
	FVector HalfSize = FVector(300.0f, 122.0f, 130.0f);
	float CargoDown = 0.0f;  // from the mesh's origin to its underside
};

/** Something blows up: a row of explosions that really hurt, and then a column of black smoke for the rest of the mission. */
UCLASS()
class NOBLEFERMI_API AFPSMissionBlast : public AFPSMissionSetPiece
{
	GENERATED_BODY()

public:
	AFPSMissionBlast();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void OnMissionEvent(FName Event) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mission")
	TObjectPtr<UInstancedStaticMeshComponent> Smoke;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FName StartEvent;

	/** World. They go off one after the other. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	TArray<FVector> Points;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float Delay = 1.2f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float Between = 0.45f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float Damage = 260.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float DamageRadius = 1100.0f;

	/** How high the smoke climbs; 0 = no smoke. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float SmokeHeight = 4200.0f;

private:
	float Elapsed = -1.0f;  // since the event; below zero: not yet
	int32 NextPoint = 0;
};
