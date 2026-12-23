#include "ReedGameMode.h"

#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "ReedBall.h"
#include "ReedBridge.h"
#include "ReedClearing.h"
#include "ReedCreature.h"
#include "ReedPlayer.h"

DEFINE_LOG_CATEGORY_STATIC(LogReedwake, Log, All);

AReedGameMode::AReedGameMode()
{
    DefaultPawnClass = AReedPlayer::StaticClass();
    Bridge = CreateDefaultSubobject<UReedBridge>(TEXT("WorldBridge"));
}

void AReedGameMode::InitGame(const FString& Map, const FString& Options, FString& Error)
{
    Super::InitGame(Map, Options, Error);
    GetWorld()->SpawnActor<AReedClearing>();
    for (int32 Index = 0; Index < 2; ++Index)
    {
        const double Side = Index == 0 ? -1. : 1.;
        Starts[Index] = GetWorld()->SpawnActor<APlayerStart>(
            FVector(Side * 132, Side * 120, 100), FRotator(0, Index * 180., 0));
    }
}

void AReedGameMode::StartPlay()
{
    Ball = GetWorld()->SpawnActor<AReedBall>(FVector(0, 0, 35), FRotator::ZeroRotator);
    for (int32 Index = 0; Index < 2; ++Index)
    {
        const double Side = Index == 0 ? -1. : 1.;
        Creatures[Index] = GetWorld()->SpawnActor<AReedCreature>(
            FVector(Side * 103, Side * 255, 0), FRotator::ZeroRotator);
        Creatures[Index]->Initialize(Index + 1);
    }
    Super::StartPlay();
    UE_LOG(LogReedwake, Display, TEXT("Reedwake started"));
}

FString AReedGameMode::InitNewPlayer(APlayerController* Player, const FUniqueNetIdRepl& Id,
    const FString& Options, const FString& Portal)
{
    for (auto& Seat : Seats)
    {
        if (Seat.IsValid()) continue;
        Seat = Player;
        const FString Error = Super::InitNewPlayer(Player, Id, Options, Portal);
        if (!Error.IsEmpty()) Seat.Reset();
        return Error;
    }
    return TEXT("Reedwake already has two players");
}

AActor* AReedGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
    return Starts[Seats[1].Get() == Player ? 1 : 0];
}

APawn* AReedGameMode::SpawnDefaultPawnAtTransform_Implementation(AController* Player, const FTransform& Transform)
{
    APawn* Pawn = Super::SpawnDefaultPawnAtTransform_Implementation(Player, Transform);
    if (AReedPlayer* Partner = Cast<AReedPlayer>(Pawn))
    {
        const int32 Slot = Seats[1].Get() == Player ? 2 : 1;
        Partner->AssignSlot(Slot);
        UE_LOG(LogReedwake, Display, TEXT("Joined p%d at %s"), Slot, *Pawn->GetActorLocation().ToString());
    }
    return Pawn;
}

void AReedGameMode::Logout(AController* Player)
{
    if (Ball) Ball->DropIfHeldBy(Player->GetPawn());
    for (auto& Seat : Seats)
    {
        if (Seat.Get() == Player) Seat.Reset();
    }
    Super::Logout(Player);
}

void AReedGameMode::OnPlay(int32 Slot, const FString& Action, AReedBall* PlayedBall)
{
    if (PlayedBall != Ball || Slot < 1 || Slot > 2 || !Creatures[Slot - 1]) return;
    const FString Response = Creatures[Slot - 1]->React(Action, Ball, Bridge->HasInspected());
    UE_LOG(LogReedwake, Display, TEXT("p%d %s -> %s"), Slot, *Action, *Response);
    Bridge->Observe(Slot, Action, Response);
}
