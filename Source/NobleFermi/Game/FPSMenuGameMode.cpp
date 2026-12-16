#include "Game/FPSMenuGameMode.h"
#include "Misc/App.h"
#include "Settings/FPSGraphicsOptions.h"
#include "UI/FPSSystemCheckWidget.h"
#include "EngineUtils.h"
#include "Game/FPSMenuPlayerController.h"
#include "Game/FPSMenuHangarStage.h"
#include "Character/FPSCharacterPreviewActor.h"
#include "UI/MainMenuWidget.h"
#include "Blueprint/UserWidget.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/CommandLine.h"
#include "TimerManager.h"
#include "Engine/Engine.h"
#include "UnrealClient.h"
#include "HAL/PlatformFileManager.h"
#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#include <windows.h>
#include "Windows/HideWindowsPlatformTypes.h"
#include "Framework/Application/SlateApplication.h"
#include "Misc/Paths.h"
#endif

#if PLATFORM_WINDOWS
static void ApplyTacticalWindowAndTaskbarIcon()
{
	if (!FSlateApplication::IsInitialized())
	{
		return;
	}

	TSharedPtr<SWindow> MainWindow = FSlateApplication::Get().GetActiveTopLevelWindow();
	if (!MainWindow.IsValid())
	{
		const TArray<TSharedRef<SWindow>>& Windows = FSlateApplication::Get().GetTopLevelWindows();
		if (Windows.Num() > 0)
		{
			MainWindow = Windows[0];
		}
	}

	if (MainWindow.IsValid() && MainWindow->GetNativeWindow().IsValid())
	{
		HWND Hwnd = (HWND)MainWindow->GetNativeWindow()->GetOSWindowHandle();
		if (Hwnd)
		{
			FString FullIcoPath = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("Build/Windows/Application.ico"));
			if (FPaths::FileExists(FullIcoPath))
			{
				HICON hIconBig = (HICON)LoadImageW(NULL, *FullIcoPath, IMAGE_ICON, 256, 256, LR_LOADFROMFILE);
				HICON hIconSmall = (HICON)LoadImageW(NULL, *FullIcoPath, IMAGE_ICON, 32, 32, LR_LOADFROMFILE);
				if (hIconBig)
				{
					SendMessageW(Hwnd, WM_SETICON, ICON_BIG, (LPARAM)hIconBig);
				}
				if (hIconSmall)
				{
					SendMessageW(Hwnd, WM_SETICON, ICON_SMALL, (LPARAM)hIconSmall);
				}
				UE_LOG(LogTemp, Warning, TEXT("[WINDOW_ICON] Successfully applied textless shield icon to window border and taskbar."));
			}
		}
	}
}
#endif

AFPSMenuGameMode::AFPSMenuGameMode()
{
	PlayerControllerClass = AFPSMenuPlayerController::StaticClass();
	DefaultPawnClass = nullptr;
	MainMenuWidgetClass = UMainMenuWidget::StaticClass();
	PreviewActorClass = AFPSCharacterPreviewActor::StaticClass();
	HangarStageClass = AFPSMenuHangarStage::StaticClass();
}
void AFPSMenuGameMode::BeginPlay()
{
	Super::BeginPlay();
#if PLATFORM_WINDOWS
	ApplyTacticalWindowAndTaskbarIcon();
	if (UWorld* World = GetWorld())
	{
		FTimerHandle IconTimerHandle;
		World->GetTimerManager().SetTimer(IconTimerHandle, []()
		{
			ApplyTacticalWindowAndTaskbarIcon();
		}, 0.25f, false);
	}
#endif
	UKismetSystemLibrary::ExecuteConsoleCommand(GetWorld(), TEXT("DisableAllScreenMessages"));
	// What can this graphics card do? The first time, pick the preset that suits it.
	const bool bShowSystemCheck = UFPSGraphicsOptions::CheckSystem(GetWorld()) && !FApp::IsUnattended();
	// Enforce baseline iGPU optimization on fresh startup if no user config exists yet
	if (GConfig && GetWorld())
	{
		int32 SavedLumenMethod = 0;
		if (!GConfig->GetInt(TEXT("SystemSettings"), TEXT("r.DynamicGlobalIlluminationMethod"), SavedLumenMethod, GEngineIni))
		{
			UKismetSystemLibrary::ExecuteConsoleCommand(GetWorld(), TEXT("r.DynamicGlobalIlluminationMethod 0"));
			UKismetSystemLibrary::ExecuteConsoleCommand(GetWorld(), TEXT("r.Shadow.Virtual.Enable 0"));
			UKismetSystemLibrary::ExecuteConsoleCommand(GetWorld(), TEXT("r.Shadow.CSM.MaxCascades 2"));
			UKismetSystemLibrary::ExecuteConsoleCommand(GetWorld(), TEXT("r.VolumetricFog 0"));
			UKismetSystemLibrary::ExecuteConsoleCommand(GetWorld(), TEXT("r.VolumetricCloud 0"));
			UKismetSystemLibrary::ExecuteConsoleCommand(GetWorld(), TEXT("r.SkyLight.RealTimeReflectionCapture 0"));
			UKismetSystemLibrary::ExecuteConsoleCommand(GetWorld(), TEXT("r.DepthOfFieldQuality 0"));
			UKismetSystemLibrary::ExecuteConsoleCommand(GetWorld(), TEXT("r.ScreenPercentage 70"));
			UKismetSystemLibrary::ExecuteConsoleCommand(GetWorld(), TEXT("t.MaxFPS 60"));
		}
	}
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	// 1. Spawn 3D Rotating Character Preview Actor (Human Male 180cm, ADS stance, turntable, studio lights)
	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	UClass* ClassToSpawn = PreviewActorClass ? PreviewActorClass.Get() : AFPSCharacterPreviewActor::StaticClass();
	ActivePreviewActor = World->SpawnActor<AFPSCharacterPreviewActor>(
		ClassToSpawn,
		FVector::ZeroVector,
		FRotator::ZeroRotator,
		SpawnParams
	);
	UE_LOG(LogTemp, Warning, TEXT("[GAMEMODE] Spawned ActivePreviewActor: %s"), ActivePreviewActor ? *ActivePreviewActor->GetName() : TEXT("FAILED"));
	// 1.5. Spawn 3D Industrial Hangar Diorama & Rain-Glass Optics Stage around the Operator Turntable
	UClass* HangarToSpawn = HangarStageClass ? HangarStageClass.Get() : AFPSMenuHangarStage::StaticClass();
	ActiveHangarStage = World->SpawnActor<AFPSMenuHangarStage>(
		HangarToSpawn,
		FVector::ZeroVector,
		FRotator::ZeroRotator,
		SpawnParams
	);
	UE_LOG(LogTemp, Warning, TEXT("[GAMEMODE] Spawned ActiveHangarStage: %s"), ActiveHangarStage ? *ActiveHangarStage->GetName() : TEXT("FAILED"));
	// Diagnostic dump of all world actors
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		UE_LOG(LogTemp, Warning, TEXT("[ACTOR_LIST] %s (%s) at %s"), *It->GetName(), *It->GetClass()->GetName(), *It->GetActorLocation().ToString());
	}

	if (ActiveHangarStage && ActivePreviewActor)
	{
		ActiveHangarStage->ConfigurePreviewActorAndCamera(ActivePreviewActor);
	}
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (PC)
	{
		// 2. Set camera view target to the preview actor's studio camera
		if (ActivePreviewActor)
		{
			PC->SetViewTarget(ActivePreviewActor);
		}
		// 3. Create and mount Main Menu Slate UI
		if (MainMenuWidgetClass)
		{
			ActiveMenuWidget = CreateWidget<UMainMenuWidget>(PC, MainMenuWidgetClass);
			if (ActiveMenuWidget)
			{
				if (ActivePreviewActor)
				{
					ActiveMenuWidget->SetPreviewActor(ActivePreviewActor);
				}
				ActiveMenuWidget->AddToViewport(0);
				if (bShowSystemCheck || FParse::Param(FCommandLine::Get(), TEXT("NFSystemCheck")))
				{
					UFPSSystemCheckWidget::Show(GetWorld());
				}
			}
		}
	}

	// Auto screenshot verification if -TakeMenuShot is passed on command line
	if (FParse::Param(FCommandLine::Get(), TEXT("TakeMenuShot")))
	{
		float MenuShotDelay = GIsEditor ? 7.0f : 130.0f;
		FParse::Value(FCommandLine::Get(), TEXT("MenuShotDelay="), MenuShotDelay);

		FString ShotName = TEXT("menu_real_actual.png");
		FParse::Value(FCommandLine::Get(), TEXT("ShotName="), ShotName);

		FString MenuSectionStr;
		if (FParse::Value(FCommandLine::Get(), TEXT("MenuSection="), MenuSectionStr))
		{
			FTimerHandle SectionTimerHandle;
			GetWorldTimerManager().SetTimer(SectionTimerHandle, FTimerDelegate::CreateWeakLambda(this, [this, MenuSectionStr]()
			{
				if (ActiveMenuWidget)
				{
					if (MenuSectionStr.Equals(TEXT("Gunsmith"), ESearchCase::IgnoreCase) || MenuSectionStr.Equals(TEXT("Arsenal"), ESearchCase::IgnoreCase) || MenuSectionStr.Equals(TEXT("Loadout"), ESearchCase::IgnoreCase))
					{
						ActiveMenuWidget->NavigateToSection(EFPSMenuSection::Loadout);
					}
					else if (MenuSectionStr.Equals(TEXT("Customization"), ESearchCase::IgnoreCase) || MenuSectionStr.Equals(TEXT("Operator"), ESearchCase::IgnoreCase))
					{
						ActiveMenuWidget->NavigateToSection(EFPSMenuSection::Customization);
					}
					else if (MenuSectionStr.Equals(TEXT("Campaign"), ESearchCase::IgnoreCase))
					{
						int32 Mission = 1;
						FParse::Value(FCommandLine::Get(), TEXT("MenuMission="), Mission);
						ActiveMenuWidget->ShowMission(Mission);
					}
					else if (MenuSectionStr.Equals(TEXT("Settings"), ESearchCase::IgnoreCase))
					{
						ActiveMenuWidget->NavigateToSection(EFPSMenuSection::Settings);
					}
					else if (MenuSectionStr.Equals(TEXT("DailyRewards"), ESearchCase::IgnoreCase) || MenuSectionStr.Equals(TEXT("ArmoryVault"), ESearchCase::IgnoreCase))
					{
						ActiveMenuWidget->NavigateToSection(EFPSMenuSection::DailyRewards);
					}
				}
			}), 0.5f, false);
		}

		int32 PreviewStanceVal = -1;
		if (FParse::Value(FCommandLine::Get(), TEXT("PreviewStance="), PreviewStanceVal))
		{
			FTimerHandle StanceTimerHandle;
			GetWorldTimerManager().SetTimer(StanceTimerHandle, FTimerDelegate::CreateWeakLambda(this, [this, PreviewStanceVal]()
			{
				if (ActivePreviewActor)
				{
					ActivePreviewActor->SetPreviewStance(PreviewStanceVal);
				}
			}), 0.8f, false);
		}

		FTimerHandle PreShotSparkHandle;
		GetWorldTimerManager().SetTimer(PreShotSparkHandle, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			if (ActiveMenuWidget)
			{
				ActiveMenuWidget->TriggerSparkBurst(FVector2D(280.0f, 440.0f), 28, FLinearColor(0.0f, 1.0f, 1.0f, 1.0f), 220.0f, 480.0f, 15.0f, 65.0f);
				ActiveMenuWidget->TriggerSparkBurst(FVector2D(220.0f, 800.0f), 38, FLinearColor(1.0f, 0.85f, 0.15f, 1.0f), 240.0f, 520.0f, 270.0f, 80.0f);
			}
		}), FMath::Max(0.5f, MenuShotDelay - 0.2f), false);

		FTimerHandle ScreenshotTimerHandle;
		GetWorldTimerManager().SetTimer(ScreenshotTimerHandle, FTimerDelegate::CreateWeakLambda(this, [this, ShotName]()
		{
			const FString ScreenshotDir = FPaths::Combine(FPaths::ProjectDir(), TEXT("Docs"), TEXT("Screenshots"));
			IPlatformFile& PlatformFile = FPlatformFileManager::Get().GetPlatformFile();
			PlatformFile.CreateDirectoryTree(*ScreenshotDir);

			// Diagnostic dump right before screenshot
			if (ActivePreviewActor)
			{
				UStaticMeshComponent* Op = ActivePreviewActor->OperatorMesh;
				FBoxSphereBounds B = Op ? Op->CalcBounds(Op->GetComponentTransform()) : FBoxSphereBounds();
				UE_LOG(LogTemp, Warning, TEXT("[SCREENSHOT_DIAG] ActivePreviewActor=%s, OperatorMesh valid=%d, Asset=%s, Vis=%d, Hidden=%d, Radius=%.1f, Loc=%s"),
					*ActivePreviewActor->GetName(),
					Op != nullptr,
					(Op && Op->GetStaticMesh()) ? *Op->GetStaticMesh()->GetName() : TEXT("NONE"),
					Op ? Op->IsVisible() : 0,
					Op ? Op->bHiddenInGame : 0,
					B.SphereRadius,
					Op ? *Op->GetComponentLocation().ToString() : TEXT("NONE"));

				UStaticMeshComponent* Ped = ActivePreviewActor->PedestalMesh;
				UE_LOG(LogTemp, Warning, TEXT("[SCREENSHOT_DIAG] PedestalMesh valid=%d, Asset=%s, Vis=%d, Hidden=%d"),
					Ped != nullptr,
					(Ped && Ped->GetStaticMesh()) ? *Ped->GetStaticMesh()->GetName() : TEXT("NONE"),
					Ped ? Ped->IsVisible() : 0,
					Ped ? Ped->bHiddenInGame : 0);
			}
			if (ActiveHangarStage)
			{
				UStaticMeshComponent* Floor = ActiveHangarStage->WetFloorPlane;
				UE_LOG(LogTemp, Warning, TEXT("[SCREENSHOT_DIAG] WetFloorPlane valid=%d, Asset=%s, Vis=%d, Loc=%s"),
					Floor != nullptr,
					(Floor && Floor->GetStaticMesh()) ? *Floor->GetStaticMesh()->GetName() : TEXT("NONE"),
					Floor ? Floor->IsVisible() : 0,
					Floor ? *Floor->GetComponentLocation().ToString() : TEXT("NONE"));
			}
			if (APlayerController* PCLocal = UGameplayStatics::GetPlayerController(this, 0))
			{
				UE_LOG(LogTemp, Warning, TEXT("[SCREENSHOT_DIAG] ViewTarget=%s, CameraMgr=%s, CamLoc=%s, CamRot=%s, CamFOV=%.1f"),
					PCLocal->GetViewTarget() ? *PCLocal->GetViewTarget()->GetName() : TEXT("NONE"),
					PCLocal->PlayerCameraManager ? *PCLocal->PlayerCameraManager->GetName() : TEXT("NONE"),
					PCLocal->PlayerCameraManager ? *PCLocal->PlayerCameraManager->GetCameraLocation().ToString() : TEXT("NONE"),
					PCLocal->PlayerCameraManager ? *PCLocal->PlayerCameraManager->GetCameraRotation().ToString() : TEXT("NONE"),
					PCLocal->PlayerCameraManager ? PCLocal->PlayerCameraManager->GetFOVAngle() : 0.0f);
			}

			const FString ScreenshotFile = FPaths::Combine(ScreenshotDir, ShotName);
			FScreenshotRequest::RequestScreenshot(ScreenshotFile, true, false);
			UE_LOG(LogTemp, Warning, TEXT("[SCREENSHOT] Real in-engine screenshot queued to: %s"), *ScreenshotFile);

			FScreenshotRequest::OnScreenshotRequestProcessed().AddLambda([]()
			{
				UE_LOG(LogTemp, Warning, TEXT("[SCREENSHOT] Real in-engine screenshot successfully written to disk! Clean exit in 1s."));
				FGenericPlatformMisc::RequestExit(false);
			});

			FTimerHandle ExitTimerHandle;
			GetWorldTimerManager().SetTimer(ExitTimerHandle, FTimerDelegate::CreateWeakLambda(this, []()
			{
				UE_LOG(LogTemp, Warning, TEXT("[SCREENSHOT] Safety timeout reached, requesting exit..."));
				FGenericPlatformMisc::RequestExit(false);
			}), 6.0f, false);
		}), MenuShotDelay, false);
	}
}
