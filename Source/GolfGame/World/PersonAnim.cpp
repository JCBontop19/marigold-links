// PersonAnim.cpp

#include "World/PersonAnim.h"
#include "Animation/AnimationPoseData.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimNodeBase.h"
#include "Animation/AnimSequence.h"
#include "AnimationRuntime.h"

namespace
{
	// Runs on the animation thread, with its own copy of what to play.
	struct FPersonAnimProxy : public FAnimInstanceProxy
	{
		explicit FPersonAnimProxy(UAnimInstance* instance) : FAnimInstanceProxy(instance) {}

		virtual void PreUpdate(UAnimInstance* instance, float deltaSeconds) override
		{
			FAnimInstanceProxy::PreUpdate(instance, deltaSeconds);
			const UPersonAnim* person = CastChecked<UPersonAnim>(instance);
			now = person->now;
			before = person->before;
			nowTime = person->nowTime;
			beforeTime = person->beforeTime;
			fade = person->fade;
			isLooping = person->isLoopingNow;
		}

		virtual bool Evaluate(FPoseContext& output) override
		{
			if (!now)
			{
				output.ResetToRefPose();
				return true;
			}
			FAnimationPoseData pose(output);
			now->GetAnimationPose(pose, FAnimExtractContext(static_cast<double>(nowTime), false, {}, isLooping));
			if (before && fade < 1.0f)
			{
				FPoseContext other(output);
				FAnimationPoseData otherPose(other);
				before->GetAnimationPose(otherPose, FAnimExtractContext(static_cast<double>(beforeTime), false, {}, false));
				FAnimationRuntime::BlendTwoPosesTogetherInPlace(pose, otherPose, FMath::SmoothStep(0.0f, 1.0f, fade));
			}
			return true;
		}

		const UAnimSequence* now = nullptr;
		const UAnimSequence* before = nullptr;
		float nowTime = 0.0f;
		float beforeTime = 0.0f;
		float fade = 1.0f;
		bool isLooping = true;
	};
}

FAnimInstanceProxy* UPersonAnim::CreateAnimInstanceProxy()
{
	return new FPersonAnimProxy(this);
}

void UPersonAnim::Play(UAnimSequence* sequence, bool isLooping, float fadeSeconds, float startAt)
{
	if (!sequence || sequence == now)
	{
		return;
	}
	before = now;
	beforeTime = nowTime;
	now = sequence;
	nowTime = startAt;
	isLoopingNow = isLooping;
	fadeLength = FMath::Max(0.01f, fadeSeconds);
	fade = before ? 0.0f : 1.0f;
}

void UPersonAnim::Advance(float deltaTime, float rate)
{
	if (!now)
	{
		return;
	}
	const float length = now->GetPlayLength();
	nowTime += deltaTime * rate;
	nowTime = nowTime < 0.0f && isLoopingNow ? nowTime + length : nowTime;   // walking backwards
	nowTime = isLoopingNow ? FMath::Fmod(nowTime, length) : FMath::Min(nowTime, length);
	fade = FMath::Min(1.0f, fade + deltaTime / fadeLength);
}
