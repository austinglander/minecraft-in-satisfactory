#pragma once

#include "CoreMinimal.h"
#include "satiscraftory_protocol.h"

namespace satiscraftory
{
	// Owner of the shared-memory mapping (Satisfactory creates it; Minecraft opens it). Ported from
	// SkyCraft's Link.
	class FLink
	{
	public:
		static FLink& Get();

		bool Create();
		void Destroy();
		[[nodiscard]] bool Valid() const { return Base != nullptr; }

		// True if Minecraft has touched its heartbeat recently.
		[[nodiscard]] bool McAlive() const;
		void Heartbeat();
		// Process id Minecraft wrote when it opened the mapping (changes when Minecraft restarts).
		[[nodiscard]] uint32 McPid() const;

		// Seqlock write of Satisfactory -> MC state. Called once per Satisfactory frame.
		void WriteHostState(const proto::HostState& State);
		// Seqlock read of MC -> Satisfactory state. Returns false if no consistent snapshot was obtained.
		bool ReadMcState(proto::McState& Out) const;

		// Input ring (producer side). Drops the event if MC has fallen a full ring behind.
		void PushInput(proto::InputType Type, uint16 Code, int32 A = 0, int32 B = 0, int32 C = 0);
		// Event ring (consumer side). Returns false when empty.
		bool PopEvent(proto::McEvent& Out);

		// Collision ring (producer side, one thread only). Returns false if the ring is full.
		bool WriteCollision(proto::ColType Type, const void* Payload, uint32 Bytes);

		// World entities + block outline (seqlock read). Returns false on a torn read or no link.
		bool ReadWorldEntities(proto::WorldEntities& Out) const;

		// Render ring (consumer, game thread): calls Fn(type, payload, bytes) for each pending message,
		// up to about MaxBytes of payload. The payload points into shared memory (valid during Fn).
		void DrainRender(TFunctionRef<void(uint32, const uint8*, uint32)> Fn, uint64 MaxBytes);

		// Overlay triple buffer (consumer side). If a newer frame is available, swaps it into the front
		// slot and returns true. FrontPixels/FrontHeader describe the current front slot.
		bool AcquireOverlayFrame();
		// Minecraft (re)connected: its writer starts at slot 1, so restart the swap from scratch.
		void ResetOverlay();
		[[nodiscard]] const uint8* FrontPixels() const;
		[[nodiscard]] const proto::OverlaySlotHdr* FrontHeader() const;

	private:
		template <class T>
		T* At(uint64 Off) const { return reinterpret_cast<T*>(Base + Off); }

		void* Mapping = nullptr;
		uint8* Base = nullptr;
		uint32 OverlayFront = 2;
	};
}
