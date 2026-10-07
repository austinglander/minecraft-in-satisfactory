#pragma once

#include "CoreMinimal.h"
#include "satiscraftory_protocol.h"

class UWorld;
class AFGCharacterPlayer;

namespace satiscraftory
{
	// The bridge between the pioneer and Minecraft's player (DESIGN.md section 6):
	//  - reports the pioneer and the look angles to Minecraft every frame (HostState);
	//  - in Minecraft mode, routes input to Minecraft, switches off the pioneer's own movement, puts it
	//    where Minecraft's player is and shows Minecraft's view (Minecraft is authoritative for
	//    position; look is integrated here for zero latency).
	class FPioneerPuppet
	{
	public:
		static FPioneerPuppet& Get();

		// Once per frame from the module ticker.
		void Tick(UWorld* World);

		// F8 (DESIGN.md D3: fallback/debug only once Pioneer tools exist).
		void ToggleMcMode() { bWantMcMode = !bWantMcMode; }
		[[nodiscard]] bool McMode() const { return bMcMode; }

		// After Tick: the pioneer (null outside a game) and the player's feet in Minecraft
		// coordinates (Minecraft's player in Minecraft mode, else the pioneer).
		[[nodiscard]] AFGCharacterPlayer* Pioneer() const;
		[[nodiscard]] proto::Vec3d PlayerMc() const { return LastPlayerMc; }

	private:
		void Enter(AFGCharacterPlayer* Pioneer);
		void Leave(AFGCharacterPlayer* Pioneer);

		bool bWantMcMode = false;
		bool bMcMode = false;
		uint32 TeleportSeq = 1;
		uint32 LastMcPid = 0;
		TWeakObjectPtr<AFGCharacterPlayer> Puppet;
		double NextStatusLog = 0.0;
		proto::Vec3d LastPlayerMc{ 0, 0, 0 };
		bool bWasPuppeting = false;
		bool bHidHud = false;
		FVector SteveFeet = FVector::ZeroVector;
		// Minecraft look angles (degrees), integrated from the mouse on this side.
		float LookYaw = 0.0f;
		float LookPitch = 0.0f;
		float Sensitivity = 0.5f;  // Minecraft's mouse sensitivity option, as Minecraft reports it
	};
}
