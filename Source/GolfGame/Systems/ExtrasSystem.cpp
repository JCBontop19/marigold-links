// ExtrasSystem.cpp

#include "Systems/ExtrasSystem.h"
#include "Systems/CourseManager.h"
#include "Systems/DayCycleSubsystem.h"
#include "Systems/GardenSystem.h"
#include "Systems/GuestSystem.h"
#include "Systems/MachineSystem.h"
#include "Systems/StaffSystem.h"
#include "Data/GolfSaveGame.h"
#include "Engine/GameInstance.h"

const UExtrasSystem::FFish UExtrasSystem::fish[fishKinds] =
{
	{ TEXT("sunfish"), 5.0f, 10.0f, 6, 0.38f },
	{ TEXT("bass"), 10.0f, 20.0f, 12, 0.27f },
	{ TEXT("rainbow trout"), 10.0f, 22.0f, 15, 0.20f },
	{ TEXT("catfish"), 14.0f, 30.0f, 18, 0.12f },
	{ TEXT("golden koi"), 16.0f, 28.0f, 0, 0.03f },
};

namespace
{
	struct FLetterText
	{
		const TCHAR* from;
		const TCHAR* words;
		int32 cash;
		int32 compost;
		float reputation;
	};

	// Read in this order, one a day. After the last one, the ones without a story come round again.
	constexpr int32 storyLetters = 13;
	const FLetterText mailLetters[] =
	{
		{ TEXT("June"), TEXT("I played here as a girl, when my grandfather cut the greens by hand. I thought this place was gone for good. Then I saw stripes on the fairway from the road and had to pull over.\n\nPlease buy something nice for the flower beds."), 40, 0, 0.0f },
		{ TEXT("The county office"), TEXT("Our records show that Marigold Links has been closed for eleven years. Our records are apparently wrong.\n\nPlease find enclosed a refund for one sign permit."), 25, 0, 0.0f },
		{ TEXT("Walter"), TEXT("Found my old scorecard from your ninth hole. I wrote down a 5. My wife says it was a 9. We are coming on Saturday to settle it."), 0, 0, 0.01f },
		{ TEXT("Green Acres Seed"), TEXT("Congratulations! You have been picked at random to try our new compost. It smells a little stronger than the old one. That is how you know it is working."), 0, 6, 0.0f },
		{ TEXT("Rosa"), TEXT("My son is seven and hit his first real golf shot on your course. It went into the pond. He has not stopped talking about it for a week.\n\nThank you for being so patient with us."), 20, 0, 0.01f },
		{ TEXT("Pinecrest Golf Club"), TEXT("We hear you have a few holes open again. How sweet. Do let us know if you ever need advice from a proper club."), 0, 0, 0.0f },
		{ TEXT("Agnes"), TEXT("Your marigolds are the color of my kitchen in 1974. I mean that as a compliment. Here is something toward more of them."), 30, 2, 0.0f },
		{ TEXT("Desmond"), TEXT("I paint barns for a living, and yours is a good one. If you ever want a second opinion on the color, my opinion is teal.\n\nI told everybody at work about the course."), 0, 0, 0.02f },
		{ TEXT("The school on Mill Road"), TEXT("Our class counted the birds on your course for a project. We counted 61, but Tyler counted one twice.\n\nThe class voted to give you the money from our bake sale."), 35, 0, 0.0f },
		{ TEXT("Hattie"), TEXT("I sat on the bench by the first tee for two hours yesterday and did not play a single shot. It was the best round of golf I have had in years."), 0, 0, 0.02f },
		{ TEXT("Omar"), TEXT("I fix clocks. The one in your lobby is four minutes slow, but it suits the place, so I left it alone.\n\nI enclose what I would have charged you."), 45, 0, 0.0f },
		{ TEXT("Pinecrest Golf Club"), TEXT("Several of our members have asked for a day off to play at your course. We said no. They went anyway.\n\nWe would like to know what you put on your greens."), 0, 0, 0.03f },
		{ TEXT("June"), TEXT("I brought my grandfather's old greens mower down from the attic. It does not run, but he would have wanted you to know it was there.\n\nHe always said a course is only as good as the person who gets up for it. You get up for it."), 100, 0, 0.02f },
		{ TEXT("Clyde"), TEXT("No news. I just like getting letters, so I thought you might too."), 0, 0, 0.01f },
		{ TEXT("Green Acres Seed"), TEXT("Another sample for our favorite customer. This batch is milder. We heard about the last one."), 0, 5, 0.0f },
		{ TEXT("Rosa"), TEXT("He hit another one into the pond. He is very proud. Here is something for the fish."), 20, 0, 0.0f },
		{ TEXT("Agnes"), TEXT("The flowers were lovely again this week. Keep the change."), 25, 0, 0.0f },
		{ TEXT("Walter"), TEXT("It was a 9. She will not let me forget it. See you Saturday."), 0, 0, 0.01f },
	};
}

int32 UExtrasSystem::GetRentalIncome(int32 guests) const
{
	return FMath::Min(clubCarts * GetRidesPerCart(), FMath::RoundToInt(guests * rideShare * 0.5f)) * rentalPrice;
}

int32 UExtrasSystem::GetRidesPerCart() const
{
	const UMachineSystem* machines = GetGameInstance()->GetSubsystem<UMachineSystem>();
	return ridesPerCart + (machines && machines->HasUpgrade(TEXT("CartReturn")) ? 2 : 0);
}

int32 UExtrasSystem::SellBuckets(int32 wanted)
{
	const int32 sold = FMath::Clamp(wanted, 0, GetBucketsReady());
	rangeBalls += sold * ballsPerBucket;
	return sold;
}

bool UExtrasSystem::AddClubCart()
{
	if (clubCarts >= maxClubCarts)
	{
		return false;
	}
	++clubCarts;
	return true;
}

int32 UExtrasSystem::GetSnackIncome(int32 guests) const
{
	const UMachineSystem* machines = GetGameInstance()->GetSubsystem<UMachineSystem>();
	const UStaffSystem* staff = GetGameInstance()->GetSubsystem<UStaffSystem>();
	return machines && staff && machines->IsOwned(EGolfMachine::SnackCart)
		? FMath::RoundToInt(guests * snackPerGuest * FMath::Min(staff->GetRoleStrength(EStaffRole::SnackCart), 1.5f)) : 0;
}

void UExtrasSystem::SellSnacks(int32 amount)
{
	soldToday += amount;
	if (UCourseManager* course = GetGameInstance()->GetSubsystem<UCourseManager>())
	{
		course->AddCash(amount);
	}
}

bool UExtrasSystem::HasMailbox() const
{
	const UCourseManager* course = GetGameInstance()->GetSubsystem<UCourseManager>();
	return course && course->GetRestoredCount() >= mailRestored;
}

bool UExtrasSystem::HasLetter() const
{
	const UDayCycleSubsystem* dayCycle = GetGameInstance()->GetSubsystem<UDayCycleSubsystem>();
	const int32 day = dayCycle ? dayCycle->GetCurrentDay() : 1;
	// Every morning while there is a story to tell, every third one after that.
	const int32 pause = lettersRead < storyLetters ? 1 : 3;
	return HasMailbox() && (lastLetterDay == 0 || day >= lastLetterDay + pause);
}

UExtrasSystem::FLetter UExtrasSystem::OpenLetter()
{
	FLetter letter;
	if (!HasLetter())
	{
		return letter;
	}
	constexpr int32 count = UE_ARRAY_COUNT(mailLetters);
	const FLetterText& text = mailLetters[lettersRead < count ? lettersRead : storyLetters + (lettersRead - count) % (count - storyLetters)];
	letter = { text.from, text.words, text.cash, text.compost, text.reputation };
	++lettersRead;
	const UDayCycleSubsystem* dayCycle = GetGameInstance()->GetSubsystem<UDayCycleSubsystem>();
	lastLetterDay = dayCycle ? dayCycle->GetCurrentDay() : 1;
	if (letter.cash > 0)
	{
		GetGameInstance()->GetSubsystem<UCourseManager>()->AddCash(letter.cash);
	}
	if (letter.compost > 0)
	{
		GetGameInstance()->GetSubsystem<UGardenSystem>()->AddCompost(letter.compost);
	}
	if (letter.reputation > 0.0f)
	{
		GetGameInstance()->GetSubsystem<UGuestSystem>()->AddReputation(letter.reputation);
	}
	return letter;
}

UExtrasSystem::FCatch UExtrasSystem::Catch()
{
	caught.SetNumZeroed(fishKinds);
	biggest.SetNumZeroed(fishKinds);
	++bitesToday;
	FCatch result;
	float roll = FMath::FRand();
	while (result.kind < fishKinds - 1 && roll > fish[result.kind].share)
	{
		roll -= fish[result.kind].share;
		++result.kind;
	}
	const FFish& one = fish[result.kind];
	const float size = (FMath::FRand() + FMath::FRand()) * 0.5f;   // big ones and small ones are rare
	result.inches = FMath::RoundToFloat(FMath::Lerp(one.smallest, one.biggest, size) * 10.0f) * 0.1f;
	result.cash = one.price > 0 ? FMath::Max(1, FMath::RoundToInt(one.price * FMath::Lerp(0.6f, 1.4f, size))) : 0;
	result.isRecord = caught[result.kind] > 0 && result.inches > biggest[result.kind];
	++caught[result.kind];
	biggest[result.kind] = FMath::Max(biggest[result.kind], result.inches);
	if (result.cash > 0)
	{
		GetGameInstance()->GetSubsystem<UCourseManager>()->AddCash(result.cash);
	}
	else
	{
		GetGameInstance()->GetSubsystem<UGuestSystem>()->AddReputation(0.02f);
	}
	return result;
}

void UExtrasSystem::FinishReport(FDayReport& report)
{
	report.cartIncome = GetRentalIncome(report.guests);
	report.snackIncome = GetSnackIncome(report.guests);
	report.snacksSold = soldToday;

	const UMachineSystem* machines = GetGameInstance()->GetSubsystem<UMachineSystem>();
	if (machines && machines->HasUpgrade(TEXT("DrivingRange")))
	{
		const int32 wanted = UGuestSystem::GetBucketsWanted(report.guests, machines->HasUpgrade(TEXT("RangeBays")));
		const int32 sold = SellBuckets(wanted);
		report.rangeIncome = sold * bucketPrice;
		if (sold < wanted)
		{
			report.news.Add(FString::Printf(TEXT("The range ran out of balls. %d more buckets could have been sold"), wanted - sold));
		}
		// Somebody hired for the cart leaves the grass clean. By hand it is only a few buckets.
		const UStaffSystem* staff = GetGameInstance()->GetSubsystem<UStaffSystem>();
		const bool isPicked = staff && machines->IsOwned(EGolfMachine::RangeCart) && staff->GetRoleStrength(EStaffRole::RangePicker) > 0.0f;
		PickRangeBalls(isPicked ? ballStock : bucketsByHand * ballsPerBucket);
		report.rangeBalls = rangeBalls;
	}
}

void UExtrasSystem::StartDay()
{
	soldToday = 0;
	bitesToday = 0;
}

void UExtrasSystem::ResetToNewGame()
{
	clubCarts = 0;
	soldToday = 0;
	rangeBalls = 0;
	lettersRead = 0;
	lastLetterDay = 0;
	bitesToday = 0;
	caught.Init(0, fishKinds);
	biggest.Init(0.0f, fishKinds);
}

void UExtrasSystem::WriteToSave(UGolfSaveGame& save) const
{
	save.clubCarts = clubCarts;
	save.snacksSoldToday = soldToday;
	save.rangeBalls = rangeBalls;
	save.lettersRead = lettersRead;
	save.lastLetterDay = lastLetterDay;
	save.bitesToday = bitesToday;
	save.fishCaught = caught;
	save.fishBiggest = biggest;
}

void UExtrasSystem::ReadFromSave(const UGolfSaveGame& save)
{
	clubCarts = save.clubCarts;
	soldToday = save.snacksSoldToday;
	rangeBalls = save.rangeBalls;
	lettersRead = save.lettersRead;
	lastLetterDay = save.lastLetterDay;
	bitesToday = save.bitesToday;
	caught = save.fishCaught;
	caught.SetNumZeroed(fishKinds);
	biggest = save.fishBiggest;
	biggest.SetNumZeroed(fishKinds);
}
