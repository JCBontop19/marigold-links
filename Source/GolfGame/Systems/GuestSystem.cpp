// GuestSystem.cpp

#include "Systems/GuestSystem.h"
#include "Systems/CourseManager.h"
#include "Systems/HazardSystem.h"
#include "Systems/CourseJobsSystem.h"
#include "Systems/GardenSystem.h"
#include "Systems/DayCycleSubsystem.h"
#include "Systems/MenuSystem.h"
#include "Systems/MachineSystem.h"
#include "World/WeatherSubsystem.h"
#include "World/CourseDecor.h"
#include "Systems/ClubhouseSystem.h"
#include "Data/GolfData.h"
#include "Data/GolfSaveGame.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

void UGuestSystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Collection.InitializeDependency<UCourseManager>();
	Collection.InitializeDependency<UHazardSystem>();
	Collection.InitializeDependency<UGardenSystem>();
	Super::Initialize(Collection);

	reputation = startingReputation;
	greenFee = defaultFee;
	members = 0;
	litHoles.Reset();
	nightNote.Reset();
	lastResult = FGuestDayResult();
}

UCourseManager* UGuestSystem::GetCourse() const
{
	UGameInstance* gameInstance = GetGameInstance();
	return gameInstance ? gameInstance->GetSubsystem<UCourseManager>() : nullptr;
}

float UGuestSystem::GetArrivalMultiplier() const
{
	return FMath::Lerp(minArrivalMultiplier, maxArrivalMultiplier, FMath::Clamp(reputation, 0.0f, 1.0f));
}

float UGuestSystem::GetHoleSatisfaction(int32 holeNumber) const
{
	const UCourseManager* course = GetCourse();
	if (!course || !course->GetHoleData(holeNumber))
	{
		return 0.0f;
	}

	float score =
		course->GetCondition(holeNumber, EConditionStat::Fairway) * fairwayWeight +
		course->GetCondition(holeNumber, EConditionStat::Rough) * roughWeight +
		course->GetCondition(holeNumber, EConditionStat::Green) * greenWeight;

	// An unraked bunker or a dirty pond takes a bite out of it.
	UGameInstance* gameInstance = GetGameInstance();
	if (const UHazardSystem* hazards = gameInstance ? gameInstance->GetSubsystem<UHazardSystem>() : nullptr)
	{
		score -= hazards->GetSatisfactionPenalty(holeNumber);
	}
	// Weeds take a little more, a marigold bed gives some back.
	if (const UGardenSystem* garden = gameInstance ? gameInstance->GetSubsystem<UGardenSystem>() : nullptr)
	{
		score += garden->GetSatisfactionModifier(holeNumber);
	}
	// A comfortable clubhouse puts everyone in a better mood.
	if (const UClubhouseSystem* clubhouse = gameInstance ? gameInstance->GetSubsystem<UClubhouseSystem>() : nullptr)
	{
		score += clubhouse->GetSatisfactionBonus();
	}
	// Divots, ball marks and litter, or a fresh cup and full stripes.
	if (const UCourseJobsSystem* jobs = gameInstance ? gameInstance->GetSubsystem<UCourseJobsSystem>() : nullptr)
	{
		score += jobs->GetSatisfactionModifier(holeNumber);
	}
	if (const UCourseDecorSystem* decor = gameInstance ? gameInstance->GetSubsystem<UCourseDecorSystem>() : nullptr)
	{
		score += decor->GetMood(holeNumber);
	}
	if (course->IsRestored(holeNumber))
	{
		score += UCourseManager::restoredSatisfaction;
	}
	if (const UMachineSystem* bought = gameInstance ? gameInstance->GetSubsystem<UMachineSystem>() : nullptr)
	{
		score += (bought->HasUpgrade(TEXT("PuttingGreen")) ? puttingMood : 0.0f) + (bought->HasUpgrade(TEXT("DrivingRange")) ? rangeMood : 0.0f);
		// The small things add up.
		for (const TCHAR* comfort : { TEXT("ChippingGreen"), TEXT("CourseMarkers"), TEXT("Welcome"), TEXT("TeeComforts"), TEXT("StarterHut"), TEXT("RangeBays") })
		{
			score += bought->HasUpgrade(comfort) ? comfortMood : 0.0f;
		}
	}
	// A fee up to what they expect costs nothing.
	score -= maxFeePenalty * FMath::Clamp(greenFee / GetFairFee() - 1.0f, 0.0f, 1.0f);
	return FMath::Clamp(score, 0.0f, 1.0f);
}

int32 UGuestSystem::GuestsForSatisfaction(float satisfaction) const
{
	const float feeDraw = FMath::Clamp(FMath::Pow(GetFairFee() / greenFee, 1.3f), 0.15f, 1.25f);
	const UDayCycleSubsystem* dayCycle = GetGameInstance()->GetSubsystem<UDayCycleSubsystem>();
	const float weather = UWeatherSubsystem::GetGuestFactor(dayCycle ? dayCycle->GetCurrentDay() : 1);
	const float crowd = dayCycle && IsTournamentDay(dayCycle->GetCurrentDay()) ? tournamentCrowd : 1.0f;
	const float arrivals = baseGuestsPerHole * GetArrivalMultiplier() * feeDraw * weather * crowd;
	const float playFraction = FMath::Lerp(minPlayFraction, 1.0f, FMath::Square(FMath::Clamp(satisfaction, 0.0f, 1.0f)));
	return FMath::RoundToInt(arrivals * playFraction);
}

int32 UGuestSystem::GetExpectedGuests(int32 holeNumber) const
{
	const UCourseManager* course = GetCourse();
	const UHoleData* hole = course ? course->GetHoleData(holeNumber) : nullptr;
	if (!hole || !hole->countsForRevenue)
	{
		return 0;
	}
	return GuestsForSatisfaction(GetHoleSatisfaction(holeNumber));
}

bool UGuestSystem::ToggleLights(int32 holeNumber)
{
	const UCourseManager* course = GetCourse();
	if (litHoles.Remove(holeNumber) > 0)
	{
		return true;
	}
	if (!course || course->GetRestoredCount() < nightRestored || !course->IsRestored(holeNumber))
	{
		return false;
	}
	litHoles.Add(holeNumber);
	return true;
}

int32 UGuestSystem::GetNightGuests(int32 holeNumber) const
{
	return FMath::RoundToInt(GetExpectedGuests(holeNumber) * nightCrowd);
}

void UGuestSystem::ProcessNight()
{
	nightNote.Reset();
	UCourseManager* course = GetCourse();
	if (!course || litHoles.Num() == 0)
	{
		return;
	}
	int32 golfers = 0;
	for (const int32 holeNumber : litHoles)
	{
		golfers += GetNightGuests(holeNumber);
		course->ApplyConditionChange(holeNumber, EConditionStat::Green, -nightWear);
	}
	const int32 income = golfers * greenFee - litHoles.Num() * lightCost;
	if (income >= 0)
	{
		course->AddCash(income);
	}
	else if (!course->TrySpendCash(-income))
	{
		litHoles.Reset();   // nobody pays the bill, so the lights go off
		nightNote = TEXT("The night lights went off. There was no money to pay for them");
		return;
	}
	nightNote = FString::Printf(TEXT("Night golf: %d %s, %s$%d after the lights"), golfers, golfers == 1 ? TEXT("golfer") : TEXT("golfers"), income < 0 ? TEXT("-") : TEXT(""), FMath::Abs(income));
}

FGuestDayResult UGuestSystem::ProcessDay()
{
	FGuestDayResult result;
	result.reputation = reputation;

	UCourseManager* course = GetCourse();
	if (!course)
	{
		lastResult = result;
		return result;
	}

	float satisfactionSum = 0.0f;
	float pinExtra = 0.0f;
	int32 holeCount = 0;
	for (const int32 holeNumber : course->GetUnlockedHoleNumbers())
	{
		const UHoleData* hole = course->GetHoleData(holeNumber);
		if (!hole || !hole->countsForRevenue)
		{
			continue;
		}

		const float satisfaction = GetHoleSatisfaction(holeNumber);
		const int32 golfers = GuestsForSatisfaction(satisfaction);
		result.guests += golfers;
		// Better players come for a hard pin, and pay for it.
		const UCourseJobsSystem* jobs = GetGameInstance()->GetSubsystem<UCourseJobsSystem>();
		pinExtra += jobs && jobs->GetPin(holeNumber) == 2 ? golfers * greenFee * UCourseJobsSystem::hardPinFee : 0.0f;
		satisfactionSum += satisfaction;
		++holeCount;
	}

	result.revenue = result.guests * greenFee + FMath::RoundToInt(pinExtra);

	// Reputation moves only if there was a course to judge, and only after today's arrivals
	// were counted with yesterday's reputation.
	if (holeCount > 0)
	{
		result.satisfaction = satisfactionSum / holeCount;
		reputation = FMath::Clamp(reputation + (result.satisfaction - reputation) * reputationRate, 0.0f, 1.0f);
	}
	result.reputation = reputation;

	UE_LOG(LogTemp, Display, TEXT("[Guests] %d guests, satisfaction %.2f, revenue %d, reputation now %.3f"),
		result.guests, result.satisfaction, result.revenue, result.reputation);

	lastResult = result;
	return result;
}

// ---------------------------------------------------------------- What golfers say

static FString PickLine(std::initializer_list<const TCHAR*> lines)
{
	return *(lines.begin() + FMath::RandHelper(static_cast<int32>(lines.size())));
}

FString UGuestSystem::GetThought(int32 holeNumber) const
{
	bool isComplaint = false;
	return GetThoughtAnd(holeNumber, isComplaint);
}

FString UGuestSystem::GetThoughtAnd(int32 holeNumber, bool& isComplaint) const
{
	isComplaint = false;
	const UGameInstance* gameInstance = GetGameInstance();
	const UCourseManager* course = GetCourse();
	const UHazardSystem* hazards = gameInstance ? gameInstance->GetSubsystem<UHazardSystem>() : nullptr;
	const UGardenSystem* garden = gameInstance ? gameInstance->GetSubsystem<UGardenSystem>() : nullptr;
	if (!course || !hazards || !garden)
	{
		return FString();
	}

	// Everything that is true about the hole, then one of them at random.
	TArray<FString> thoughts;
	const float fairway = course->GetCondition(holeNumber, EConditionStat::Fairway);
	const float green = course->GetCondition(holeNumber, EConditionStat::Green);
	int32 weeds = 0;
	for (int32 slot = 0; slot < UGardenSystem::weedSlots; ++slot)
	{
		weeds += garden->HasWeed(holeNumber, slot) ? 1 : 0;
	}
	if (hazards->NeedsRaking(holeNumber))
	{
		thoughts.Add(PickLine({ TEXT("That bunker is full of footprints"), TEXT("Somebody should rake that sand"), TEXT("My ball is in a footprint again") }));
	}
	if (hazards->HasWater(holeNumber) && hazards->GetWaterCondition(holeNumber) < UHazardSystem::waterAttentionThreshold)
	{
		thoughts.Add(PickLine({ TEXT("The pond smells a bit"), TEXT("I am not fishing my ball out of that"), TEXT("That water is awfully green") }));
	}
	if (weeds >= 2)
	{
		thoughts.Add(PickLine({ TEXT("So many weeds here"), TEXT("Is that a dandelion or my ball?"), TEXT("The weeds are winning") }));
	}
	const UCourseJobsSystem* jobs = gameInstance->GetSubsystem<UCourseJobsSystem>();
	if (jobs && jobs->CountJobs(holeNumber) >= 4)
	{
		thoughts.Add(PickLine({ TEXT("Does nobody pick up around here?"), TEXT("Divots everywhere"), TEXT("Somebody left a mess") }));
	}
	if (fairway < 0.5f)
	{
		thoughts.Add(PickLine({ TEXT("This fairway needs a mow"), TEXT("I lost my ball in the middle of the fairway"), TEXT("Is this the fairway?") }));
	}
	if (green < 0.5f)
	{
		thoughts.Add(PickLine({ TEXT("These greens are so bumpy"), TEXT("That putt hopped twice"), TEXT("The green could use some care") }));
	}
	if (greenFee > GetFairFee() * 1.2f)
	{
		thoughts.Add(PickLine({ TEXT("Bit steep for what you get"), TEXT("My wallet feels light"), TEXT("I paid how much for this?") }));
	}
	const int32 complaints = thoughts.Num();
	if (thoughts.Num() < 2)
	{
		if (fairway > 0.75f && green > 0.75f)
		{
			thoughts.Add(PickLine({ TEXT("What a beautiful hole"), TEXT("Smooth as a carpet"), TEXT("I could stay here all day") }));
		}
		const UMenuSystem* menu = gameInstance->GetSubsystem<UMenuSystem>();
		const FString dish = menu ? menu->GetRandomDish() : FString();
		if (!dish.IsEmpty())
		{
			thoughts.Add(FString::Printf(TEXT("I keep thinking about the %s"), *dish));
		}
		if (garden->IsBedPlanted(holeNumber))
		{
			thoughts.Add(PickLine({ TEXT("Oh, look at the marigolds"), TEXT("Those flowers are lovely"), TEXT("It smells like summer") }));
		}
		if (greenFee < GetFairFee() * 0.75f)
		{
			thoughts.Add(PickLine({ TEXT("What a bargain"), TEXT("Cheapest round in the county") }));
		}
		if (thoughts.Num() == 0)
		{
			thoughts.Add(PickLine({ TEXT("Not bad at all"), TEXT("It is coming along"), TEXT("Nice day for it") }));
		}
	}
	const int32 picked = FMath::RandHelper(thoughts.Num());
	isComplaint = picked < complaints;
	return thoughts[picked];
}

void UGuestSystem::FinishReport(FDayReport& report)
{
	const UCourseManager* course = GetCourse();
	if (!course)
	{
		return;
	}
	report.runningCosts = course->GetRevenueHoleCount() * costPerHole + report.guests * costPerGuest;

	// Dues first, so nobody pays on the day they join.
	if (report.day % duesEveryDays == 0)
	{
		report.memberDues = members * duesPerMember;
	}
	const int32 wanted = FMath::RoundToInt(maxMembers * FMath::Clamp((reputation - memberReputation) / (1.0f - memberReputation), 0.0f, 1.0f));
	report.memberChange = FMath::Clamp(wanted - members, -maxMemberChange, maxMemberChange);
	members += report.memberChange;
	report.members = members;

	// Tournament day: the prize depends on how the greens rolled.
	if (IsTournamentDay(report.day))
	{
		float greens = 0.0f;
		for (int32 holeNumber = 1; holeNumber <= 9; ++holeNumber)
		{
			greens += course->GetCondition(holeNumber, EConditionStat::Green) / 9.0f;
		}
		report.tournamentPrize = greens >= 0.8f ? 800 : greens >= 0.6f ? 400 : 100;
		if (const UCourseJobsSystem* jobs = GetGameInstance()->GetSubsystem<UCourseJobsSystem>())
		{
			int32 hardPins = 0;
			for (int32 holeNumber = 1; holeNumber <= 9; ++holeNumber)
			{
				hardPins += jobs->GetPin(holeNumber) == 2 ? 1 : 0;
			}
			report.tournamentPrize += hardPins * UCourseJobsSystem::hardPinPrize;
		}
		reputation = FMath::Clamp(reputation + (greens >= 0.8f ? 0.05f : greens >= 0.6f ? 0.02f : -0.02f), 0.0f, 1.0f);
		report.news.Add(greens >= 0.8f ? FString(TEXT("The tournament was a triumph. Those greens!")) : greens >= 0.6f ? FString(TEXT("A good tournament. Better greens would pay more"))
			: FString(TEXT("The tournament players grumbled about the greens")));
	}
	else if (IsTournamentDay(report.day + 1) || IsTournamentDay(report.day + 2) || IsTournamentDay(report.day + 3))
	{
		const int32 left = IsTournamentDay(report.day + 1) ? 1 : IsTournamentDay(report.day + 2) ? 2 : 3;
		report.news.Add(left == 1 ? FString(TEXT("Tomorrow is tournament day. Get the greens perfect")) : FString::Printf(TEXT("Tournament day is %d days away. They will judge the greens"), left));
	}

	// One short review from up to three different holes.
	TArray<int32> played;
	for (const int32 holeNumber : course->GetUnlockedHoleNumbers())
	{
		if (GetExpectedGuests(holeNumber) > 0)
		{
			played.Add(holeNumber);
		}
	}
	const TArray<const TCHAR*> names = { TEXT("Walter"), TEXT("June"), TEXT("Priscilla"), TEXT("Marcus"), TEXT("Agnes"), TEXT("Desmond"), TEXT("Rosa"),
		TEXT("Clyde"), TEXT("Hattie"), TEXT("Omar"), TEXT("Beatrice"), TEXT("Felix"), TEXT("Noor"), TEXT("Gordon"), TEXT("Tilly"), TEXT("Ines") };
	for (int32 i = 0; i < 3 && played.Num() > 0; ++i)
	{
		const int32 index = FMath::RandHelper(played.Num());
		const int32 holeNumber = played[index];
		played.RemoveAt(index);
		// Nobody gives five stars and grumbles.
		bool isComplaint = false;
		const FString words = GetThoughtAnd(holeNumber, isComplaint);
		const int32 stars = FMath::Clamp(FMath::RoundToInt(GetHoleSatisfaction(holeNumber) * 5.0f) - (isComplaint ? 1 : 0), 1, isComplaint ? 3 : 5);
		report.reviews.Add(FString::Printf(TEXT("%d|%s, hole %d|%s"), stars, names[FMath::RandHelper(names.Num())], holeNumber, *words));
	}
}

void UGuestSystem::DebugSetReputation(float newReputation)
{
	reputation = FMath::Clamp(newReputation, 0.0f, 1.0f);
	UE_LOG(LogTemp, Display, TEXT("[Guests] reputation set to %.3f"), reputation);
}

// ---------------------------------------------------------------- Save and load

void UGuestSystem::WriteToSave(UGolfSaveGame& save) const
{
	save.reputation = reputation;
	save.greenFee = greenFee;
	save.members = members;
	save.litHoles = litHoles;
	save.lastGuestResult = lastResult;
}

void UGuestSystem::ReadFromSave(const UGolfSaveGame& save)
{
	reputation = FMath::Clamp(save.reputation, 0.0f, 1.0f);
	greenFee = save.greenFee > 0 ? FMath::Clamp(save.greenFee, minFee, maxFee) : defaultFee;
	members = FMath::Clamp(save.members, 0, maxMembers);
	litHoles = save.litHoles;
	nightNote.Reset();
	lastResult = save.lastGuestResult;
}

// ---------------------------------------------------------------- Console

static FAutoConsoleCommandWithWorldAndArgs GolfSetReputationCmd(
	TEXT("golf.SetReputation"),
	TEXT("golf.SetReputation <0..1>: set the course reputation (guest arrivals scale with it)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world)
	{
		UGameInstance* gameInstance = world ? world->GetGameInstance() : nullptr;
		UGuestSystem* guests = gameInstance ? gameInstance->GetSubsystem<UGuestSystem>() : nullptr;
		if (guests && args.Num() > 0)
		{
			guests->DebugSetReputation(FCString::Atof(*args[0]));
		}
	}));

void UGuestSystem::ResetToNewGame()
{
	reputation = startingReputation;
	greenFee = defaultFee;
	members = 0;
	litHoles.Reset();
	nightNote.Reset();
	lastResult = FGuestDayResult();
}
