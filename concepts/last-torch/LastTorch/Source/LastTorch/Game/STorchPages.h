#pragma once
#include "CoreMinimal.h"
#include "Engine/Texture2D.h"
#include "Fonts/SlateFontInfo.h"
#include "Sim/TorchHud.h"
#include "Styling/SlateBrush.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SLeafWidget.h"

/// Draws the core's page lists over the viewport and hands touches and clicks back to it.
class STorchPages : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(STorchPages) : _Game(nullptr), _Pages(nullptr) {}
		SLATE_ARGUMENT(Torch::Game*, Game)
		SLATE_ARGUMENT(Torch::Hud*, Pages)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	/// The director is going away; stop looking at its game.
	void Detach() { if (Pages) Pages->Measure = nullptr; Game = nullptr; Pages = nullptr; }

	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1080.0, 1920.0); }
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;
	virtual FReply OnMouseButtonDown(const FGeometry& G, const FPointerEvent& E) override;
	virtual FReply OnMouseMove(const FGeometry& G, const FPointerEvent& E) override;
	virtual FReply OnMouseButtonUp(const FGeometry& G, const FPointerEvent& E) override;
	virtual void OnMouseCaptureLost(const FCaptureLostEvent& E) override;
	virtual FReply OnTouchStarted(const FGeometry& G, const FPointerEvent& E) override { if (Pages) Pages->bKeys = false; return Down(G, E); }
	virtual FReply OnTouchMoved(const FGeometry& G, const FPointerEvent& E) override { return Move(G, E); }
	virtual FReply OnTouchEnded(const FGeometry& G, const FPointerEvent& E) override { return Up(G, E); }

private:
	FReply Down(const FGeometry& G, const FPointerEvent& E);
	FReply Move(const FGeometry& G, const FPointerEvent& E);
	FReply Up(const FGeometry& G, const FPointerEvent& E);
	FVector2f ToCanvas(const FGeometry& G, const FPointerEvent& E) const;
	FSlateFontInfo FontInfo(Torch::Font F, float Pixels, int32 Outline = 0, const FLinearColor& Edge = FLinearColor::Black) const;

	Torch::Game* Game = nullptr;
	Torch::Hud* Pages = nullptr;
	struct FPicture { TStrongObjectPtr<UTexture2D> Texture; FSlateBrush Brush; };
	const FPicture* Picture(const std::string& Name) const;

	TSharedPtr<const FCompositeFont> Fonts[2];
	mutable TMap<FString, TSharedPtr<FPicture>> Pictures;
	int32 Finger = INDEX_NONE;                            // one finger plays; a second one is ignored
	mutable Torch::DrawList List;
	mutable TArray<FSlateVertex> Verts;
	mutable TArray<SlateIndex> Indices;
};
