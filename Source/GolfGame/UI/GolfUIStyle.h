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

	// title = the chunky display face, otherwise the plain reading face.
	inline FSlateFontInfo Font(int32 size, bool title = false)
	{
		const TCHAR* path = title ? TEXT("/Game/UI/Fonts/F_Caprasimo.F_Caprasimo") : TEXT("/Game/UI/Fonts/F_Nunito_ExtraBold.F_Nunito_ExtraBold");
		return FSlateFontInfo(LoadObject<UObject>(nullptr, path), size);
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

	inline UTextBlock* Text(UWidgetTree* tree, const FText& text, int32 size, bool title = false, const FLinearColor& color = Ink())
	{
		UTextBlock* block = tree->ConstructWidget<UTextBlock>();
		block->SetText(text);
		block->SetFont(Font(size, title));
		block->SetColorAndOpacity(FSlateColor(color));
		return block;
	}

	inline UButton* Button(UWidgetTree* tree, const FText& text, const FString& kind, int32 size = 16)
	{
		UButton* button = tree->ConstructWidget<UButton>();
		button->SetStyle(ButtonStyle(kind));
		UTextBlock* label = Text(tree, text, size, false, kind == TEXT("Cream") ? Ink() : FLinearColor::White);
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
