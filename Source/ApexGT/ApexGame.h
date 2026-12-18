#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/HUD.h"
#include "ApexGame.generated.h"

struct FApexSession;

UCLASS()
class AApexGameMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    AApexGameMode();
};

UCLASS()
class AApexController : public APlayerController
{
    GENERATED_BODY()
public:
    AApexController();
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void PlayerTick(float DeltaTime) override;
    virtual bool InputKey(const FInputKeyEventArgs& Params) override;
    TSharedPtr<FApexSession> Session;
};

UCLASS()
class AApexHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
};
