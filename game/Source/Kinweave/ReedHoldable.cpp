#include "ReedHoldable.h"

#include "GameFramework/Pawn.h"

APawn* AReedHoldable::GetHolder() const
{
    return Cast<APawn>(GetAttachParentActor());
}

void AReedHoldable::DropIfHeldBy(APawn* Pawn)
{
    if (HasAuthority() && IsValid(Pawn) && GetHolder() == Pawn) Drop(Pawn);
}

void AReedHoldable::DropAllHeldBy(APawn* Pawn)
{
    if (!Pawn) return;
    TArray<AActor*> Attached;
    Pawn->GetAttachedActors(Attached);
    for (AActor* Actor : Attached)
    {
        if (AReedHoldable* Item = Cast<AReedHoldable>(Actor)) Item->DropIfHeldBy(Pawn);
    }
}

AReedHoldable* AReedHoldable::FindHeld(const APawn* Pawn, const UClass* Kind)
{
    if (!Pawn) return nullptr;
    TArray<AActor*> Attached;
    Pawn->GetAttachedActors(Attached);
    for (AActor* Actor : Attached)
    {
        if (Actor->IsA(Kind)) return Cast<AReedHoldable>(Actor);
    }
    return nullptr;
}
