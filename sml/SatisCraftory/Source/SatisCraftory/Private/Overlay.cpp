#include "Overlay.h"

#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "InputBridge.h"
#include "Link.h"
#include "Rendering/DrawElements.h"
#include "SatisCraftory.h"
#include "Styling/CoreStyle.h"
#include "TextureResource.h"
#include "Widgets/SLeafWidget.h"

#include <cstring>

// Full-viewport, input-transparent widget: the Minecraft overlay texture, then Minecraft's cursor.
class SSatisOverlay : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SSatisOverlay) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs)
	{
		SetVisibility(EVisibility::HitTestInvisible);
	}

	void SetTexture(UTexture2D* Texture, uint32 Width, uint32 Height)
	{
		Brush.SetResourceObject(Texture);
		Brush.ImageSize = FVector2D(Width, Height);
		Brush.DrawAs = ESlateBrushDrawType::Image;
		Brush.Tiling = ESlateBrushTileType::NoTile;
	}

	void SetState(bool bInShow, bool bInCursor, FIntPoint InCursor)
	{
		bShow = bInShow;
		bCursor = bInCursor;
		CursorPx = InCursor;
	}

	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1.0, 1.0); }

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
		int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override
	{
		if (!bShow || !Brush.GetResourceObject()) {
			return LayerId;
		}
		// Minecraft composited its GUI onto transparent black: the pixels are premultiplied.
		FSlateDrawElement::MakeBox(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(), &Brush, ESlateDrawEffect::PreMultipliedAlpha);
		const float Scale = AllottedGeometry.Scale > 0.0f ? AllottedGeometry.Scale : 1.0f;
		const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
		if (bCursor) {
			// A small square cursor: white with a dark outline, at Minecraft's cursor (viewport pixels).
			const FVector2D At(CursorPx.X / Scale, CursorPx.Y / Scale);
			const FVector2D Outer(10.0 / Scale, 10.0 / Scale), Inner(6.0 / Scale, 6.0 / Scale);
			FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 1, AllottedGeometry.ToPaintGeometry(Outer, FSlateLayoutTransform(At - FVector2D(2.0 / Scale, 2.0 / Scale))), White,
				ESlateDrawEffect::None, FLinearColor(0, 0, 0, 0.85f));
			FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 2, AllottedGeometry.ToPaintGeometry(Inner, FSlateLayoutTransform(At)), White, ESlateDrawEffect::None, FLinearColor::White);
		}
		return LayerId + 2;
	}

private:
	FSlateBrush Brush;
	bool bShow = false;
	bool bCursor = false;
	FIntPoint CursorPx = FIntPoint::ZeroValue;
};

namespace satiscraftory
{
	FOverlay& FOverlay::Get()
	{
		static FOverlay Overlay;
		return Overlay;
	}

	bool FOverlay::EnsureWidget()
	{
		UGameViewportClient* Client = GEngine ? GEngine->GameViewport : nullptr;
		if (!Client) {
			return false;
		}
		// A map load removes everything added to the viewport: add the widget again.
		const bool bAttached = Widget.IsValid() && Widget->GetParentWidget().IsValid();
		if (Viewport.Get() == Client && bAttached) {
			return true;
		}
		if (!Widget.IsValid()) {
			Widget = SNew(SSatisOverlay);
			if (Texture) {
				Widget->SetTexture(Texture, Texture->GetSizeX(), Texture->GetSizeY());
			}
		}
		Client->AddViewportWidgetContent(Widget.ToSharedRef(), 1000);  // above Satisfactory's HUD widgets
		Viewport = Client;
		UE_LOG(LogSatisCraftory, Log, TEXT("overlay: widget added to the game viewport"));
		return true;
	}

	bool FOverlay::EnsureTexture(uint32 Width, uint32 Height)
	{
		if (Texture && uint32(Texture->GetSizeX()) == Width && uint32(Texture->GetSizeY()) == Height) {
			return true;
		}
		if (Texture) {
			Texture->RemoveFromRoot();
			Texture = nullptr;
		}
		Texture = UTexture2D::CreateTransient(int32(Width), int32(Height), PF_R8G8B8A8, TEXT("SatisCraftoryOverlay"));
		if (!Texture) {
			UE_LOG(LogSatisCraftory, Error, TEXT("overlay: couldn't create a %ux%u texture"), Width, Height);
			return false;
		}
		Texture->AddToRoot();
		Texture->SRGB = true;  // Minecraft's GUI colours are sRGB-encoded
		Texture->Filter = TF_Nearest;
		Texture->NeverStream = true;
		Texture->UpdateResource();
		if (Widget.IsValid()) {
			Widget->SetTexture(Texture, Width, Height);
		}
		UE_LOG(LogSatisCraftory, Log, TEXT("overlay: texture %ux%u"), Width, Height);
		return true;
	}

	void FOverlay::Upload()
	{
		FLink& Link = FLink::Get();
		if (!Link.AcquireOverlayFrame()) {
			return;
		}
		const proto::OverlaySlotHdr* Hdr = Link.FrontHeader();
		const uint32 W = Hdr->width, H = Hdr->height;
		if (W == 0 || H == 0 || W > proto::kMaxOverlayW || H > proto::kMaxOverlayH || !EnsureTexture(W, H)) {
			return;
		}
		// Copy out of shared memory now (Minecraft reuses the slot), flipping bottom-up rows; the
		// render thread uploads the copy and frees it.
		const uint32 RowBytes = W * 4;
		const bool bBottomUp = (Hdr->flags & 1) != 0;
		uint8* Copy = new uint8[size_t(RowBytes) * H];
		const uint8* Src = Link.FrontPixels();
		if (!bBottomUp) {
			std::memcpy(Copy, Src, size_t(RowBytes) * H);
		} else {
			for (uint32 Y = 0; Y < H; ++Y) {
				std::memcpy(Copy + size_t(Y) * RowBytes, Src + size_t(H - 1 - Y) * RowBytes, RowBytes);
			}
		}
		auto* Region = new FUpdateTextureRegion2D(0, 0, 0, 0, W, H);
		Texture->UpdateTextureRegions(0, 1, Region, RowBytes, 4, Copy, [](uint8* Data, const FUpdateTextureRegion2D* Regions) {
			delete[] Data;
			delete Regions;
		});
		bHaveFrame = true;
		++FramesShown;
	}

	void FOverlay::Tick(bool bShow, bool bMcScreenOpen)
	{
		if (!FLink::Get().Valid()) {
			return;
		}
		Upload();  // keep the newest frame even while hidden, so showing it again is instant
		if (!EnsureWidget()) {
			return;
		}
		Widget->SetState(bShow && bHaveFrame, bShow && bMcScreenOpen, FInputBridge::Cursor());

		const double Now = FPlatformTime::Seconds();
		if (bShow && Now >= NextStatsLog) {
			NextStatsLog = Now + 30.0;
			UE_LOG(LogSatisCraftory, Log, TEXT("overlay: %llu frames uploaded so far"), FramesShown);
		}
	}

	void FOverlay::Shutdown()
	{
		if (Widget.IsValid() && Viewport.IsValid()) {
			Viewport->RemoveViewportWidgetContent(Widget.ToSharedRef());
		}
		Widget.Reset();
		if (Texture) {
			Texture->RemoveFromRoot();
			Texture = nullptr;
		}
	}
}
