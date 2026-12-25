// ThoughtBubble.cpp

#include "UI/ThoughtBubble.h"
#include "UI/GolfUIStyle.h"

TSharedRef<SWidget> UThoughtBubble::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UBorder* bubble = WidgetTree->ConstructWidget<UBorder>();
		bubble->SetBrush(GolfUI::Box(TEXT("UI_Row"), FVector2D(64.0, 64.0), FMargin(0.25f)));
		bubble->SetPadding(FMargin(18.0f, 9.0f, 18.0f, 11.0f));
		WidgetTree->RootWidget = bubble;
		UTextBlock* words = GolfUI::Text(WidgetTree, FText::FromString(thought), 16, GolfUI::EFace::Talk);
		words->SetWrapTextAt(230.0f);
		words->SetJustification(ETextJustify::Center);
		bubble->AddChild(words);
	}
	return Super::RebuildWidget();
}
