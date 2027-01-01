// GolfControls.cpp

#include "UI/GolfControls.h"
#include "UI/ControlsPanel.h"
#include "UI/GolfPrefs.h"
#include "UI/GolfSettingsPanel.h"
#include "UI/GolfUIManager.h"
#include "UI/SaveSlotsPanel.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Input/Events.h"
#include "Layout/WidgetPath.h"
#include "Misc/ConfigCacheIni.h"
#include "UObject/UObjectIterator.h"
#include "Widgets/SWindow.h"

namespace
{
	const TCHAR* const keySection = TEXT("GolfGame.Keys");
	constexpr float stickDeadZone = 0.22f;
	constexpr float pointerSpeed = 1500.0f;       // pixels a second on a 1080p screen, stick all the way over

	const TCHAR* PadName(const FKey& key)
	{
		if (key == EKeys::Gamepad_FaceButton_Bottom) { return TEXT("A"); }
		if (key == EKeys::Gamepad_FaceButton_Right) { return TEXT("B"); }
		if (key == EKeys::Gamepad_FaceButton_Left) { return TEXT("X"); }
		if (key == EKeys::Gamepad_FaceButton_Top) { return TEXT("Y"); }
		if (key == EKeys::Gamepad_LeftShoulder) { return TEXT("LB"); }
		if (key == EKeys::Gamepad_RightShoulder) { return TEXT("RB"); }
		if (key == EKeys::Gamepad_LeftTrigger) { return TEXT("LT"); }
		if (key == EKeys::Gamepad_RightTrigger) { return TEXT("RT"); }
		if (key == EKeys::Gamepad_LeftThumbstick) { return TEXT("L3"); }
		if (key == EKeys::Gamepad_Special_Left) { return TEXT("View"); }
		if (key == EKeys::Gamepad_Special_Right) { return TEXT("Menu"); }
		if (key == EKeys::Gamepad_DPad_Up) { return TEXT("Up"); }
		if (key == EKeys::Gamepad_DPad_Down) { return TEXT("Down"); }
		if (key == EKeys::Gamepad_DPad_Left) { return TEXT("Left"); }
		if (key == EKeys::Gamepad_DPad_Right) { return TEXT("Right"); }
		return TEXT("");
	}
}

// ---------------------------------------------------------------- What arrives from the player

class FGolfInputProcessor : public IInputProcessor
{
public:
	explicit FGolfInputProcessor(UGolfControls* inControls) : controls(inControls) {}

	virtual const TCHAR* GetDebugName() const override { return TEXT("GolfControls"); }

	virtual void Tick(const float deltaTime, FSlateApplication& slate, TSharedRef<ICursor> cursor) override
	{
		UGolfControls* owner = controls.Get();
		if (!owner)
		{
			return;
		}
		sinceMoved += deltaTime;
		const bool isInMenu = owner->IsInMenu();
		if (isInMenu != wasInMenu)
		{
			// Nothing stays pressed on the other side of a menu.
			wasInMenu = isInMenu;
			ReleaseAll(slate);
			sinceOpened = 0.0f;
			hasLanded = false;
		}
		if (!isInMenu || !owner->IsUsingPad())
		{
			left = right = FVector2D::ZeroVector;
			return;
		}

		slate.UsePlatformCursorForCursorUser(true);   // other listeners hide it as soon as they see a controller

		// Start on a button, once the menu has been laid out.
		sinceOpened += deltaTime;
		if (!hasLanded && sinceOpened > 0.12f)
		{
			hasLanded = true;
			JumpTo(slate, FVector2D::ZeroVector);
		}

		const float scale = GetWindowRect(slate).GetSize().Y / 1080.0f;
		if (left.Size() > stickDeadZone)
		{
			const double amount = (FMath::Min(left.Size(), 1.0) - stickDeadZone) / (1.0 - stickDeadZone);
			const float slow = IsOverButton(slate) ? 0.55f : 1.0f;   // easier to stop on
			const FVector2D way = left.GetSafeNormal() * FVector2D(1.0, -1.0);
			MovePointer(slate, GetPlace(slate) + rest + way * FMath::Square(amount) * pointerSpeed * scale * slow * deltaTime);
		}
		if (FMath::Abs(right.Y) > stickDeadZone)
		{
			scroll += right.Y * deltaTime * 9.0;
			if (FMath::Abs(scroll) >= 0.25)
			{
				Wheel(slate, scroll);
				scroll = 0.0;
			}
		}
	}

	virtual bool HandleKeyDownEvent(FSlateApplication& slate, const FKeyEvent& event) override
	{
		UGolfControls* owner = controls.Get();
		if (isSending || !owner)
		{
			return false;
		}
		const FKey key = event.GetKey();
		const bool isPad = key.IsGamepadKey();
		owner->SetUsingPad(isPad);
		if (owner->IsWaiting())
		{
			if (key == EKeys::Escape || isPad)
			{
				owner->TakeWaiting(EKeys::Invalid);
			}
			else
			{
				owner->TakeWaiting(key);
			}
			swallowUp.Add(key);
			return true;
		}
		if (owner->IsInMenu())
		{
			return isPad ? PressInMenu(slate, key, event.IsRepeat()) : key == EKeys::Escape && !GIsEditor && owner->GoBack();
		}

		if (held.Contains(key))
		{
			return true;   // the system repeats keys that are held down
		}
		FKey game = EKeys::Invalid;
		if (isPad)
		{
			for (const FGolfControl& control : UGolfControls::GetAll())
			{
				game = control.pad == key ? control.game : game;
			}
			if (!game.IsValid())
			{
				return false;
			}
		}
		else
		{
			// Escape pauses too. In the editor it ends the play session, so there it is left alone.
			game = key == EKeys::Escape && !GIsEditor ? FKey(EKeys::P) : owner->GetGameKey(key);
			if (game == key)
			{
				return false;
			}
		}
		if (game.IsValid())
		{
			held.Add(key, game);
			Send(slate, game, true);
		}
		return true;
	}

	virtual bool HandleKeyUpEvent(FSlateApplication& slate, const FKeyEvent& event) override
	{
		if (isSending)
		{
			return false;
		}
		const FKey key = event.GetKey();
		if (swallowUp.Remove(key) > 0)
		{
			return true;
		}
		FKey game;
		if (held.RemoveAndCopyValue(key, game))
		{
			Send(slate, game, false);
			return true;
		}
		return false;
	}

	virtual bool HandleAnalogInputEvent(FSlateApplication& slate, const FAnalogInputEvent& event) override
	{
		UGolfControls* owner = controls.Get();
		if (!owner)
		{
			return false;
		}
		const FKey key = event.GetKey();
		const double value = event.GetAnalogValue();
		const bool isStick = key == EKeys::Gamepad_LeftX || key == EKeys::Gamepad_LeftY || key == EKeys::Gamepad_RightX || key == EKeys::Gamepad_RightY;
		if (isStick && FMath::Abs(value) > 0.35)
		{
			owner->SetUsingPad(true);
		}
		if (!owner->IsInMenu())
		{
			return false;
		}
		if (key == EKeys::Gamepad_LeftX) { left.X = value; }
		if (key == EKeys::Gamepad_LeftY) { left.Y = value; }
		if (key == EKeys::Gamepad_RightX) { right.X = value; }
		if (key == EKeys::Gamepad_RightY) { right.Y = value; }
		return isStick;
	}

	virtual bool HandleMouseMoveEvent(FSlateApplication& slate, const FPointerEvent& event) override
	{
		if (!isSending && !event.IsTouchEvent())
		{
			pointer = event.GetScreenSpacePosition();
			hasPlace = true;
		}
		// Moving the pointer ourselves comes back as a mouse move a moment later.
		UGolfControls* owner = controls.Get();
		if (owner && !isSending && sinceMoved > 0.2f && event.GetCursorDelta().SizeSquared() > 9.0)
		{
			owner->SetUsingPad(false);
		}
		return false;
	}

	void ReleaseAll(FSlateApplication& slate)
	{
		const TMap<FKey, FKey> old = MoveTemp(held);
		held.Reset();
		for (const TPair<FKey, FKey>& pair : old)
		{
			Send(slate, pair.Value, false);
			swallowUp.Add(pair.Key);
		}
	}

private:
	bool PressInMenu(FSlateApplication& slate, const FKey& key, bool isRepeat)
	{
		UGolfControls* owner = controls.Get();
		if (key == EKeys::Gamepad_FaceButton_Bottom)
		{
			if (!isRepeat && !held.Contains(key))
			{
				held.Add(key, EKeys::LeftMouseButton);
				Send(slate, EKeys::LeftMouseButton, true);
			}
			return true;
		}
		if (key == EKeys::Gamepad_FaceButton_Right || key == EKeys::Gamepad_Special_Right)
		{
			if (!isRepeat)
			{
				owner->GoBack();
			}
			return true;
		}
		// The stick sends these too. It already moves the pointer.
		if (key == EKeys::Gamepad_DPad_Up) { JumpTo(slate, FVector2D(0.0, -1.0)); return true; }
		if (key == EKeys::Gamepad_DPad_Down) { JumpTo(slate, FVector2D(0.0, 1.0)); return true; }
		if (key == EKeys::Gamepad_DPad_Left) { JumpTo(slate, FVector2D(-1.0, 0.0)); return true; }
		if (key == EKeys::Gamepad_DPad_Right) { JumpTo(slate, FVector2D(1.0, 0.0)); return true; }
		if (key == EKeys::Gamepad_LeftShoulder) { Wheel(slate, 3.0); return true; }
		if (key == EKeys::Gamepad_RightShoulder) { Wheel(slate, -3.0); return true; }
		return true;   // the rest would only confuse the buttons
	}

	void Send(FSlateApplication& slate, const FKey& game, bool isDown)
	{
		const TGuardValue<bool> guard(isSending, true);
		if (game == EKeys::MouseScrollUp || game == EKeys::MouseScrollDown)
		{
			if (isDown)
			{
				Wheel(slate, game == EKeys::MouseScrollUp ? 1.0 : -1.0);
			}
			return;
		}
		if (game.IsMouseButton())
		{
			const FVector2D place = GetPlace(slate);
			TSet<FKey> pressed = slate.GetPressedMouseButtons();
			isDown ? pressed.Add(game) : FSetElementId();
			if (!isDown)
			{
				pressed.Remove(game);
			}
			const FPointerEvent event(0, FSlateApplicationBase::CursorPointerIndex, place, place, pressed, game, 0.0f, slate.GetModifierKeys());
			if (isDown)
			{
				const TSharedPtr<SWindow> window = slate.GetActiveTopLevelWindow();
				slate.ProcessMouseButtonDownEvent(window.IsValid() ? window->GetNativeWindow() : TSharedPtr<FGenericWindow>(), event);
			}
			else
			{
				slate.ProcessMouseButtonUpEvent(event);
			}
			return;
		}
		const uint32* code = nullptr;
		const uint32* character = nullptr;
		FInputKeyManager::Get().GetCodesFromKey(game, code, character);
		const FKeyEvent event(game, slate.GetModifierKeys(), 0u, false, character ? *character : 0u, code ? *code : 0u);
		if (isDown)
		{
			slate.ProcessKeyDownEvent(event);
		}
		else
		{
			slate.ProcessKeyUpEvent(event);
		}
	}

	void Wheel(FSlateApplication& slate, double amount)
	{
		const TGuardValue<bool> guard(isSending, true);
		const FVector2D place = GetPlace(slate);
		const FPointerEvent event(0, FSlateApplicationBase::CursorPointerIndex, place, place, slate.GetPressedMouseButtons(),
			amount > 0.0 ? EKeys::MouseScrollUp : EKeys::MouseScrollDown, static_cast<float>(amount), slate.GetModifierKeys());
		slate.ProcessMouseWheelOrGestureEvent(event, nullptr);
	}

	static FBox2D GetWindowRect(FSlateApplication& slate)
	{
		const TSharedPtr<SWindow> window = slate.GetActiveTopLevelWindow();
		if (!window.IsValid())
		{
			return FBox2D(FVector2D::ZeroVector, FVector2D(1920.0, 1080.0));
		}
		const FSlateRect rect = window->GetClientRectInScreen();
		return FBox2D(FVector2D(rect.Left, rect.Top), FVector2D(rect.Right, rect.Bottom));
	}

	// Where the pointer is. Slate itself forgets for a moment whenever the player changes to the controller.
	FVector2D GetPlace(FSlateApplication& slate) const
	{
		return hasPlace ? pointer : GetWindowRect(slate).GetCenter();
	}

	void MovePointer(FSlateApplication& slate, const FVector2D& wanted)
	{
		const FBox2D window = GetWindowRect(slate);
		const FVector2D target(FMath::Clamp(wanted.X, window.Min.X + 4.0, window.Max.X - 4.0), FMath::Clamp(wanted.Y, window.Min.Y + 4.0, window.Max.Y - 4.0));
		const FVector2D before = GetPlace(slate);
		const FVector2D after(FMath::RoundToDouble(target.X), FMath::RoundToDouble(target.Y));
		rest = target - after;   // slow moves are less than a pixel at a time
		if (after.Equals(before, 0.5))
		{
			return;
		}
		sinceMoved = 0.0f;
		pointer = after;
		hasPlace = true;
		slate.UsePlatformCursorForCursorUser(true);
		const TGuardValue<bool> guard(isSending, true);
		slate.SetCursorPos(after);
		const FPointerEvent event(0, FSlateApplicationBase::CursorPointerIndex, after, before, slate.GetPressedMouseButtons(), EKeys::Invalid, 0.0f, slate.GetModifierKeys());
		slate.ProcessMouseMoveEvent(event);
	}

	// Every button that can really be pressed right now: on screen, switched on, and not under another menu.
	TArray<FVector2D> FindButtons(FSlateApplication& slate) const
	{
		TArray<FVector2D> places;
		const UGolfControls* owner = controls.Get();
		const UWorld* world = owner ? owner->GetGameInstance()->GetWorld() : nullptr;
		const TArray<TSharedRef<SWindow>> windows = slate.GetInteractiveTopLevelWindows();
		const FBox2D screen = GetWindowRect(slate);
		for (TObjectIterator<UButton> it; it; ++it)
		{
			const TSharedPtr<SWidget> widget = it->GetWorld() == world && it->GetIsEnabled() ? it->GetCachedWidget() : nullptr;
			if (!widget.IsValid())
			{
				continue;
			}
			const FGeometry& geometry = widget->GetTickSpaceGeometry();
			const FVector2D size(geometry.GetAbsoluteSize());
			const FVector2D middle = FVector2D(geometry.GetAbsolutePosition()) + size * 0.5;
			if (size.X < 4.0 || size.Y < 4.0 || !screen.IsInside(middle))
			{
				continue;
			}
			const FWidgetPath path = slate.LocateWindowUnderMouse(middle, windows, false, 0);
			if (path.IsValid() && path.ContainsWidget(widget.Get()))
			{
				places.Add(middle);
			}
		}
		return places;
	}

	bool IsOverButton(FSlateApplication& slate) const
	{
		const FWidgetPath path = slate.LocateWindowUnderMouse(GetPlace(slate), slate.GetInteractiveTopLevelWindows(), false, 0);
		for (int32 i = 0; path.IsValid() && i < path.Widgets.Num(); ++i)
		{
			if (path.Widgets[i].Widget->GetType() == TEXT("SButton") || path.Widgets[i].Widget->GetType() == TEXT("SSlider"))
			{
				return true;
			}
		}
		return false;
	}

	// The nearest button that way. No direction: the first one from the top.
	void JumpTo(FSlateApplication& slate, const FVector2D& way)
	{
		const FVector2D here = GetPlace(slate);
		double best = TNumericLimits<double>::Max();
		FVector2D target = here;
		for (const FVector2D& place : FindButtons(slate))
		{
			const FVector2D offset = place - here;
			const double ahead = FVector2D::DotProduct(offset, way);
			if (!way.IsZero() && ahead < 8.0)
			{
				continue;
			}
			// Straight ahead counts for more than close but off to the side.
			const double score = way.IsZero() ? place.Y * 4.0 + place.X : ahead + FMath::Abs(FVector2D::CrossProduct(offset, way)) * 2.2;
			if (score < best)
			{
				best = score;
				target = place;
			}
		}
		rest = FVector2D::ZeroVector;
		MovePointer(slate, target);
	}

	TWeakObjectPtr<UGolfControls> controls;
	TMap<FKey, FKey> held;        // what is down, and what the game was told
	TSet<FKey> swallowUp;         // pressed for something else, so the game must not hear them let go
	FVector2D left = FVector2D::ZeroVector;
	FVector2D right = FVector2D::ZeroVector;
	FVector2D rest = FVector2D::ZeroVector;
	FVector2D pointer = FVector2D::ZeroVector;
	bool hasPlace = false;
	double scroll = 0.0;
	float sinceMoved = 1.0f;
	float sinceOpened = 0.0f;
	bool hasLanded = false;
	bool wasInMenu = false;
	bool isSending = false;
};

// ---------------------------------------------------------------- The list

const TArray<FGolfControl>& UGolfControls::GetAll()
{
	static const TArray<FGolfControl> all =
	{
		{ TEXT("Walk forward"), EKeys::W, EKeys::Invalid, true },
		{ TEXT("Walk back"), EKeys::S, EKeys::Invalid, true },
		{ TEXT("Walk left"), EKeys::A, EKeys::Invalid, true },
		{ TEXT("Walk right"), EKeys::D, EKeys::Invalid, true },
		{ TEXT("Jump"), EKeys::SpaceBar, EKeys::Invalid, true },   // A on a controller, set up in the input mapping
		{ TEXT("Do things, take, climb on"), EKeys::E, EKeys::Gamepad_FaceButton_Left, true },
		{ TEXT("Mow, put down, take a photo"), EKeys::LeftMouseButton, EKeys::Gamepad_RightTrigger, false },
		{ TEXT("Put back"), EKeys::Q, EKeys::Gamepad_FaceButton_Right, true },
		{ TEXT("Turn, or call the mower"), EKeys::R, EKeys::Gamepad_LeftShoulder, true },
		{ TEXT("Sell what you hold"), EKeys::X, EKeys::Gamepad_DPad_Down, true },
		{ TEXT("Sell snacks"), EKeys::F, EKeys::Gamepad_FaceButton_Top, true },
		{ TEXT("See yourself"), EKeys::V, EKeys::Gamepad_RightThumbstick, true },
		{ TEXT("Course map"), EKeys::M, EKeys::Gamepad_Special_Left, true },
		{ TEXT("Garden catalogue"), EKeys::B, EKeys::Gamepad_DPad_Left, true },
		{ TEXT("Photo mode, or change color"), EKeys::C, EKeys::Gamepad_DPad_Up, true },
		{ TEXT("Fly faster in photo mode"), EKeys::LeftShift, EKeys::Gamepad_LeftThumbstick, true },
		{ TEXT("Zoom in, or turn a little"), EKeys::MouseScrollUp, EKeys::Gamepad_RightShoulder, false },
		{ TEXT("Zoom out"), EKeys::MouseScrollDown, EKeys::Gamepad_DPad_Right, false },
		{ TEXT("Pause"), EKeys::P, EKeys::Gamepad_Special_Right, true },
	};
	return all;
}

UGolfControls* UGolfControls::Get(const UObject* object)
{
	const UWorld* world = object ? object->GetWorld() : nullptr;
	return world && world->GetGameInstance() ? world->GetGameInstance()->GetSubsystem<UGolfControls>() : nullptr;
}

void UGolfControls::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Load();
	if (FSlateApplication::IsInitialized())
	{
		processor = MakeShared<FGolfInputProcessor>(this);
		FSlateApplication::Get().RegisterInputPreProcessor(processor);
	}
}

void UGolfControls::Deinitialize()
{
	if (processor.IsValid() && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().UnregisterInputPreProcessor(processor);
	}
	processor.Reset();
	Super::Deinitialize();
}

void UGolfControls::Load()
{
	keys.Reset();
	for (const FGolfControl& control : GetAll())
	{
		FString saved;
		FKey key = control.game;
		if (control.canChange && GConfig && GConfig->GetString(keySection, *control.game.ToString(), saved, GGameUserSettingsIni) && FKey(*saved).IsValid())
		{
			key = FKey(*saved);
		}
		keys.Add(key);
	}
}

void UGolfControls::Save() const
{
	if (!GConfig)
	{
		return;
	}
	const TArray<FGolfControl>& all = GetAll();
	for (int32 i = 0; i < all.Num(); ++i)
	{
		if (all[i].canChange)
		{
			GConfig->SetString(keySection, *all[i].game.ToString(), *keys[i].ToString(), GGameUserSettingsIni);
		}
	}
	GConfig->Flush(false, GGameUserSettingsIni);
}

FKey UGolfControls::GetKey(const FKey& game) const
{
	const int32 i = GetAll().IndexOfByPredicate([&game](const FGolfControl& control) { return control.game == game; });
	return keys.IsValidIndex(i) ? keys[i] : game;
}

FKey UGolfControls::GetGameKey(const FKey& pressed) const
{
	const int32 i = keys.IndexOfByKey(pressed);
	if (i != INDEX_NONE)
	{
		return GetAll()[i].game;
	}
	// One of the game's own keys, but the player moved that somewhere else.
	return GetAll().ContainsByPredicate([&pressed](const FGolfControl& control) { return control.game == pressed; }) ? FKey(EKeys::Invalid) : pressed;
}

void UGolfControls::SetKey(int32 control, const FKey& key)
{
	const TArray<FGolfControl>& all = GetAll();
	if (!all.IsValidIndex(control) || !all[control].canChange || !key.IsValid() || key.IsGamepadKey() || key.IsMouseButton() || key == EKeys::Escape)
	{
		return;
	}
	const int32 other = keys.IndexOfByKey(key);
	if (other != INDEX_NONE)
	{
		if (!all[other].canChange)
		{
			return;
		}
		keys[other] = keys[control];
	}
	keys[control] = key;
	Save();
}

void UGolfControls::ResetKeys()
{
	const TArray<FGolfControl>& all = GetAll();
	for (int32 i = 0; i < all.Num(); ++i)
	{
		keys[i] = all[i].game;
	}
	Save();
}

bool UGolfControls::TakeWaiting(const FKey& key)
{
	if (!waiting)
	{
		return false;
	}
	const TFunction<void(const FKey&)> onKey = MoveTemp(waiting);
	waiting = nullptr;
	onKey(key);
	return true;
}

// ---------------------------------------------------------------- Words

FString UGolfControls::GetKeyName(const FKey& game) const
{
	if (isUsingPad)
	{
		if (game == EKeys::SpaceBar)
		{
			return TEXT("A");
		}
		const FGolfControl* control = GetAll().FindByPredicate([&game](const FGolfControl& each) { return each.game == game; });
		return control && control->pad.IsValid() ? FString(PadName(control->pad)) : game.GetDisplayName(false).ToString();
	}
	const FKey key = GetKey(game);
	return key == EKeys::SpaceBar ? FString(TEXT("Space")) : key.GetDisplayName(false).ToString();
}

FString UGolfControls::Describe(const FString& text) const
{
	// Keys are the single capital letters that stand alone. "A" is a word far more often than a key.
	FString result;
	const FString letters = TEXT("EQRXCFMB");
	for (int32 i = 0; i < text.Len(); ++i)
	{
		const bool isAlone = (i == 0 || !FChar::IsAlnum(text[i - 1])) && (i + 1 >= text.Len() || !FChar::IsAlnum(text[i + 1]))
			&& (i + 1 >= text.Len() || text[i + 1] != TEXT('\''));
		int32 found = INDEX_NONE;
		if (isAlone && letters.FindChar(text[i], found))
		{
			result += GetKeyName(FKey(*FString::Chr(text[i])));
		}
		else
		{
			result.AppendChar(text[i]);
		}
	}
	if (isUsingPad)
	{
		const FString mow = GetKeyName(EKeys::LeftMouseButton);
		result.ReplaceInline(TEXT("left click"), *mow, ESearchCase::CaseSensitive);
		result.ReplaceInline(TEXT("Click to"), *(mow + TEXT(" to")), ESearchCase::CaseSensitive);
	}
	return result;
}

// ---------------------------------------------------------------- Menus

bool UGolfControls::IsInMenu() const
{
	const UWorld* world = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	const APlayerController* controller = world ? world->GetFirstPlayerController() : nullptr;
	return controller && controller->bShowMouseCursor;
}

bool UGolfControls::GoBack()
{
	const UWorld* world = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	if (!world)
	{
		return false;
	}
	// The screens that open on top of a menu.
	UUserWidget* top = nullptr;
	for (TObjectIterator<UUserWidget> it; it; ++it)
	{
		if (it->GetWorld() == world && it->IsInViewport() && (it->IsA<UControlsPanel>() || (!top && (it->IsA<UGolfSettingsPanel>() || it->IsA<USaveSlotsPanel>()))))
		{
			top = *it;
		}
	}
	if (top)
	{
		FGolfPrefs::Get().Save();
		top->RemoveFromParent();
		return true;
	}
	UGolfUIManager* ui = GetGameInstance()->GetSubsystem<UGolfUIManager>();
	if (ui && ui->IsPanelOpen())
	{
		ui->CloseActivePanel();
		return true;
	}
	// The pause menu closes itself. Pressing its own button keeps everything it does there.
	for (TObjectIterator<UButton> it; it; ++it)
	{
		if (it->GetWorld() == world && it->GetFName() == TEXT("ResumeButton") && it->GetCachedWidget().IsValid() && it->GetTickSpaceGeometry().GetLocalSize().X > 1.0)
		{
			it->OnClicked.Broadcast();
			return true;
		}
	}
	return false;
}

#if !UE_BUILD_SHIPPING
// Tests the controls without a controller in hand: golf.Press Gamepad_RightTrigger 1 (0 lets go, none = tap),
// golf.Stick Gamepad_LeftX 0.8. They go in where the real ones do.
static FAutoConsoleCommand pressCommand(TEXT("golf.Press"), TEXT("Press a key or button: name, then 1 = down, 0 = up, nothing = tap"),
	FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& args)
	{
		if (args.IsEmpty() || !FSlateApplication::IsInitialized())
		{
			return;
		}
		FSlateApplication& slate = FSlateApplication::Get();
		const FKeyEvent event(FKey(*args[0]), FModifierKeysState(), 0u, false, 0u, 0u);
		if (args.Num() < 2 || args[1] == TEXT("1"))
		{
			slate.ProcessKeyDownEvent(event);
		}
		if (args.Num() < 2 || args[1] == TEXT("0"))
		{
			slate.ProcessKeyUpEvent(event);
		}
	}));

static FAutoConsoleCommand stickCommand(TEXT("golf.Stick"), TEXT("Tilt a stick: axis name, then -1 to 1"),
	FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& args)
	{
		if (args.Num() == 2 && FSlateApplication::IsInitialized())
		{
			FSlateApplication::Get().ProcessAnalogInputEvent(FAnalogInputEvent(FKey(*args[0]), FModifierKeysState(), 0u, false, 0u, 0u, FCString::Atof(*args[1])));
		}
	}));
#endif
