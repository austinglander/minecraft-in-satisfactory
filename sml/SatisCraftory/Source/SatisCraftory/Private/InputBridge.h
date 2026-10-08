#pragma once

#include "CoreMinimal.h"
#include "Framework/Application/IInputProcessor.h"

namespace satiscraftory
{
	// Satisfactory has the OS focus; this sees every key, button and mouse move before the game does
	// (a Slate input pre-processor) and, in Minecraft mode, forwards it to Minecraft over the input
	// ring instead (DESIGN.md section 7, as SkyCraft's Input.cpp). Keys Satisfactory keeps (D4):
	// Esc (pause menu, unless a Minecraft screen is open), F8 (mode toggle), G (interact, Phase 5).
	// O opens Minecraft's pause/options menu.
	class FInputBridge : public IInputProcessor
	{
	public:
		// Per frame, game thread: whether input goes to Minecraft now, and the Minecraft state it
		// depends on. Leaving routing releases everything Minecraft thinks is held.
		static void SetRouting(bool bRoute, bool bMcScreenOpen, int32 ViewportW, int32 ViewportH);
		// Mouse-look movement since the last call (raw counts; +x right, +y down).
		static void ConsumeLook(float& OutDx, float& OutDy);
		// Skate 3 mode (v8): the mouse goes to Minecraft as raw movement (Flick-It tricks) instead of
		// turning the look angles.
		static void SetRawMouse(bool bRaw);
		// Minecraft's cursor while one of its screens is open, in viewport pixels.
		static FIntPoint Cursor();

		virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override {}
		virtual bool HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override;
		virtual bool HandleKeyUpEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override;
		virtual bool HandleMouseMoveEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override;
		virtual bool HandleMouseButtonDownEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override;
		virtual bool HandleMouseButtonUpEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override;
		virtual bool HandleMouseButtonDoubleClickEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override;
		virtual bool HandleMouseWheelOrGestureEvent(FSlateApplication& SlateApp, const FPointerEvent& InWheelEvent, const FPointerEvent* InGestureEvent) override;
		virtual const TCHAR* GetDebugName() const override { return TEXT("SatisCraftory"); }

	private:
		bool Key(const FKeyEvent& InKeyEvent, bool bDown);
		bool Button(const FPointerEvent& MouseEvent, bool bDown);
	};
}
