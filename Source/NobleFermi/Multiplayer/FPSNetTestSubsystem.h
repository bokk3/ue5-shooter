#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Containers/Ticker.h"
#include "FPSNetTestSubsystem.generated.h"

class AFPSCharacter;

/**
 * Scripted two-player test: a listen server and a client on this machine shoot at each other, and each side logs
 * and screenshots what it sees. Start the two processes with
 *
 *   UnrealEditor.exe NobleFermi.uproject /Game/NobleFermi/Maps/L_Range?listen?Theater=Range?Bots=0 -game -NFNetTest=Host
 *   UnrealEditor.exe NobleFermi.uproject 127.0.0.1 -game -NFNetTest=Client
 *
 * (Scripts/run_net_test.ps1 does both). Once the host sees both players it puts them 14 m apart, facing each other,
 * then runs the same clock (game seconds) on both sides:
 *   T+3.4  the host fires 3 aimed shots at the client (server-side shot)
 *   T+7.4  the client fires 3 aimed shots at the host (client-predicted shot, re-traced by the server)
 *   T+11.4 the host fires every 0.5 s until T+17 while the client is alive
 *   T+22   both report: health, kills and deaths as each side sees them, and whether the client respawned
 *   T+25   both exit
 * The host starts once the client controls its character, plus 20 s for the client's first-frame hitches. Each shot
 * logs what an unspread trace along the aim hits, so a miss shows whether it was aim, collision or damage.
 * Every line starts with "[NetTest] <Role>". Screenshots go to Saved/Screenshots/NetTest/<role>_<step>.png.
 * The client starts its clock when it sees both pawns at the test positions, so the two clocks agree to within the
 * replication delay.
 */
UCLASS()
class NOBLEFERMI_API UFPSNetTestSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

private:
	enum class ERole : uint8 { None, Host, Client };
	enum class EPhase : uint8 { WaitForPlayers, Running, Done };

	bool Tick(float DeltaTime);

	UWorld* GetGameWorld() const;
	AFPSCharacter* GetLocalCharacter() const;
	AFPSCharacter* GetRemoteCharacter() const;

	/** Aims the local player's camera at the remote character's chest (and ADS), from this side's view of it. */
	void AimAtRemote();
	/** Logs what an unspread shot along the current aim would hit, then fires one shot. */
	void FireOnce(const FString& Label);
	void LogCollision(const AFPSCharacter* Character) const;
	void Fail(const FString& Why);
	void Screenshot(const FString& Step) const;
	void Report(const TCHAR* When) const;
	const TCHAR* RoleName() const { return Role == ERole::Host ? TEXT("Host") : TEXT("Client"); }

	ERole Role = ERole::None;
	EPhase Phase = EPhase::WaitForPlayers;
	FTSTicker::FDelegateHandle TickHandle;
	double StartWallTime = 0.0;
	double OwnCharacterTime = 0.0;
	double ClientReadyTime = 0.0;
	/** Game time (not wall time) when the duel clock started. */
	double ClockStart = 0.0;
	int32 NextStep = 0;
	TArray<float> ShotTimes;
	int32 NextShot = 0;
	FVector HostSpot = FVector::ZeroVector;
	FVector ClientSpot = FVector::ZeroVector;
	FString ShotDir;
};
