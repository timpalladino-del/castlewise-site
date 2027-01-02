#include "Game/STorchPages.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Game/TorchConvert.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

constexpr float MeasurePixels = 64.f;                     // widths are measured once at this size and scaled

void STorchPages::Construct(const FArguments& InArgs)
{
	Game = InArgs._Game; Pages = InArgs._Pages;
	const TCHAR* Files[2] = { TEXT("CinzelDecorative-Black.ttf"), TEXT("AlegreyaSans-ExtraBold.ttf") };
	for (int32 i = 0; i < 2; ++i)
		Fonts[i] = MakeShared<FStandaloneCompositeFont>(FName(Files[i]), FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / TEXT("LastTorch/Fonts") / Files[i]), EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
	for (const char* N : { "logo", "fill", "rim", "panel", "map", "hall", "village", "story1", "story2", "story3", "story4" }) Picture(N);      // all at once, so that no page waits for its picture
	Pages->Measure = [this](const std::string& S, Torch::Font F, float Size)
	{
		return static_cast<float>(FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(TorchToString(S), FontInfo(F, MeasurePixels)).X) * Size / MeasurePixels;
	};
	SetVisibility(EVisibility::Visible);
	ForceVolatile(true);
}

FSlateFontInfo STorchPages::FontInfo(Torch::Font F, float Pixels, int32 Outline, const FLinearColor& Edge) const
{
	FFontOutlineSettings O; O.OutlineSize = Outline; O.OutlineColor = Edge;
	return FSlateFontInfo(Fonts[static_cast<int32>(F)], Pixels * 72.f / 96.f, NAME_None, O);      // Slate sizes fonts in points at 96 per inch
}

/// A painted picture from Textures/UI_<name>, loaded the first time a page shows it and kept.
const STorchPages::FPicture* STorchPages::Picture(const std::string& Name) const
{
	const FString N = TorchToString(Name); if (const TSharedPtr<FPicture>* Known = Pictures.Find(N)) return Known->Get();
	TSharedPtr<FPicture> P; if (UTexture2D* T = LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/LastTorch/Textures/UI_%s.UI_%s"), *N, *N))) { P = MakeShared<FPicture>(); P->Texture.Reset(T); P->Brush.SetResourceObject(T); P->Brush.ImageSize = FVector2D(T->GetSizeX(), T->GetSizeY()); P->Brush.DrawAs = ESlateBrushDrawType::Image; }
	else UE_LOG(LogTemp, Error, TEXT("Missing picture UI_%s. Run Tools/setup.sh to import the art."), *N);
	return Pictures.Add(N, P).Get();
}

int32 STorchPages::OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const
{
	if (!Game || !Pages) return Layer;
	const FVector2f Size(Geometry.GetLocalSize());
	if (Size.X < 1.f || Size.Y < 1.f) return Layer;
	const float K = Torch::Hud::CanvasScale(Size.X, Size.Y);
	Torch::Canvas C; C.W = Size.X / K; C.H = Size.Y / K;
	FMargin Safe; FSlateApplication::Get().GetSafeZoneSize(Safe, FVector2D(Size));
	C.SafeTop = Safe.Top / K; C.SafeBottom = Safe.Bottom / K;
	List.clear(); Pages->Draw(*Game, C, List);

	const FSlateResourceHandle White = FSlateApplication::Get().GetRenderer()->GetResourceHandle(*FCoreStyle::Get().GetBrush("GenericWhiteBox"));
	const FSlateRenderTransform& ToScreen = Geometry.GetAccumulatedRenderTransform();
	for (const Torch::DrawCmd& D : List)
	{
		Layer++;
		if (!D.bText)
		{
			if (D.Verts.empty()) continue;
			const FPicture* Pic = nullptr; if (!D.Pic.empty()) { Pic = Picture(D.Pic); if (!Pic) continue; }
			Verts.Reset(); Indices.Reset();
			for (const Torch::Vertex& V : D.Verts) { Indices.Add(static_cast<SlateIndex>(Verts.Num())); Verts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(ToScreen, FVector2f(V.x * K, V.y * K), Pic ? FVector2f(V.u, V.v) : FVector2f(0.5f, 0.5f), TorchToColor(V.C))); }
			FSlateDrawElement::MakeCustomVerts(Out, Layer, Pic ? FSlateApplication::Get().GetRenderer()->GetResourceHandle(Pic->Brush) : White, Verts, Indices, nullptr, 0, 0);
			continue;
		}
		// Sizes that animate would fill the glyph atlas, so glyphs are drawn in steps of size and scaled the rest of the way.
		const float Want = D.Style.Size * K, Step = Want > 120.f ? 24.f : 8.f, Glyph = FMath::Max(8.f, FMath::CeilToFloat(Want / Step) * Step), Scale = Want / Glyph;
		const FSlateFontInfo Font = FontInfo(D.Style.Face, Glyph, D.Style.Outline > 0.f ? FMath::Max(1, FMath::RoundToInt(D.Style.Outline * K / Scale)) : 0, TorchToLinear(D.Style.Edge.WithAlpha(D.Style.Fill.a * D.Style.Fill.a * D.Style.Fill.a)));
		const FString Text = TorchToString(D.Text);
		const FVector2f Box(FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Text, Font));
		const FVector2f At(D.x * K - Box.X * Scale * 0.5f, D.y * K - Box.Y * Scale * 0.5f);
		const FPaintGeometry Where = Geometry.ToPaintGeometry(Box, FSlateLayoutTransform(Scale, At), FSlateRenderTransform(FQuat2f(FMath::DegreesToRadians(D.Style.Degrees))), FVector2f(0.5f, 0.5f));
		FSlateDrawElement::MakeText(Out, Layer, Where, Text, Font, ESlateDrawEffect::None, TorchToLinear(D.Style.Fill));
	}
	return Layer;
}

// ---- pointer ----

FVector2f STorchPages::ToCanvas(const FGeometry& G, const FPointerEvent& E) const
{
	const FVector2f Local(G.AbsoluteToLocal(E.GetScreenSpacePosition())), Size(G.GetLocalSize());
	return Local / FMath::Max(0.001f, Torch::Hud::CanvasScale(Size.X, Size.Y));
}

FReply STorchPages::Down(const FGeometry& G, const FPointerEvent& E)
{
	if (!Game || Finger != INDEX_NONE) return FReply::Handled();
	Finger = E.GetPointerIndex();
	const FVector2f P = ToCanvas(G, E); Pages->PointerDown(*Game, P.X, P.Y);
	return FReply::Handled().CaptureMouse(SharedThis(this));
}

FReply STorchPages::Move(const FGeometry& G, const FPointerEvent& E)
{
	if (!Game || Finger != static_cast<int32>(E.GetPointerIndex())) return FReply::Unhandled();
	const FVector2f P = ToCanvas(G, E); Pages->PointerMove(*Game, P.X, P.Y);
	return FReply::Handled();
}

FReply STorchPages::Up(const FGeometry& G, const FPointerEvent& E)
{
	if (!Game || Finger != static_cast<int32>(E.GetPointerIndex())) return FReply::Handled();
	Finger = INDEX_NONE;
	const FVector2f P = ToCanvas(G, E); Pages->PointerUp(*Game, P.X, P.Y);
	return FReply::Handled().ReleaseMouseCapture();
}

FReply STorchPages::OnMouseButtonDown(const FGeometry& G, const FPointerEvent& E) { return E.GetEffectingButton() == EKeys::LeftMouseButton ? Down(G, E) : FReply::Unhandled(); }
FReply STorchPages::OnMouseMove(const FGeometry& G, const FPointerEvent& E)
{
	if (Pages && Finger == INDEX_NONE && !E.GetCursorDelta().IsNearlyZero()) { const FVector2f P = ToCanvas(G, E); Pages->Hover(P.X, P.Y); }
	return Move(G, E);
}
FReply STorchPages::OnMouseButtonUp(const FGeometry& G, const FPointerEvent& E) { return E.GetEffectingButton() == EKeys::LeftMouseButton ? Up(G, E) : FReply::Unhandled(); }
void STorchPages::OnMouseCaptureLost(const FCaptureLostEvent&) { if (Finger != INDEX_NONE) { Finger = INDEX_NONE; if (Pages) Pages->PointerCancel(); } }
