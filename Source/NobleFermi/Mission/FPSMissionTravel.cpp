#include "Mission/FPSMissionTravel.h"
#include "Mission/FPSMissionGameState.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "HAL/PlatformProcess.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "RHIGlobals.h"

namespace
{
	const TCHAR* MissionMap = TEXT("/Game/NobleFermi/Maps/L_Mission_MareEscura");
	const TCHAR* MissionMode = TEXT("game=/Script/NobleFermi.FPSMissionGameMode");
	const TCHAR* MenuMap = TEXT("/Game/Maps/MenuMap");
	const TCHAR* MenuMode = TEXT("game=/Script/NobleFermi.FPSMenuGameMode");

	/**
	 * Opens the map in a new game process and closes this one.
	 * The Intel driver (HD 520, 30.0.100.9865) hangs within seconds when the mission is drawn by a process that has already
	 * drawn the menu: "igfx stopped responding", a frozen picture, 5 out of 5 times. A process that starts in the mission is fine.
	 */
	bool OpenInNewProcess(const TCHAR* Map, const TCHAR* Mode)
	{
#if PLATFORM_WINDOWS
		if (GIsEditor || !GRHIAdapterName.Contains(TEXT("Intel")) || FParse::Param(FCommandLine::Get(), TEXT("NFSameProcess")))
		{
			return false;
		}
		FVector2D Size(1280.0f, 720.0f);
		if (GEngine && GEngine->GameViewport)
		{
			GEngine->GameViewport->GetViewportSize(Size);
		}
		FString Args;
#if WITH_EDITOR
		Args = FString::Printf(TEXT("\"%s\" "), *FPaths::ConvertRelativePathToFull(FPaths::GetProjectFilePath()));
#endif
		Args += FString::Printf(TEXT("%s?%s -game -windowed -ResX=%d -ResY=%d -NoTachyon"), Map, Mode, FMath::RoundToInt(Size.X), FMath::RoundToInt(Size.Y));
		// Keep the renderer and the test switches.
		const TCHAR* Stream = FCommandLine::Get();
		FString Token;
		while (FParse::Token(Stream, Token, false))
		{
			if (Token == TEXT("-d3d11") || Token == TEXT("-d3d12") || Token == TEXT("-unattended") || Token == TEXT("-nosplash")
				|| (Token.StartsWith(TEXT("-NF")) && Token != TEXT("-NFMenuMission") && !Token.StartsWith(TEXT("-NFMissionZone"))))
			{
				Args += TEXT(" ") + Token;
			}
		}
		FProcHandle Process = FPlatformProcess::CreateProc(FPlatformProcess::ExecutablePath(), *Args, true, false, false, nullptr, 0, nullptr, nullptr);
		UE_LOG(LogTemp, Log, TEXT("[Mission] new game process %s: %s"), Process.IsValid() ? TEXT("started") : TEXT("FAILED"), *Args);
		if (!Process.IsValid())
		{
			return false;
		}
		FPlatformProcess::CloseProc(Process);
		FPlatformMisc::RequestExit(false);
		return true;
#else
		return false;
#endif
	}
}

void FPSMissionTravel::OpenMission(const UObject* Context, const FString& Map, bool bContinue)
{
	const FString Mode = bContinue ? FString::Printf(TEXT("%s?%s"), MissionMode, ContinueOption) : FString(MissionMode);
	if (!OpenInNewProcess(*Map, *Mode))
	{
		UGameplayStatics::OpenLevel(Context, FName(*Map), true, Mode);
	}
}

void FPSMissionTravel::Restart(const UObject* Context)
{
	const UWorld* World = Context ? Context->GetWorld() : nullptr;
	const FString Map = World ? UWorld::RemovePIEPrefix(World->GetOutermost()->GetName()) : FString(MissionMap);
	if (!OpenInNewProcess(*Map, MissionMode))
	{
		UGameplayStatics::OpenLevel(Context, FName(*Map), true, MissionMode);
	}
}

void FPSMissionTravel::OpenMenu(const UObject* Context)
{
	if (!OpenInNewProcess(MenuMap, MenuMode))
	{
		UGameplayStatics::OpenLevel(Context, FName(MenuMap));
	}
}

bool FPSMissionTravel::IsInMission(const UObject* Context)
{
	return AFPSMissionGameState::Get(Context) != nullptr;
}
