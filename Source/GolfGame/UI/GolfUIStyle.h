// GolfUIStyle.h
// Fonts, colors, and art shared by every screen that is built or filled in from code.
// The pictures live in /Game/UI/Art and the fonts in /Game/UI/Fonts.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Sound/SoundBase.h"
#include "Styling/SlateTypes.h"

namespace GolfUI
{
	inline FLinearColor Hex(const TCHAR* hex) { return FLinearColor::FromSRGBColor(FColor::FromHex(hex)); }

	inline FLinearColor Ink() { return Hex(TEXT("43301D")); }
	inline FLinearColor SoftInk() { return Hex(TEXT("7A5A38")); }
	inline FLinearColor Cream() { return Hex(TEXT("FBF1D6")); }
	inline FLinearColor Gold() { return Hex(TEXT("FCC450")); }
	inline FLinearColor Terracotta() { return Hex(TEXT("B5451F")); }
	inline FLinearColor Leaf() { return Hex(TEXT("4F7C2B")); }

	inline UTexture2D* Art(const FString& name)
	{
		return LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/UI/Art/T_%s.T_%s"), *name, *name));
	}

	// Every font was drawn for this game. Each kind of text has its own.
	enum class EFace : uint8
	{
		Reading,       // Meadow Text: descriptions, notes, lists
		ReadingBold,   // the same, for text over the scenery or on dark cards
		Headline,      // Marigold Bloom: titles, with a gold marigold on every i and j
		Place,         // Marigold Ranch: the names of buildings and shops
		Celebrate,     // Marigold Stripe: big banners
		Label,         // Pennant Label: buttons
		Number,        // Tin Numbers: money, clock, percentages
		Talk,          // Caddie Text: what golfers are thinking
		News,          // Porch Text: the day report and other clubhouse news
		NewsBold
	};

	inline FSlateFontInfo Font(int32 size, EFace face)
	{
		const TCHAR* name = TEXT("MeadowText");
		bool isBold = false;
		switch (face)
		{
		case EFace::ReadingBold: isBold = true; break;
		case EFace::Headline: name = TEXT("MarigoldBloom"); break;
		case EFace::Place: name = TEXT("MarigoldRanch"); break;
		case EFace::Celebrate: name = TEXT("MarigoldStripe"); break;
		case EFace::Label: name = TEXT("PennantLabel"); size = FMath::RoundToInt32(size * 1.12f); break;   // it is narrow
		case EFace::Number: name = TEXT("TinNumbers"); break;
		case EFace::Talk: name = TEXT("CaddieText"); break;
		case EFace::NewsBold: isBold = true;
		case EFace::News: name = TEXT("PorchText"); break;
		default: break;
		}
		return FSlateFontInfo(LoadObject<UObject>(nullptr, *FString::Printf(TEXT("/Game/UI/Fonts/F_%s.F_%s"), name, name)), size,
			isBold ? FName(TEXT("Bold")) : FName(TEXT("Default")));
	}

	// title = the headline face, otherwise the reading face.
	inline FSlateFontInfo Font(int32 size, bool title = false) { return Font(size, title ? EFace::Headline : EFace::Reading); }

	// Everybody writes differently. The same name always gets the same handwriting.
	inline FSlateFontInfo Handwriting(const FString& who, int32 size)
	{
		struct FHand { const TCHAR* name; float scale; };
		static const FHand hands[] = { { TEXT("PencilNote"), 1.18f }, { TEXT("MarkerNote"), 1.06f }, { TEXT("TidyNote"), 1.24f }, { TEXT("BubblyNote"), 1.02f }, { TEXT("QuickNote"), 1.24f } };
		uint32 sum = 6418;   // picked so that two applicants on the same page never match
		for (const TCHAR letter : who)
		{
			sum = sum * 31 + letter;
		}
		const FHand& hand = hands[(sum >> 8) % UE_ARRAY_COUNT(hands)];
		return FSlateFontInfo(LoadObject<UObject>(nullptr, *FString::Printf(TEXT("/Game/UI/Fonts/F_%s.F_%s"), hand.name, hand.name)), FMath::RoundToInt32(size * hand.scale));
	}

	inline FSlateBrush Picture(const FString& name, float size)
	{
		FSlateBrush brush;
		brush.SetResourceObject(Art(name));
		brush.SetImageSize(FVector2D(size, size));
		return brush;
	}

	// A stretchable box: margin is the part of the picture that belongs to the corners.
	inline FSlateBrush Box(const FString& name, FVector2D size, FMargin margin)
	{
		FSlateBrush brush;
		brush.SetResourceObject(Art(name));
		brush.SetImageSize(size);
		brush.DrawAs = ESlateBrushDrawType::Box;
		brush.Margin = margin;
		return brush;
	}

	inline FSlateSound Sound(const FString& name)
	{
		FSlateSound sound;
		sound.SetResourceObject(LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Audio/S_%s.S_%s"), *name, *name), nullptr, LOAD_NoWarn | LOAD_Quiet));
		return sound;
	}

	// Thick dark edge round the letters, for text that sits straight on the scenery. 0 takes it off.
	constexpr int32 hudOutline = 3;
	inline void Outline(UTextBlock* block, int32 size)
	{
		FSlateFontInfo font = block->GetFont();
		font.OutlineSettings.OutlineSize = size;
		font.OutlineSettings.OutlineColor = Hex(TEXT("33200F"));
		block->SetFont(font);
	}

	// kind: Orange, Green, Cream or Red.
	inline FButtonStyle ButtonStyle(const FString& kind)
	{
		auto face = [](const FString& name) { return Box(TEXT("Btn_") + name, FVector2D(84.0, 63.0), FMargin(0.22f, 0.44f, 0.22f, 0.36f)); };
		FButtonStyle style;
		style.SetNormal(face(kind + TEXT("_N")));
		style.SetHovered(face(kind + TEXT("_H")));
		style.SetPressed(face(kind + TEXT("_P")));
		style.SetDisabled(face(TEXT("Off_D")));
		style.SetNormalPadding(FMargin(22.0f, 14.0f, 22.0f, 19.0f));
		style.SetPressedPadding(FMargin(22.0f, 18.0f, 22.0f, 15.0f));
		style.SetPressedSound(Sound(TEXT("ui_click")));
		style.SetHoveredSound(Sound(TEXT("ui_hover")));
		return style;
	}

	inline UTextBlock* Text(UWidgetTree* tree, const FText& text, int32 size, EFace face, const FLinearColor& color = Ink())
	{
		UTextBlock* block = tree->ConstructWidget<UTextBlock>();
		block->SetText(text);
		block->SetFont(Font(size, face));
		block->SetColorAndOpacity(FSlateColor(color));
		return block;
	}

	inline UTextBlock* Text(UWidgetTree* tree, const FText& text, int32 size, bool title = false, const FLinearColor& color = Ink())
	{
		return Text(tree, text, size, title ? EFace::Headline : EFace::Reading, color);
	}

	inline UButton* Button(UWidgetTree* tree, const FText& text, const FString& kind, int32 size = 16)
	{
		UButton* button = tree->ConstructWidget<UButton>();
		button->SetStyle(ButtonStyle(kind));
		UTextBlock* label = Text(tree, text, size, EFace::Label, kind == TEXT("Cream") ? Ink() : FLinearColor::White);
		if (UButtonSlot* buttonSlot = Cast<UButtonSlot>(button->AddChild(label)))
		{
			buttonSlot->SetPadding(FMargin(0.0f));
			buttonSlot->SetHorizontalAlignment(HAlign_Center);
			buttonSlot->SetVerticalAlignment(VAlign_Center);
		}
		return button;
	}

	inline UImage* Image(UWidgetTree* tree, const FString& name, float size)
	{
		UImage* image = tree->ConstructWidget<UImage>();
		image->SetBrush(Picture(name, size));
		return image;
	}

	inline FText Dollars(int32 amount)
	{
		return FText::FromString((amount < 0 ? TEXT("-$") : TEXT("$")) + FText::AsNumber(FMath::Abs(amount)).ToString());
	}
}
