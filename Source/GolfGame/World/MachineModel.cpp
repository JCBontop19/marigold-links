// MachineModel.cpp

#include "World/MachineModel.h"
#include "Systems/PeopleSystem.h"
#include "Systems/MachineSystem.h"
#include "CollisionQueryParams.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/HitResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	const TCHAR* bodyNames[UMachineSystem::machineCount] =
	{
		TEXT("SM_Mower0"), TEXT("SM_Mower1"), TEXT("SM_Mower2"), TEXT("SM_Mower3"), TEXT("SM_GolfCart"), TEXT("SM_WorkCart"), TEXT("SM_SnackCart"), TEXT("SM_RangeCart")
	};

	// Where each loose part sits (cm, x forward), from the model files.
	struct FPartSpec
	{
		EGolfMachine machine;
		const TCHAR* mesh;
		EMachinePart kind;
		FVector offset;
		float radius;
		float steers;
	};

	const FPartSpec partSpecs[] =
	{
		{ EGolfMachine::PushMower, TEXT("SM_Mower0_Wheel"), EMachinePart::Wheel, FVector(0.0, -27.5, 13.0), 13.0f, 0.0f },
		{ EGolfMachine::PushMower, TEXT("SM_Mower0_Wheel"), EMachinePart::Wheel, FVector(0.0, 27.5, 13.0), 13.0f, 0.0f },
		{ EGolfMachine::PushMower, TEXT("SM_Mower0_Reel"), EMachinePart::Reel, FVector(0.0, 0.0, 13.0), 0.0f, 0.0f },
		{ EGolfMachine::PushMower, TEXT("SM_Hands_Bar"), EMachinePart::Hands, FVector(-87.0, 0.0, 96.0), 0.0f, 0.0f },

		{ EGolfMachine::WalkBehind, TEXT("SM_Mower1_Wheel"), EMachinePart::Wheel, FVector(21.0, -30.0, 9.0), 9.0f, 0.0f },
		{ EGolfMachine::WalkBehind, TEXT("SM_Mower1_Wheel"), EMachinePart::Wheel, FVector(21.0, 30.0, 9.0), 9.0f, 0.0f },
		{ EGolfMachine::WalkBehind, TEXT("SM_Mower1_WheelB"), EMachinePart::Wheel, FVector(-22.0, -30.5, 12.5), 12.5f, 0.0f },
		{ EGolfMachine::WalkBehind, TEXT("SM_Mower1_WheelB"), EMachinePart::Wheel, FVector(-22.0, 30.5, 12.5), 12.5f, 0.0f },
		{ EGolfMachine::WalkBehind, TEXT("SM_Hands_Bar"), EMachinePart::Hands, FVector(-86.0, 0.0, 97.0), 0.0f, 0.0f },

		// The mowers you ride steer with the back wheels, like real ones.
		{ EGolfMachine::RidingMower, TEXT("SM_Mower2_Wheel"), EMachinePart::Wheel, FVector(24.0, -115.0, 10.0), 10.0f, 1.0f },
		{ EGolfMachine::RidingMower, TEXT("SM_Mower2_Wheel"), EMachinePart::Wheel, FVector(24.0, 115.0, 10.0), 10.0f, 1.0f },
		{ EGolfMachine::RidingMower, TEXT("SM_Mower2_WheelB"), EMachinePart::Wheel, FVector(-62.0, -50.0, 30.0), 30.0f, 0.0f },
		{ EGolfMachine::RidingMower, TEXT("SM_Mower2_WheelB"), EMachinePart::Wheel, FVector(-62.0, 50.0, 30.0), 30.0f, 0.0f },
		{ EGolfMachine::RidingMower, TEXT("SM_Mower2_WheelR"), EMachinePart::Wheel, FVector(-166.0, -42.0, 19.0), 19.0f, -1.0f },
		{ EGolfMachine::RidingMower, TEXT("SM_Mower2_WheelR"), EMachinePart::Wheel, FVector(-166.0, 42.0, 19.0), 19.0f, -1.0f },
		{ EGolfMachine::RidingMower, TEXT("SM_Steer"), EMachinePart::Steer, FVector(-70.0, 0.0, 102.0), 0.0f, 0.0f },
		{ EGolfMachine::RidingMower, TEXT("SM_Hands_Steer"), EMachinePart::SteerHands, FVector(-70.0, 0.0, 102.0), 0.0f, 0.0f },

		{ EGolfMachine::ProMower, TEXT("SM_Mower3_Wheel"), EMachinePart::Wheel, FVector(-58.0, -66.0, 34.0), 34.0f, 0.0f },
		{ EGolfMachine::ProMower, TEXT("SM_Mower3_Wheel"), EMachinePart::Wheel, FVector(-58.0, 66.0, 34.0), 34.0f, 0.0f },
		{ EGolfMachine::ProMower, TEXT("SM_Mower3_WheelB"), EMachinePart::Wheel, FVector(-172.0, -58.0, 26.0), 26.0f, -1.0f },
		{ EGolfMachine::ProMower, TEXT("SM_Mower3_WheelB"), EMachinePart::Wheel, FVector(-172.0, 58.0, 26.0), 26.0f, -1.0f },
		{ EGolfMachine::ProMower, TEXT("SM_Mower3_Reel"), EMachinePart::Reel, FVector(10.0, -100.0, 15.0), 0.0f, 0.0f },
		{ EGolfMachine::ProMower, TEXT("SM_Mower3_Reel"), EMachinePart::Reel, FVector(10.0, 0.0, 15.0), 0.0f, 0.0f },
		{ EGolfMachine::ProMower, TEXT("SM_Mower3_Reel"), EMachinePart::Reel, FVector(10.0, 100.0, 15.0), 0.0f, 0.0f },
		{ EGolfMachine::ProMower, TEXT("SM_Mower3_Reel"), EMachinePart::Reel, FVector(-116.0, -52.0, 15.0), 0.0f, 0.0f },
		{ EGolfMachine::ProMower, TEXT("SM_Mower3_Reel"), EMachinePart::Reel, FVector(-116.0, 52.0, 15.0), 0.0f, 0.0f },
		{ EGolfMachine::ProMower, TEXT("SM_Steer"), EMachinePart::Steer, FVector(-70.0, 0.0, 105.0), 0.0f, 0.0f },
		{ EGolfMachine::ProMower, TEXT("SM_Hands_Steer"), EMachinePart::SteerHands, FVector(-70.0, 0.0, 105.0), 0.0f, 0.0f },

		// Carts: the driver sits on the left, so the body is centred 33 cm to the right.
		{ EGolfMachine::GolfCart, TEXT("SM_Cart_Wheel"), EMachinePart::Wheel, FVector(4.0, -24.0, 23.0), 23.0f, 1.0f },
		{ EGolfMachine::GolfCart, TEXT("SM_Cart_Wheel"), EMachinePart::Wheel, FVector(4.0, 90.0, 23.0), 23.0f, 1.0f },
		{ EGolfMachine::GolfCart, TEXT("SM_Cart_Wheel"), EMachinePart::Wheel, FVector(-164.0, -24.0, 23.0), 23.0f, 0.0f },
		{ EGolfMachine::GolfCart, TEXT("SM_Cart_Wheel"), EMachinePart::Wheel, FVector(-164.0, 90.0, 23.0), 23.0f, 0.0f },
		{ EGolfMachine::GolfCart, TEXT("SM_Steer"), EMachinePart::Steer, FVector(-61.0, 0.0, 119.0), 0.0f, 0.0f },
		{ EGolfMachine::GolfCart, TEXT("SM_Hands_Steer"), EMachinePart::SteerHands, FVector(-61.0, 0.0, 119.0), 0.0f, 0.0f },

		{ EGolfMachine::WorkCart, TEXT("SM_Cart_Wheel"), EMachinePart::Wheel, FVector(4.0, -24.0, 23.0), 23.0f, 1.0f },
		{ EGolfMachine::WorkCart, TEXT("SM_Cart_Wheel"), EMachinePart::Wheel, FVector(4.0, 90.0, 23.0), 23.0f, 1.0f },
		{ EGolfMachine::WorkCart, TEXT("SM_Cart_Wheel"), EMachinePart::Wheel, FVector(-216.0, -24.0, 23.0), 23.0f, 0.0f },
		{ EGolfMachine::WorkCart, TEXT("SM_Cart_Wheel"), EMachinePart::Wheel, FVector(-216.0, 90.0, 23.0), 23.0f, 0.0f },
		{ EGolfMachine::WorkCart, TEXT("SM_Steer"), EMachinePart::Steer, FVector(-61.0, 0.0, 119.0), 0.0f, 0.0f },
		{ EGolfMachine::WorkCart, TEXT("SM_Hands_Steer"), EMachinePart::SteerHands, FVector(-61.0, 0.0, 119.0), 0.0f, 0.0f },
		{ EGolfMachine::SnackCart, TEXT("SM_Cart_Wheel"), EMachinePart::Wheel, FVector(4.0, -24.0, 23.0), 23.0f, 1.0f },
		{ EGolfMachine::SnackCart, TEXT("SM_Cart_Wheel"), EMachinePart::Wheel, FVector(4.0, 90.0, 23.0), 23.0f, 1.0f },
		{ EGolfMachine::SnackCart, TEXT("SM_Cart_Wheel"), EMachinePart::Wheel, FVector(-230.0, -24.0, 23.0), 23.0f, 0.0f },
		{ EGolfMachine::SnackCart, TEXT("SM_Cart_Wheel"), EMachinePart::Wheel, FVector(-230.0, 90.0, 23.0), 23.0f, 0.0f },
		{ EGolfMachine::SnackCart, TEXT("SM_Steer"), EMachinePart::Steer, FVector(-61.0, 0.0, 119.0), 0.0f, 0.0f },
		{ EGolfMachine::SnackCart, TEXT("SM_Hands_Steer"), EMachinePart::SteerHands, FVector(-61.0, 0.0, 119.0), 0.0f, 0.0f },
		{ EGolfMachine::RangeCart, TEXT("SM_Cart_Wheel"), EMachinePart::Wheel, FVector(8.0, -30.0, 23.0), 23.0f, 1.0f },
		{ EGolfMachine::RangeCart, TEXT("SM_Cart_Wheel"), EMachinePart::Wheel, FVector(8.0, 82.0, 23.0), 23.0f, 1.0f },
		{ EGolfMachine::RangeCart, TEXT("SM_Cart_Wheel"), EMachinePart::Wheel, FVector(-158.0, -30.0, 23.0), 23.0f, 0.0f },
		{ EGolfMachine::RangeCart, TEXT("SM_Cart_Wheel"), EMachinePart::Wheel, FVector(-158.0, 82.0, 23.0), 23.0f, 0.0f },
		{ EGolfMachine::RangeCart, TEXT("SM_Steer"), EMachinePart::Steer, FVector(-61.0, 0.0, 119.0), 0.0f, 0.0f },
		{ EGolfMachine::RangeCart, TEXT("SM_Hands_Steer"), EMachinePart::SteerHands, FVector(-61.0, 0.0, 119.0), 0.0f, 0.0f },
		{ EGolfMachine::GolfCart, TEXT("SM_CartTrailer"), EMachinePart::Trailer, FVector::ZeroVector, 0.0f, 0.0f },
		{ EGolfMachine::WorkCart, TEXT("SM_WorkCart_Load"), EMachinePart::Load, FVector::ZeroVector, 0.0f, 0.0f },
	};

	UStaticMeshComponent* AddMesh(AActor& owner, USceneComponent& parent, const TCHAR* meshName, const FVector& offset)
	{
		UStaticMesh* mesh = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Models/Mower/%s.%s"), meshName, meshName), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!mesh)
		{
			return nullptr;
		}
		UStaticMeshComponent* part = NewObject<UStaticMeshComponent>(&owner);
		part->SetStaticMesh(mesh);
		part->SetMobility(EComponentMobility::Movable);
		part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		part->SetCanEverAffectNavigation(false);
		part->SetupAttachment(&parent);
		part->SetRelativeLocation(offset);
		part->RegisterComponent();
		return part;
	}
}

bool MachineModel::Build(AActor& owner, USceneComponent& parent, EGolfMachine machine, bool isInUse, TArray<FMachinePart>& outParts)
{
	if (machine >= EGolfMachine::None)
	{
		return false;
	}
	UStaticMeshComponent* body = AddMesh(owner, parent, bodyNames[static_cast<int32>(machine)], FVector::ZeroVector);
	if (!body)
	{
		return false;
	}
	FMachinePart& bodyPart = outParts.AddDefaulted_GetRef();
	bodyPart.mesh = body;

	const UGameInstance* gameInstance = owner.GetGameInstance();
	const UMachineSystem* machines = gameInstance ? gameInstance->GetSubsystem<UMachineSystem>() : nullptr;
	if (machine == EGolfMachine::GolfCart && isInUse && machines && machines->HasUpgrade(TEXT("CartLights")))
	{
		// Two lamps, driven as one light so it stays cheap.
		USpotLightComponent* lamp = NewObject<USpotLightComponent>(&owner);
		lamp->SetMobility(EComponentMobility::Movable);
		lamp->SetupAttachment(&parent);
		lamp->SetRelativeLocationAndRotation(FVector(48.0, 33.0, 72.0), FRotator(-7.0f, 0.0f, 0.0f));
		lamp->SetIntensityUnits(ELightUnits::Candelas);
		lamp->SetIntensity(0.0f);   // UMowerModelComponent turns it up in the dark
		lamp->SetAttenuationRadius(4200.0f);
		lamp->SetOuterConeAngle(36.0f);
		lamp->SetInnerConeAngle(14.0f);
		lamp->SetLightColor(FLinearColor(1.0f, 0.86f, 0.62f));
		lamp->RegisterComponent();
		outParts[0].lamp = lamp;
	}

	for (const FPartSpec& spec : partSpecs)
	{
		const bool isHands = spec.kind == EMachinePart::Hands || spec.kind == EMachinePart::SteerHands;
		if (spec.machine != machine || (isHands && !isInUse) || (spec.kind == EMachinePart::Trailer && !(machines && machines->HasUpgrade(TEXT("CartTrailer")))))
		{
			continue;
		}
		if (UStaticMeshComponent* mesh = AddMesh(owner, parent, spec.mesh, spec.offset))
		{
			FMachinePart& part = outParts.AddDefaulted_GetRef();
			part.mesh = mesh;
			part.kind = spec.kind;
			part.radius = spec.radius;
			part.steers = spec.steers;
			mesh->SetCastShadow(!isHands);
			if (isHands)
			{
				UPeopleSystem::PaintSleeves(mesh);   // the player's own shirt
			}
		}
	}
	return true;
}

void MachineModel::Clear(TArray<FMachinePart>& parts)
{
	for (const FMachinePart& part : parts)
	{
		if (USpotLightComponent* lamp = part.lamp.Get())
		{
			lamp->DestroyComponent();
		}
		if (UStaticMeshComponent* mesh = part.mesh.Get())
		{
			mesh->DestroyComponent();
		}
	}
	parts.Reset();
}

void MachineModel::PaintMesh(UStaticMeshComponent& component, const FString& materialName, bool hasPaint, const FLinearColor& color)
{
	const UStaticMesh* mesh = component.GetStaticMesh();
	const FString wanted = TEXT("MI_") + materialName;
	for (int32 i = 0; mesh && i < component.GetNumMaterials(); ++i)
	{
		UMaterialInterface* original = mesh->GetMaterial(i);
		if (!original || original->GetName() != wanted)
		{
			continue;
		}
		if (!hasPaint)
		{
			component.SetMaterial(i, original);
		}
		else if (UMaterialInstanceDynamic* coat = component.CreateDynamicMaterialInstance(i, original))
		{
			coat->SetVectorParameterValue(TEXT("Color"), color);
		}
	}
}

void MachineModel::Paint(const TArray<FMachinePart>& parts, EGolfMachine machine, int32 paint, int32 pattern)
{
	for (const FMachinePart& part : parts)
	{
		const bool isPlayerOrLoad = part.kind == EMachinePart::Hands || part.kind == EMachinePart::SteerHands || part.kind == EMachinePart::Load;
		if (UStaticMeshComponent* component = isPlayerOrLoad ? nullptr : part.mesh.Get())
		{
			const FLinearColor color = UMachineSystem::GetPaintColor(machine, paint);
			UMaterialInterface* patterned = pattern > 0 && part.kind != EMachinePart::Trailer
				? LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Models/Mower/M_PaintPattern.M_PaintPattern"), nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;
			if (!patterned || !component->GetStaticMesh())
			{
				PaintMesh(*component, UMachineSystem::GetBodyMaterial(machine), paint > 0, color);
				continue;
			}
			const FString wanted = FString(TEXT("MI_")) + UMachineSystem::GetBodyMaterial(machine);
			for (int32 i = 0; i < component->GetNumMaterials(); ++i)
			{
				const UMaterialInterface* original = component->GetStaticMesh()->GetMaterial(i);
				if (!original || original->GetName() != wanted)
				{
					continue;
				}
				if (UMaterialInstanceDynamic* coat = component->CreateDynamicMaterialInstance(i, patterned))
				{
					const bool isLight = color.GetLuminance() > 0.6f;
					coat->SetVectorParameterValue(TEXT("Color"), color);
					coat->SetVectorParameterValue(TEXT("Color2"), isLight ? FLinearColor(0.03f, 0.21f, 0.19f) : FLinearColor(0.93f, 0.83f, 0.63f));
					coat->SetScalarParameterValue(TEXT("Kind"), static_cast<float>(pattern));
					coat->SetScalarParameterValue(TEXT("Middle"), UMachineSystem::IsCart(machine) ? 33.0f : 0.0f);
				}
			}
		}
	}
}

void MachineModel::GetBounds(EGolfMachine machine, FVector& outCenter, FVector& outExtent)
{
	switch (machine)
	{
	case EGolfMachine::RidingMower: outCenter = FVector(-84.0, 0.0, 60.0); outExtent = FVector(116.0, 116.0, 60.0); break;
	case EGolfMachine::ProMower:    outCenter = FVector(-92.0, 0.0, 110.0); outExtent = FVector(120.0, 142.0, 110.0); break;
	case EGolfMachine::GolfCart:    outCenter = FVector(-90.0, 33.0, 100.0); outExtent = FVector(140.0, 66.0, 100.0); break;
	case EGolfMachine::WorkCart:    outCenter = FVector(-128.0, 33.0, 75.0); outExtent = FVector(178.0, 70.0, 75.0); break;
	case EGolfMachine::SnackCart:   outCenter = FVector(-122.0, 33.0, 105.0); outExtent = FVector(172.0, 72.0, 105.0); break;
	case EGolfMachine::RangeCart:   outCenter = FVector(-20.0, 26.0, 105.0); outExtent = FVector(165.0, 100.0, 105.0); break;   // the discs in front reach further
	default:                        outCenter = FVector(-38.0, 0.0, 52.0); outExtent = FVector(60.0, 34.0, 52.0); break;
	}
}

float MachineModel::StandOnGround(const UWorld& world, EGolfMachine machine, const FVector& location, float yaw, const TArray<const AActor*>& ignored, float& outPitch, float& outRoll)
{
	FCollisionQueryParams params(SCENE_QUERY_STAT(GolfMachineGround), false);
	for (const AActor* actor : ignored)
	{
		if (actor)
		{
			params.AddIgnoredActor(actor);
		}
	}
	const FRotator heading(0.0f, yaw, 0.0f);
	const auto heightAt = [&](double x, double y) -> double
	{
		const FVector spot = location + heading.RotateVector(FVector(x, y, 0.0));
		FHitResult hit;
		return world.LineTraceSingleByChannel(hit, spot + FVector(0.0, 0.0, 120.0), spot - FVector(0.0, 0.0, 260.0), ECC_WorldStatic, params) ? hit.ImpactPoint.Z : location.Z;
	};

	FVector center;
	FVector extent;
	GetBounds(machine, center, extent);
	const double reachX = extent.X * 0.7;
	const double reachY = extent.Y * 0.8;
	const double front = heightAt(center.X + reachX, center.Y);
	const double back = heightAt(center.X - reachX, center.Y);
	const double right = heightAt(center.X, center.Y + reachY);
	const double left = heightAt(center.X, center.Y - reachY);
	outPitch = FMath::Clamp(static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(front - back, reachX * 2.0))), -28.0f, 28.0f);
	outRoll = FMath::Clamp(static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(left - right, reachY * 2.0))), -22.0f, 22.0f);
	// The origin is ahead of the middle, so it rides up or down with the pitch.
	const double slopeX = FMath::Tan(FMath::DegreesToRadians(static_cast<double>(outPitch)));
	const double slopeY = -FMath::Tan(FMath::DegreesToRadians(static_cast<double>(outRoll)));
	const double origin = (front + back) * 0.5 - center.X * slopeX;

	// Over a crest or on a cambered path one wheel can end up in the ground: lift until none is.
	double lift = 0.0;
	for (const FPartSpec& spec : partSpecs)
	{
		if (spec.machine != machine || spec.kind != EMachinePart::Wheel)
		{
			continue;
		}
		const double plane = origin + spec.offset.X * slopeX + (spec.offset.Y - center.Y) * slopeY;
		lift = FMath::Max(lift, heightAt(spec.offset.X, spec.offset.Y) - plane);
	}
	return static_cast<float>(origin + FMath::Min(lift, 14.0));
}
