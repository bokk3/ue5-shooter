#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FPSMissionLines.generated.h"

/** Somebody says something: on the radio, or standing next to you. */
USTRUCT(BlueprintType)
struct FFPSMissionLine
{
	GENERATED_BODY()

	/** Said when this happens. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FName Event;

	/** So many seconds later; the lines of one event follow each other this way. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float Delay = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float Seconds = 4.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FText Speaker;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FText Text;
};

/**
 * Everything that is said in a mission. Nothing has to be sent: AFPSMissionGameState knows when each event happened, so every PC
 * knows which line is being said now.
 */
UCLASS()
class NOBLEFERMI_API AFPSMissionLines : public AActor
{
	GENERATED_BODY()

public:
	AFPSMissionLines();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	TArray<FFPSMissionLine> Lines;
};
