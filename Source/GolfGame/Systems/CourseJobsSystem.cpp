// CourseJobsSystem.cpp

#include "Systems/CourseJobsSystem.h"
#include "Systems/CourseManager.h"
#include "Systems/GardenSystem.h"
#include "Systems/GuestSystem.h"
#include "Systems/HoleCoverageZone.h"
#include "Systems/MachineSystem.h"
#include "Data/GolfData.h"
#include "Data/GolfSaveGame.h"
#include "World/GuestGolfer.h"
#include "Components/BoxComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"

const FCourseJob* UCourseJobsSystem::FindJob(int32 id) const
{
	return jobs.FindByPredicate([id](const FCourseJob& job) { return job.id == id; });
}

int32 UCourseJobsSystem::CountJobs(int32 holeNumber, bool isCupIncluded) const
{
	int32 count = 0;
	for (const FCourseJob& job : jobs)
	{
		count += job.holeNumber == holeNumber && (isCupIncluded || job.kind != ECourseJob::Cup) ? 1 : 0;
	}
	return count;
}

bool UCourseJobsSystem::DoJob(int32 id)
{
	const FCourseJob* found = FindJob(id);
	UCourseManager* course = GetGameInstance()->GetSubsystem<UCourseManager>();
	if (!found || !course || (found->kind == ECourseJob::Litter && carriedLitter >= GetLitterRoom()))
	{
		return false;
	}
	const FCourseJob job = *found;
	jobs.RemoveAll([id](const FCourseJob& other) { return other.id == id; });
	++doneCount;
	switch (job.kind)
	{
	case ECourseJob::Divot:
		course->ApplyConditionChange(job.holeNumber, EConditionStat::Fairway, 0.01f);
		break;
	case ECourseJob::BallMark:
		course->ApplyConditionChange(job.holeNumber, EConditionStat::Green, 0.01f);
		break;
	case ECourseJob::LostBall:
		course->AddCash(ballMoney);
		break;
	case ECourseJob::Litter:
		++carriedLitter;
		break;
	case ECourseJob::Cup:
		freshCups.AddUnique(job.holeNumber);
		cupMoves.SetNumZeroed(FMath::Max(cupMoves.Num(), job.holeNumber + 1));
		++cupMoves[job.holeNumber];
		course->ApplyConditionChange(job.holeNumber, EConditionStat::Green, 0.02f);
		break;
	}
	onJobsChanged.Broadcast();
	return true;
}

void UCourseJobsSystem::TidyHole(int32 holeNumber)
{
	if (jobs.RemoveAll([holeNumber](const FCourseJob& job) { return job.holeNumber == holeNumber && job.kind != ECourseJob::Cup && job.kind != ECourseJob::LostBall; }) > 0)
	{
		onJobsChanged.Broadcast();
	}
}

float UCourseJobsSystem::GetSatisfactionModifier(int32 holeNumber) const
{
	int32 mess = 0;
	for (const FCourseJob& job : jobs)
	{
		mess += job.holeNumber == holeNumber && job.kind != ECourseJob::Cup && job.kind != ECourseJob::LostBall ? 1 : 0;
	}
	const float pinMood = GetPin(holeNumber) == 0 ? easyPinMood : GetPin(holeNumber) == 2 ? hardPinMood : 0.0f;
	return pinMood + (freshCups.Contains(holeNumber) ? freshCupBonus : 0.0f) + (dressedTees.Contains(holeNumber) ? teeBonus : 0.0f) + (striped.Contains(holeNumber) ? stripesBonus : 0.0f)
		- FMath::Min(maxPenalty, mess * penaltyEach);
}

int32 UCourseJobsSystem::GetCupSpot(int32 holeNumber) const
{
	return cupMoves.IsValidIndex(holeNumber) ? cupMoves[holeNumber] % cupSpots : 0;
}

void UCourseJobsSystem::SetPin(int32 holeNumber, int32 pin)
{
	if (holeNumber < 1)
	{
		return;
	}
	pinSpots.SetNumZeroed(FMath::Max(pinSpots.Num(), holeNumber + 1));
	pinSpots[holeNumber] = FMath::Clamp(pin, 0, pinCount - 1);
	onJobsChanged.Broadcast();
}

FText UCourseJobsSystem::GetPinName(int32 pin)
{
	return pin == 2 ? NSLOCTEXT("Jobs", "PinHard", "Hard pin") : pin == 1 ? NSLOCTEXT("Jobs", "PinMedium", "Medium pin") : NSLOCTEXT("Jobs", "PinEasy", "Easy pin");
}

const FCourseJob* UCourseJobsSystem::FindCupJob(int32 holeNumber) const
{
	return jobs.FindByPredicate([holeNumber](const FCourseJob& job) { return job.kind == ECourseJob::Cup && job.holeNumber == holeNumber; });
}

int32 UCourseJobsSystem::GetLitterRoom() const
{
	const UMachineSystem* machines = GetGameInstance()->GetSubsystem<UMachineSystem>();
	return machines ? machines->GetLitterRoom() : 8;
}

bool UCourseJobsSystem::DressTee(int32 holeNumber)
{
	UCourseManager* course = GetGameInstance()->GetSubsystem<UCourseManager>();
	if (!course || dressedTees.Contains(holeNumber) || course->GetRestoredCount() < teeRestored || !course->TrySpendCash(teePrice))
	{
		return false;
	}
	dressedTees.Add(holeNumber);
	onJobsChanged.Broadcast();
	return true;
}

bool UCourseJobsSystem::EmptyLitter()
{
	UCourseManager* course = GetGameInstance()->GetSubsystem<UCourseManager>();
	if (carriedLitter <= 0 || !course)
	{
		return false;
	}
	course->AddCash(carriedLitter * litterMoney);
	carriedLitter = 0;
	onJobsChanged.Broadcast();
	return true;
}

bool UCourseJobsSystem::TakeClippings()
{
	UGardenSystem* garden = GetGameInstance()->GetSubsystem<UGardenSystem>();
	if (clippings <= 0 || !garden)
	{
		return false;
	}
	// Takes what still fits. The rest stays in the bin.
	const int32 taken = FMath::Min(clippings, garden->GetCompostRoom() - garden->GetCompost());
	if (taken <= 0)
	{
		return false;
	}
	garden->AddCompost(taken);
	clippings -= taken;
	onJobsChanged.Broadcast();
	return true;
}

bool UCourseJobsSystem::SharpenBlades()
{
	if (sharpness >= 0.99f)
	{
		return false;
	}
	sharpness = 1.0f;
	onJobsChanged.Broadcast();
	return true;
}

void UCourseJobsSystem::ReportFairwayMowed(int32 holeNumber, float coverage)
{
	if (coverage >= stripesCoverage)
	{
		striped.AddUnique(holeNumber);
	}
	clippings = FMath::Min(maxClippings, clippings + FMath::RoundToInt(coverage * 2.0f));
	const UMachineSystem* machines = GetGameInstance()->GetSubsystem<UMachineSystem>();
	const float wear = machines ? machines->GetBladeWear() : 1.0f;
	sharpness = FMath::Max(0.0f, sharpness - coverage * wear * dullPerFullCourse / 9.0f);
}

// ---------------------------------------------------------------- Scattering

bool UCourseJobsSystem::FindPlace(ECourseJob kind, int32 holeNumber, FVector& outLocation) const
{
	UWorld* world = GetGameInstance()->GetWorld();
	if (!world)
	{
		return false;
	}
	const EConditionStat wanted = kind == ECourseJob::BallMark || kind == ECourseJob::Cup ? EConditionStat::Green : EConditionStat::Fairway;
	TArray<const AHoleCoverageZone*> zones;
	for (TActorIterator<AHoleCoverageZone> it(world); it; ++it)
	{
		if (it->holeNumber == holeNumber && it->stat == wanted)
		{
			zones.Add(*it);
		}
	}
	TArray<FVector> hazards;
	for (TActorIterator<AActor> it(world); it; ++it)
	{
		if (it->GetClass()->GetName().Contains(TEXT("HazardSpot")))
		{
			hazards.Add(it->GetActorLocation());
		}
	}

	for (int32 attempt = 0; attempt < 12 && zones.Num() > 0; ++attempt)
	{
		const AHoleCoverageZone* zone = zones[FMath::RandHelper(zones.Num())];
		const UBoxComponent* box = zone->FindComponentByClass<UBoxComponent>();
		if (!box)
		{
			continue;
		}
		const FVector half = box->GetScaledBoxExtent();
		FVector2D spot(FMath::FRandRange(-0.62f, 0.62f), FMath::FRandRange(-0.62f, 0.62f));
		if (kind == ECourseJob::LostBall || kind == ECourseJob::Litter)
		{
			// Beside the fairway: a ball well into the rough, litter just off the edge.
			const float out = 1.0f + (kind == ECourseJob::LostBall ? FMath::FRandRange(250.0f, 700.0f) : FMath::FRandRange(80.0f, 220.0f)) / FMath::Max(1.0f, static_cast<float>(half.Y));
			spot.Y = FMath::RandBool() ? out : -out;
		}
		else if (kind == ECourseJob::Cup)
		{
			spot = FVector2D::ZeroVector;
		}
		const FVector place = zone->GetActorLocation() + zone->GetActorRotation().RotateVector(FVector(spot.X * half.X, spot.Y * half.Y, 0.0));
		const bool isNearHazard = hazards.ContainsByPredicate([&place](const FVector& hazard) { return FVector::DistSquared2D(hazard, place) < FMath::Square(900.0); });
		float z = 0.0f;
		if ((isNearHazard && kind != ECourseJob::Cup) || !AGuestGolfer::FindGround(world, place, z))
		{
			continue;
		}
		outLocation = FVector(place.X, place.Y, z);
		return true;
	}
	return false;
}

void UCourseJobsSystem::Scatter(ECourseJob kind, int32 holeNumber, int32 count)
{
	int32 there = 0;
	for (const FCourseJob& job : jobs)
	{
		there += job.holeNumber == holeNumber && job.kind == kind ? 1 : 0;
	}
	for (int32 i = 0; i < count && there + i < maxPerKind; ++i)
	{
		FCourseJob job;
		if (FindPlace(kind, holeNumber, job.location))
		{
			job.id = nextId++;
			job.kind = kind;
			job.holeNumber = holeNumber;
			job.yaw = FMath::FRandRange(0.0f, 360.0f);
			jobs.Add(job);
		}
	}
}

void UCourseJobsSystem::StartNewDay()
{
	const UCourseManager* course = GetGameInstance()->GetSubsystem<UCourseManager>();
	const UGuestSystem* guests = GetGameInstance()->GetSubsystem<UGuestSystem>();
	if (!course || !guests)
	{
		return;
	}
	freshCups.Reset();
	striped.Reset();
	jobs.RemoveAll([](const FCourseJob& job) { return job.kind == ECourseJob::Cup; });
	for (const UHoleData* hole : course->GetAllHoleData())
	{
		if (!hole || !hole->countsForRevenue || !course->IsHoleUnlocked(hole->holeNumber))
		{
			continue;
		}
		const int32 golfers = guests->GetExpectedGuests(hole->holeNumber);
		const int32 number = hole->holeNumber;
		Scatter(ECourseJob::Divot, number, FMath::RandRange(golfers > 0 ? 1 : 0, 1 + golfers / 4));
		Scatter(ECourseJob::BallMark, number, FMath::RandRange(0, 1 + golfers / 5));
		Scatter(ECourseJob::LostBall, number, FMath::RandRange(0, 1 + golfers / 6));
		Scatter(ECourseJob::Litter, number, FMath::RandRange(0, 1 + golfers / 6));
		Scatter(ECourseJob::Cup, number, 1);
	}
	needsFirstRoll = jobs.Num() == 0;   // the main menu has no greens to put them on
	onJobsChanged.Broadcast();
}

void UCourseJobsSystem::HandleCourseReady()
{
	if (needsFirstRoll)
	{
		StartNewDay();
	}
	onJobsChanged.Broadcast();
}

// ---------------------------------------------------------------- Save and load

void UCourseJobsSystem::ResetToNewGame()
{
	jobs.Reset();
	freshCups.Reset();
	striped.Reset();
	cupMoves.Reset();
	pinSpots.Reset();
	dressedTees.Reset();
	carriedLitter = 0;
	clippings = 0;
	sharpness = 1.0f;
	needsFirstRoll = true;
	HandleCourseReady();
}

void UCourseJobsSystem::WriteToSave(UGolfSaveGame& save) const
{
	save.jobs = jobs;
	save.freshCups = freshCups;
	save.stripedHoles = striped;
	save.cupMoves = cupMoves;
	save.pinSpots = pinSpots;
	save.dressedTees = dressedTees;
	save.carriedLitter = carriedLitter;
	save.clippings = clippings;
	save.bladeSharpness = sharpness;
	save.hasJobs = !needsFirstRoll;
}

void UCourseJobsSystem::ReadFromSave(const UGolfSaveGame& save)
{
	jobs.Reset();
	onJobsChanged.Broadcast();   // every game counts its jobs from 1, so the old spots have to go first
	jobs = save.jobs;
	freshCups = save.freshCups;
	striped = save.stripedHoles;
	cupMoves = save.cupMoves;
	pinSpots = save.pinSpots;
	dressedTees = save.dressedTees;
	carriedLitter = save.carriedLitter;
	clippings = save.clippings;
	sharpness = save.bladeSharpness;
	needsFirstRoll = !save.hasJobs;
	nextId = 1;
	for (const FCourseJob& job : jobs)
	{
		nextId = FMath::Max(nextId, job.id + 1);
	}
	HandleCourseReady();
}
