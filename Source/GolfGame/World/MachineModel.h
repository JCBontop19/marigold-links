// MachineModel.h
// Puts a mower or cart together from its meshes: body, wheels, reels, steering wheel, and the player's
// hands. Used by the one being driven (UMowerModelComponent) and the ones parked (AParkedMachine).
// Meshes are in /Game/Models/Mower. x is forward, and the driver's eyes are at x -110, z 160.

#pragma once

#include "CoreMinimal.h"
#include "Data/GolfTypes.h"

class AActor;
class USceneComponent;
class UStaticMeshComponent;

enum class EMachinePart : uint8
{
	Body,
	Wheel,        // rolls
	Reel,         // turns with the engine
	Steer,        // the steering wheel
	SteerHands,   // on the steering wheel, only while driving
	Hands,        // on a push handle, only while pushing
	Trailer,      // behind the golf cart, once bought
	Load          // what is in the back of the work cart
};

struct FMachinePart
{
	TWeakObjectPtr<UStaticMeshComponent> mesh;
	TWeakObjectPtr<class USpotLightComponent> lamp;   // headlights, on the body
	EMachinePart kind = EMachinePart::Body;
	float radius = 0.0f;      // cm, wheels only: how far it rolls per turn
	float steers = 0.0f;      // wheels only: 1 = turns with the steering, -1 = against it, 0 = fixed
	float angle = 0.0f;
};

namespace MachineModel
{
	// Adds the parts under parent. Returns false (and adds nothing) if the body mesh is missing.
	bool Build(AActor& owner, USceneComponent& parent, EGolfMachine machine, bool isInUse, TArray<FMachinePart>& outParts);
	void Clear(TArray<FMachinePart>& parts);

	// Recolors the body. paint is an index into UMachineSystem's list, 0 puts the original back.
	void Paint(const TArray<FMachinePart>& parts, EGolfMachine machine, int32 paint, int32 pattern = 0);

	// Recolors every slot of a mesh that uses the material MI_<name>. hasPaint off puts the original back.
	void PaintMesh(UStaticMeshComponent& component, const FString& materialName, bool hasPaint, const FLinearColor& color);

	// The box around a parked machine, relative to its origin.
	void GetBounds(EGolfMachine machine, FVector& outCenter, FVector& outExtent);

	// Finds the ground under a machine: returns its height at location and how the machine tips on it.
	float StandOnGround(const UWorld& world, EGolfMachine machine, const FVector& location, float yaw, const TArray<const AActor*>& ignored, float& outPitch, float& outRoll);
}
