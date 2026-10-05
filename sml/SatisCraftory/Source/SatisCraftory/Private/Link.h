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

	private:
		template <class T>
		T* At(uint64 Off) const { return reinterpret_cast<T*>(Base + Off); }

		void* Mapping = nullptr;
		uint8* Base = nullptr;
	};
}
