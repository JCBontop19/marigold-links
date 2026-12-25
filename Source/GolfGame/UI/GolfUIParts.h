// GolfUIParts.h
// Pieces that more than one panel shows.

#pragma once

#include "CoreMinimal.h"
#include "UI/GolfUIStyle.h"

class UEditableTextBox;
class UGameInstance;
class UHorizontalBox;
class UVerticalBox;
class UWidget;
class UWidgetTree;

namespace GolfUI
{
	// Dimmed background, a card in the middle with a title, and the column to fill. Makes it the root.
	UVerticalBox* Card(UWidgetTree* tree, const FVector2D& size, const FText& title, EFace face = EFace::Headline);

	UEditableTextBox* TextBox(UWidgetTree* tree, const FText& hint);

	// Number, name, what needs doing, and a bar for its condition.
	void AddHoleRow(UWidgetTree* tree, UVerticalBox* list, const UGameInstance* gameInstance, int32 holeNumber);

	// Five stars in a row. halfStars goes from 0 to 10.
	UHorizontalBox* Stars(UWidgetTree* tree, int32 halfStars, float size);

	// Fills the card beside the day report: stars, what golfers said, and the news.
	void AddReportNotes(UWidgetTree* tree, const UGameInstance* gameInstance);
}
