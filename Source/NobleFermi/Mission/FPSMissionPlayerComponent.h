#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/NetSerialization.h"
#include "FPSMissionPlayerComponent.generated.h"

class AFPSCharacter;
class AFPSMissionDoor;
class AFPSMissionFind;
class USpotLightComponent;

/**
 * A player's operator in a mission: the keys on top of the operator's own (E use, F light, N night vision, H for who you bring along, and Enter and
 * Backspace on the win screen), the light, and healing. AFPSMissionGameMode puts one on every player's operator.
 *
 * Keys are read on the player's own PC and ask the server. The light replicates, because guards and other players see it.
 * Night vision does not: it is only how this PC draws the world.
 */
UCLASS()
class NOBLEFERMI_API UFPSMissionPlayerComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UFPSMissionPlayerComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Holds E. The server decides what that does. */
	bool IsUsing() const { return bUsing; }
	bool IsLightOn() const { return bLightOn; }

	/** Server: a short message for this player only. */
	void ShowToast(const FString& Text) { ClientToast(Text); }

	const FString& GetToast() const { return ToastText; }
	float GetToastAge() const;
	const FString& GetUsePrompt() const { return UsePrompt; }

	/** The automatic playthrough holds E by itself. */
	bool bAutoUse = false;

	/** Takes something that can be found. */
	void Take(AFPSMissionFind& Find);

private:
	UFUNCTION(Server, Reliable)
	void ServerSetUsing(bool bHeld);

	UFUNCTION(Server, Reliable)
	void ServerSetLight(bool bOn);

	UFUNCTION(Server, Reliable)
	void ServerUseDoor(AFPSMissionDoor* Door);

	UFUNCTION(Server, Reliable)
	void ServerTake(AFPSMissionFind* Find);

	/** Wait here, or come along. */
	UFUNCTION(Server, Reliable)
	void ServerCallCompanion();

	/** The hand on the door, for the other players. */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastReach(FVector_NetQuantize Point);

	UFUNCTION(Client, Reliable)
	void ClientToast(const FString& Text);

	/** Once, as soon as this PC knows that this is its own player. */
	void SetUpOwnPlayer(AFPSCharacter& Operator, APlayerController& Player);
	void ReadKeys(AFPSCharacter& Operator, APlayerController& Player);
	void Heal(AFPSCharacter& Operator, float DeltaTime);
	void UpdateLight(AFPSCharacter& Operator);
	AFPSCharacter* GetOperator() const;

	UPROPERTY(Replicated)
	bool bUsing = false;

	UPROPERTY(Replicated)
	bool bLightOn = false;

	UPROPERTY(Transient)
	TObjectPtr<USpotLightComponent> Light;

	bool bSetUp = false;
	FString UsePrompt;
	FString ToastText;
	double ToastAt = -100.0;
	float HealDelay = 0.0f;
	float LastHealth = 0.0f;
};
