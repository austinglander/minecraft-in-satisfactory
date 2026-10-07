#pragma once

#include "CoreMinimal.h"

class UGameViewportClient;
class UTexture2D;
class SSatisOverlay;

namespace satiscraftory
{
	// Minecraft's hand, held item, HUD and screens drawn over Satisfactory's view (DESIGN.md section 9,
	// as SkyCraft's Overlay): Minecraft renders them offscreen on a transparent background and copies
	// them into the overlay triple buffer; here the newest frame goes into a texture that a Slate widget
	// on the game viewport draws with premultiplied alpha. While one of Minecraft's screens is open,
	// its cursor is drawn too (Minecraft itself relies on the OS cursor).
	class FOverlay
	{
	public:
		static FOverlay& Get();

		// Once per frame, game thread. bShow: Minecraft drives the pioneer and no Satisfactory UI is up.
		// (Minecraft's own crosshair comes through in its frame; no drawn replacement.)
		void Tick(bool bShow, bool bMcScreenOpen);
		void Shutdown();

	private:
		bool EnsureWidget();
		bool EnsureTexture(uint32 Width, uint32 Height);
		void Upload();

		TSharedPtr<SSatisOverlay> Widget;
		TWeakObjectPtr<UGameViewportClient> Viewport;
		UTexture2D* Texture = nullptr;  // rooted
		bool bHaveFrame = false;
		uint64 FramesShown = 0;
		double NextStatsLog = 0.0;
	};
}
