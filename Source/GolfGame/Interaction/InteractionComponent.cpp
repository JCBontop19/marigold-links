#include "Interaction/InteractionComponent.h"
#include "Interaction/Interactable.h"
#include "World/RideSubsystem.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/Controller.h"
#include "Engine/World.h"

UInteractionComponent::UInteractionComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

AActor* UInteractionComponent::FindInteractableInView(APawn* pawn) const
{
	AController* controller = pawn ? pawn->GetController() : nullptr;
	UWorld* world = GetWorld();
	if (!controller || !world)
	{
		return nullptr;
	}
	const URideSubsystem* ride = world->GetSubsystem<URideSubsystem>();
	if (ride && ride->IsRiding())
	{
		return nullptr;   // nothing is in reach from the seat, and E climbs off
	}

	FVector viewLocation;
	FRotator viewRotation;
	controller->GetPlayerViewPoint(viewLocation, viewRotation);

	// With the camera behind them, reach is still measured from the player.
	const FVector eyes = pawn->GetPawnViewLocation();
	viewLocation += viewRotation.Vector() * FMath::Max(0.0, FVector::DotProduct(eyes - viewLocation, viewRotation.Vector()));
	const FVector traceEnd = viewLocation + viewRotation.Vector() * interactRange;

	FCollisionQueryParams params(SCENE_QUERY_STAT(GolfInteract), false, pawn);
	FHitResult hit;
	if (!world->LineTraceSingleByChannel(hit, viewLocation, traceEnd, traceChannel, params))
	{
		return nullptr;
	}

	AActor* hitActor = hit.GetActor();
	if (hitActor && hitActor->GetClass()->ImplementsInterface(UInteractable::StaticClass()))
	{
		return hitActor;
	}
	return nullptr;
}

void UInteractionComponent::GateMowing(APawn* pawn)
{
	if (!isOrdered && pawn->GetController())
	{
		isOrdered = true;
		AddTickPrerequisiteActor(pawn->GetController());
		pawn->AddTickPrerequisiteComponent(this);
		TArray<AActor*> carried;
		pawn->GetAttachedActors(carried, true, true);
		for (AActor* actor : carried)
		{
			if (actor)
			{
				actor->AddTickPrerequisiteComponent(this);
			}
		}
	}
	if (!URideSubsystem::CanMow(pawn))
	{
		const FBoolProperty* property = FindFProperty<FBoolProperty>(pawn->GetClass(), TEXT("isMowing"));
		if (property && property->GetPropertyValue_InContainer(pawn))
		{
			property->SetPropertyValue_InContainer(pawn, false);
		}
	}
}

void UInteractionComponent::TickComponent(float deltaTime, ELevelTick tickType, FActorComponentTickFunction* thisTickFunction)
{
	Super::TickComponent(deltaTime, tickType, thisTickFunction);

	APawn* pawn = Cast<APawn>(GetOwner());
	if (!pawn || !pawn->IsLocallyControlled())
	{
		return;
	}

	GateMowing(pawn);

	AActor* target = FindInteractableInView(pawn);

	FText newPrompt;
	if (target)
	{
		newPrompt = IInteractable::Execute_GetInteractPrompt(target, pawn);
	}

	if (target != focusedActor.Get() || !newPrompt.EqualTo(currentPrompt))
	{
		focusedActor = target;
		currentPrompt = newPrompt;
		onFocusChanged.Broadcast(target, newPrompt);
	}
}

bool UInteractionComponent::TryInteract()
{
	APawn* pawn = Cast<APawn>(GetOwner());
	AActor* target = focusedActor.Get();
	if (!pawn)
	{
		return false;
	}
	if (!target)
	{
		// Nothing to use: E lets go of the mower, or climbs off.
		URideSubsystem* ride = GetWorld() ? GetWorld()->GetSubsystem<URideSubsystem>() : nullptr;
		return ride && ride->LetGo();
	}
	if (!IInteractable::Execute_CanInteract(target, pawn))
	{
		return false;
	}
	IInteractable::Execute_Interact(target, pawn);
	return true;
}
