#include "InputBridge.h"

#include "InputCoreTypes.h"
#include "Link.h"
#include "PioneerPuppet.h"
#include "SatisCraftory.h"

#include <array>
#include <atomic>

#include "Windows/AllowWindowsPlatformTypes.h"
#include <Windows.h>
#include "Windows/HideWindowsPlatformTypes.h"

namespace satiscraftory
{
	namespace
	{
		// Windows virtual-key code (what FKeyEvent::GetKeyCode reports) -> SDL scancode / USB HID
		// usage (what Minecraft uses).
		constexpr auto kVkToSdl = [] {
			std::array<uint16, 256> t{};
			for (int i = 0; i < 26; ++i) t[0x41 + i] = uint16(4 + i);  // A-Z
			for (int i = 0; i < 9; ++i) t[0x31 + i] = uint16(30 + i);  // 1-9
			t[0x30] = 39;                                                // 0
			t[0x0D] = 40, t[0x1B] = 41, t[0x08] = 42, t[0x09] = 43, t[0x20] = 44;  // Enter Esc Backspace Tab Space
			t[0xBD] = 45, t[0xBB] = 46, t[0xDB] = 47, t[0xDD] = 48, t[0xDC] = 49;  // - = [ ] backslash
			t[0xBA] = 51, t[0xDE] = 52, t[0xC0] = 53, t[0xBC] = 54, t[0xBE] = 55, t[0xBF] = 56;  // ; ' ` , . /
			t[0x14] = 57;                                                // Caps Lock
			for (int i = 0; i < 12; ++i) t[0x70 + i] = uint16(58 + i);  // F1-F12
			t[0x2C] = 70, t[0x91] = 71, t[0x13] = 72, t[0x2D] = 73, t[0x24] = 74, t[0x21] = 75;  // PrtSc ScrLk Pause Ins Home PgUp
			t[0x2E] = 76, t[0x23] = 77, t[0x22] = 78, t[0x27] = 79, t[0x25] = 80, t[0x28] = 81, t[0x26] = 82;  // Del End PgDn Right Left Down Up
			t[0x90] = 83, t[0x6F] = 84, t[0x6A] = 85, t[0x6D] = 86, t[0x6B] = 87;  // NumLock KP/ KP* KP- KP+
			for (int i = 0; i < 9; ++i) t[0x61 + i] = uint16(89 + i);   // KP1-KP9
			t[0x60] = 98, t[0x6E] = 99, t[0xE2] = 100, t[0x5D] = 101;   // KP0 KP. OEM102 Menu
			t[0xA0] = 225, t[0xA1] = 229, t[0xA2] = 224, t[0xA3] = 228, t[0xA4] = 226, t[0xA5] = 230;  // L/R Shift Ctrl Alt
			t[0x10] = 225, t[0x11] = 224, t[0x12] = 226;                // generic Shift Ctrl Alt
			t[0x5B] = 227, t[0x5C] = 231;                               // L/R Win
			return t;
		}();

		constexpr uint32 kVkEscape = 0x1B;
		constexpr uint32 kVkF8 = 0x77;
		constexpr uint32 kVkG = 0x47;
		constexpr uint32 kVkO = 0x4F;

		// Written on the game thread (SetRouting), read on the Slate thread (same thread in a game
		// build, but keep them atomic anyway).
		std::atomic<bool> GInputRouting{ false };
		std::atomic<bool> GInputMcScreen{ false };
		std::atomic<int32> GInputViewW{ 1 }, GInputViewH{ 1 };
		std::atomic<int32> GInputCursorX{ 0 }, GInputCursorY{ 0 };
		float GInputLookDx = 0.0f, GInputLookDy = 0.0f;
		FCriticalSection GInputLookLock;
		std::atomic<bool> GInputRawMouse{ false };
		float GInputRawRestX = 0.0f, GInputRawRestY = 0.0f;  // sub-count remainders (Slate thread only)

		void PushReleaseAll()
		{
			FLink::Get().PushInput(proto::kInReleaseAll, 0);
		}

		// The character a key types with the current keyboard layout and modifiers (for Minecraft's
		// chat and text fields), or 0.
		uint32 TypedCharacter(uint32 Vk)
		{
			BYTE State[256];
			if (!::GetKeyboardState(State)) {
				return 0;
			}
			wchar_t Buffer[4] = {};
			const UINT Scan = ::MapVirtualKeyW(Vk, MAPVK_VK_TO_VSC);
			// Flag 4: don't change the keyboard state (dead keys) for the game's own text handling.
			const int N = ::ToUnicode(Vk, Scan, State, Buffer, 4, 4);
			return N == 1 && Buffer[0] >= 0x20 ? uint32(Buffer[0]) : 0;
		}
	}

	void FInputBridge::SetRouting(bool bRoute, bool bMcScreenOpen, int32 ViewportW, int32 ViewportH)
	{
		GInputViewW = FMath::Max(1, ViewportW);
		GInputViewH = FMath::Max(1, ViewportH);
		if (bMcScreenOpen && !GInputMcScreen.load()) {
			GInputCursorX = GInputViewW.load() / 2;  // Minecraft centres its cursor when a screen opens
			GInputCursorY = GInputViewH.load() / 2;
		}
		GInputMcScreen = bMcScreenOpen;
		const bool bWas = GInputRouting.exchange(bRoute);
		if (bWas && !bRoute) {
			PushReleaseAll();
			FScopeLock Lock(&GInputLookLock);
			GInputLookDx = GInputLookDy = 0.0f;
		}
	}

	void FInputBridge::SetRawMouse(bool bRaw)
	{
		GInputRawMouse = bRaw;
	}

	void FInputBridge::ConsumeLook(float& OutDx, float& OutDy)
	{
		FScopeLock Lock(&GInputLookLock);
		OutDx = GInputLookDx;
		OutDy = GInputLookDy;
		GInputLookDx = GInputLookDy = 0.0f;
	}

	FIntPoint FInputBridge::Cursor()
	{
		return FIntPoint(GInputCursorX.load(), GInputCursorY.load());
	}

	bool FInputBridge::Key(const FKeyEvent& InKeyEvent, bool bDown)
	{
		const uint32 Vk = InKeyEvent.GetKeyCode() & 0xFF;
		if (Vk == kVkF8) {
			if (bDown && !InKeyEvent.IsRepeat()) {
				FPioneerPuppet::Get().ToggleMcMode();
			}
			return true;
		}
		if (!GInputRouting) {
			return false;
		}
		FLink& Link = FLink::Get();
		// With a Minecraft screen up (chat, inventory, options) every key is Minecraft's, so typing
		// works and Esc closes the screen.
		if (!GInputMcScreen) {
			if (Vk == kVkEscape) {
				return false;  // Satisfactory's pause menu
			}
			if (Vk == kVkG) {
				return true;  // Satisfactory interact: Phase 5
			}
			if (Vk == kVkO) {
				if (bDown && !InKeyEvent.IsRepeat()) {
					PushReleaseAll();
					Link.PushInput(proto::kInOpenMenu, 0);
				}
				return true;
			}
		}
		if (const uint16 Sdl = kVkToSdl[Vk]) {
			Link.PushInput(proto::kInKey, Sdl, bDown ? 1 : 0);
		}
		if (bDown && GInputMcScreen) {
			if (const uint32 Ch = TypedCharacter(Vk)) {
				Link.PushInput(proto::kInText, 0, int32(Ch));
			}
		}
		return true;
	}

	bool FInputBridge::HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent)
	{
		return Key(InKeyEvent, true);
	}

	bool FInputBridge::HandleKeyUpEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent)
	{
		return Key(InKeyEvent, false);
	}

	bool FInputBridge::HandleMouseMoveEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent)
	{
		if (!GInputRouting) {
			return false;
		}
		const FVector2D Delta = MouseEvent.GetCursorDelta();
		if (GInputMcScreen) {
			// Minecraft's window is the same size as Satisfactory's viewport: move its cursor in pixels.
			const int32 X = FMath::Clamp(GInputCursorX.load() + int32(FMath::RoundToInt(Delta.X)), 0, GInputViewW.load() - 1);
			const int32 Y = FMath::Clamp(GInputCursorY.load() + int32(FMath::RoundToInt(Delta.Y)), 0, GInputViewH.load() - 1);
			GInputCursorX = X;
			GInputCursorY = Y;
			FLink::Get().PushInput(proto::kInCursor, 0, X, Y);
		} else if (GInputRawMouse) {
			// Whole counts to Minecraft; the remainder waits for the next event.
			GInputRawRestX += float(Delta.X);
			GInputRawRestY += float(Delta.Y);
			const int32 Dx = FMath::TruncToInt(GInputRawRestX), Dy = FMath::TruncToInt(GInputRawRestY);
			if (Dx != 0 || Dy != 0) {
				GInputRawRestX -= float(Dx);
				GInputRawRestY -= float(Dy);
				FLink::Get().PushInput(proto::kInMouseMove, 0, Dx, Dy);
			}
		} else {
			FScopeLock Lock(&GInputLookLock);
			GInputLookDx += float(Delta.X);
			GInputLookDy += float(Delta.Y);
		}
		return true;
	}

	bool FInputBridge::Button(const FPointerEvent& MouseEvent, bool bDown)
	{
		if (!GInputRouting) {
			return false;
		}
		const FKey Effecting = MouseEvent.GetEffectingButton();
		uint16 Sdl = 0;
		if (Effecting == EKeys::LeftMouseButton) Sdl = 1;
		else if (Effecting == EKeys::MiddleMouseButton) Sdl = 2;
		else if (Effecting == EKeys::RightMouseButton) Sdl = 3;
		else if (Effecting == EKeys::ThumbMouseButton) Sdl = 4;
		else if (Effecting == EKeys::ThumbMouseButton2) Sdl = 5;
		if (Sdl) {
			FLink::Get().PushInput(proto::kInMouseButton, Sdl, bDown ? 1 : 0);
		}
		return true;
	}

	bool FInputBridge::HandleMouseButtonDownEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent)
	{
		return Button(MouseEvent, true);
	}

	bool FInputBridge::HandleMouseButtonUpEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent)
	{
		return Button(MouseEvent, false);
	}

	bool FInputBridge::HandleMouseButtonDoubleClickEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent)
	{
		// Slate reports the second press of a double click as this instead of a button down.
		return Button(MouseEvent, true);
	}

	bool FInputBridge::HandleMouseWheelOrGestureEvent(FSlateApplication& SlateApp, const FPointerEvent& InWheelEvent, const FPointerEvent* InGestureEvent)
	{
		if (!GInputRouting) {
			return false;
		}
		const float Notches = InWheelEvent.GetWheelDelta();
		if (Notches != 0.0f) {
			FLink::Get().PushInput(proto::kInScroll, 0, int32(FMath::RoundToInt(Notches * 120.0f)));
		}
		return true;
	}
}
