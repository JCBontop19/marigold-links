// GuestGolfer.h
// One visible person. A guest walks a GolferPath with a bag, stops to swing on the tee, the fairway
// and the green, then leaves. Staff rake, mow or stand at their post. Others practice on the range.
// UPeopleSystem decides who they are and what they wear, and remembers golfers who come back.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "World/MachineModel.h"
#include "GuestGolfer.generated.h"

class AGolferPath;
class UAnimSequence;
class UPersonAnim;
class USkeletalMeshComponent;
class UStaticMeshComponent;
struct FPersonLook;

UCLASS(Blueprintable)
class GOLFGAME_API AGuestGolfer : public AActor
{
	GENERATED_BODY()

public:
	AGuestGolfer();

	virtual void Tick(float deltaTime) override;

	// Starts walking. sideOffsetCm keeps members of a group side by side.
	void StartRound(AGolferPath* inPath, float sideOffsetCm, float startDelay);

	// A groundskeeper: walks the hole back and forth with a rake and stops to work.
	void StartWork(AGolferPath* inPath, const FString& staffName, bool hasMower = false);

	// Clubhouse staff: stands at one place.
	void StartPost(const FString& staffName);

	// Hits balls from a stall on the range, or putts at a pin on the putting green, for a while.
	// ballSpot is where the ball lies, target is what they aim at.
	void StartPractice(const FVector& ballSpot, const FVector& target, bool isPutting, float seconds);

	// Rides in a rented cart. shots are distances along the path where the ball lies.
	void StartRide(AActor* cart, const FVector& inSeat, bool isDriver, AGolferPath* inPath, const TArray<float>& shots, float sideOffsetCm);

	// The cart has stopped beside this shot: walk over, play it, and come back.
	void HopOut(int32 shot);
	bool IsSeated() const { return ride == ERide::Seated; }

	// Drives the snack cart.
	void StartDriving(AActor* cart, const FVector& inSeat, const FString& staffName);

	// Stands where it was put and does one movement over and over (golf.People, for checking clothes).
	void StartPosing(const FPersonLook& look, int32 move);

	// Guests only, once a round. Returns what they paid, 0 if they already have something.
	int32 BuySnack();
	bool WantsSnack() const { return !isWorker && !hasSnack && swingTime < 0.0f; }

	// The course has closed: stop playing and walk off quickly.
	void HurryUp() { isHurrying = true; }

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Golfer")
	float walkSpeedCm = 150.0f;

	// Landscape height under a point. False if there is no landscape there.
	static bool FindGround(const UWorld* world, const FVector& location, float& outZ);

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Golfer")
	TObjectPtr<USkeletalMeshComponent> person;

	// The bag on the ground while they play.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Golfer")
	TObjectPtr<UStaticMeshComponent> gear;

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type reason) override;

private:
	enum class EMove : uint8 { Swing, Putt, Walk, Idle, Hips, Cheer, Sad, Rake, Carry, Push, Sit, Drive, Ready, Count };
	enum class ERide : uint8 { None, Seated, ToBall, Playing, ToCart };

	void Play(EMove move, float fadeSeconds = 0.3f);
	void Stand();   // one of the two ways to stand around
	UPersonAnim* GetAnim() const;

	void PlaceOnPath(float deltaTime);

	// A stranger or a guest from another day, or somebody who works here.
	void DressGuest();
	void DressStaff(const FString& staffName);
	void Dress(const FPersonLook& look, bool isStaff);
	void ShowPart(FName slot, bool isShown);
	class UPeopleSystem* GetPeople() const;
	int32 guestNumber = 0;   // 0 = works here
	FString uniformName;     // whose uniform, to change its color later

	// What is in their hands and on their back.
	void Hold(FName item, bool hasBagOnBack);
	void SetDownBag();

	void TickRound(float deltaTime);
	void TickRide(float deltaTime);
	bool WalkTo(const FVector& target, float deltaTime);   // true once there
	void TakeSeat();
	void TickWork(float deltaTime);
	void PlaceMower(float deltaTime);   // on its own wheels, with the handle in their hands
	void TickPractice(float deltaTime);

	// One shot from address to finish. True once it is over.
	bool TickSwing(float deltaTime, bool isPutt, bool isDrive);
	void BeginSwing(bool isPutt);
	void React();

	// Says something about the hole, when the player is close enough to read it.
	void SayThought();
	void Say(const FString& words);

	// The ball leaves the club and lands near the next stop (a setting turns this off).
	void ShowBall(bool isPutt);
	void HitBall(bool isPutt);
	void TickBall(float deltaTime);
	bool IsNearPlayer(float distanceCm) const;
	void StepAroundSand(float deltaTime);
	void FindMowingLane();

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> ball;
	FVector ballFrom = FVector::ZeroVector;
	FVector ballTo = FVector::ZeroVector;
	float ballTime = -1.0f;
	float ballSeconds = 1.0f;
	float ballHeight = 0.0f;

	// Empty for somebody who has not been here before.
	FString regularName;

	TWeakObjectPtr<AGolferPath> path;
	TArray<float> stops;            // distances along the path where a shot is played
	int32 nextStop = 0;
	float distance = 0.0f;
	float pathLength = 0.0f;
	float sideOffset = 0.0f;
	float waitTime = 0.0f;          // standing around before or after a shot
	float swingTime = -1.0f;        // below 0 = not swinging
	float standTime = 0.0f;         // of the wait, how long they still react to the shot
	float groundTimer = 0.0f;
	float groundZ = 0.0f;
	float smoothZ = 0.0f;
	bool hasGround = false;
	bool isHurrying = false;
	bool isWorker = false;
	bool isPushing = false;   // with a mower instead of a rake
	TArray<FMachinePart> mowerParts;
	UPROPERTY()
	TObjectPtr<USceneComponent> mowerRoot;
	float mowerPitch = 0.0f;
	float mowerRoll = 0.0f;
	float walkDirection = 1.0f;
	float workFrom = 0.0f;      // staff go up and down between these
	float workTo = 0.0f;
	float detour = 0.0f;        // extra steps aside, round a bunker
	float detourWanted = 0.0f;
	float detourTimer = 0.0f;
	float workTime = 0.0f;

	UPROPERTY()
	TArray<TObjectPtr<UAnimSequence>> moves;
	float walkRate = 1.0f;
	bool isDressed = false;
	FName heldItem;
	bool hasBag = false;
	bool isPracticing = false;
	bool isPosing = false;

	ERide ride = ERide::None;
	bool isDriving = false;
	bool hasSnack = false;
	FVector seat = FVector::ZeroVector;
	TWeakObjectPtr<AActor> cartActor;
	bool isPuttPractice = false;
	float practiceLeft = 0.0f;
	double floorZ = -1.0e9;   // the deck of a range bay, above the ground
	FVector aim = FVector::ZeroVector;

	UPROPERTY()
	TObjectPtr<class UWidgetComponent> bubble;
	float bubbleTime = 0.0f;
};
