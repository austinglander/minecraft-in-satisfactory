#include "PioneerPuppet.h"

#include "FGCharacterPlayer.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Components/CapsuleComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "CameraDriver.h"
#include "Collision.h"
#include "InputBridge.h"
#include "Link.h"
#include "SatisCraftory.h"

namespace satiscraftory
{
	namespace
	{
		// The pioneer's feet: the capsule's bottom, which is what Minecraft's player position means.
		FVector FeetOf(const ACharacter* Character)
		{
			const float HalfHeight = Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
			return Character->GetActorLocation() - FVector(0.0, 0.0, HalfHeight);
		}

		// A Satisfactory menu or screen owns input (pause menu, build menu, machine UIs, map...):
		// those show the mouse cursor.
		bool SatisfactoryUiOpen(const APlayerController* Controller)
		{
			return Controller && (Controller->ShouldShowMouseCursor() || Controller->IsPaused());
		}
	}

	FPioneerPuppet& FPioneerPuppet::Get()
	{
		static FPioneerPuppet Puppet;
		return Puppet;
	}

	AFGCharacterPlayer* FPioneerPuppet::Pioneer() const
	{
		return Puppet.Get();
	}

	void FPioneerPuppet::Tick(UWorld* World)
	{
		FLink& Link = FLink::Get();
		AFGCharacterPlayer* Pioneer = World ? Cast<AFGCharacterPlayer>(UGameplayStatics::GetPlayerCharacter(World, 0)) : nullptr;
		APlayerController* Controller = Pioneer ? Cast<APlayerController>(Pioneer->GetController()) : nullptr;

		// The pioneer changed (load, respawn): the old one isn't ours to restore any more.
		if (Puppet.Get() != Pioneer) {
			Puppet = Pioneer;
			bMcMode = false;
			FInputBridge::SetRouting(false, false, 1, 1);
			if (Pioneer) {
				UE_LOG(LogSatisCraftory, Log, TEXT("pioneer found: %s"), *Pioneer->GetName());
			}
		}

		// A (re)started Minecraft must be put where the pioneer is again, and must be sent all of
		// Satisfactory's collision again.
		const uint32 McPid = Link.McPid();
		if (McPid != LastMcPid) {
			LastMcPid = McPid;
			++TeleportSeq;
			FCameraDriver::Get().ResetHistory();
			if (McPid) {
				UE_LOG(LogSatisCraftory, Log, TEXT("Minecraft connected (pid %u)"), McPid);
				FCollision::Get().Reset();
			}
		}

		const bool bMcAlive = Link.McAlive();
		proto::McState Mc{};
		const bool bHaveMc = bMcAlive && Link.ReadMcState(Mc);
		const bool bMcScreen = bHaveMc && (Mc.flags & proto::kMcScreenOpen);
		const bool bUiOpen = SatisfactoryUiOpen(Controller);
		if (bHaveMc && Mc.sensitivity > 0.0f) {
			Sensitivity = Mc.sensitivity;
		}

		const bool bShouldBeMc = Pioneer && bWantMcMode && bMcAlive;
		if (Pioneer && bShouldBeMc != bMcMode) {
			if (bShouldBeMc) {
				Enter(Pioneer);
			} else {
				Leave(Pioneer);
			}
		}

		FVector2D Viewport(0, 0);
		if (World && World->GetGameViewport()) {
			World->GetGameViewport()->GetViewportSize(Viewport);
		}
		FInputBridge::SetRouting(bMcMode && !bUiOpen, bMcScreen, int32(Viewport.X), int32(Viewport.Y));

		// Mouse look with Minecraft's own formula, integrated here so the camera has no added latency
		// (Minecraft takes its look angles from us, as SkyCraft does).
		if (bMcMode) {
			float Dx = 0.0f, Dy = 0.0f;
			FInputBridge::ConsumeLook(Dx, Dy);
			if (!bMcScreen && !bUiOpen) {
				const float S = Sensitivity * 0.6f + 0.2f;
				const float Factor = S * S * S * 8.0f * 0.15f;
				LookYaw = FMath::Fmod(LookYaw + Dx * Factor, 360.0f);
				LookPitch = FMath::Clamp(LookPitch + Dy * Factor, -90.0f, 90.0f);
			}
		}

		proto::HostState State{};
		if (Pioneer) {
			State.flags |= proto::kHostInGame;
			const FVector Feet = FeetOf(Pioneer);
			const proto::Vec3d McFeet = proto::UeToMc({ Feet.X, Feet.Y, Feet.Z });
			State.posX = McFeet.x;
			State.posY = McFeet.y;
			State.posZ = McFeet.z;
			if (bMcMode) {
				State.yaw = LookYaw;
				State.pitch = LookPitch;
			} else {
				const FRotator View = Pioneer->GetControlRotation();
				State.yaw = proto::UeYawToMc(View.Yaw);
				State.pitch = proto::UePitchToMc(FRotator::NormalizeAxis(View.Pitch));
			}
		}
		if (bMcMode) {
			State.flags |= proto::kHostMcMode;
		}
		if (bUiOpen) {
			State.flags |= proto::kHostMenuOpen;
		}
		State.teleportSeq = TeleportSeq;
		State.viewportW = uint32(Viewport.X);
		State.viewportH = uint32(Viewport.Y);
		State.dayHour = 12.0f;  // Phase 6: Satisfactory's time of day

		// In Minecraft mode the pioneer goes where Minecraft's player is, once Minecraft has arrived at
		// the pioneer's spot (teleportAck) so the first frames don't yank it away; and the view is
		// Minecraft's eye.
		const bool bPuppeting = bMcMode && bHaveMc && (Mc.flags & proto::kMcInWorld) && Mc.teleportAck == TeleportSeq;
		if (bPuppeting) {
			const FCameraDriver::FPose Pose = FCameraDriver::Get().Interpolate(Mc);
			const proto::Vec3d Ue = proto::McToUe({ Pose.FeetX, Pose.FeetY, Pose.FeetZ });
			const float HalfHeight = Pioneer->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
			Pioneer->SetActorLocation(FVector(Ue.x, Ue.y, Ue.z + HalfHeight), false, nullptr, ETeleportType::TeleportPhysics);
			if (Controller) {
				Controller->SetControlRotation(FRotator(proto::McPitchToUe(LookPitch), proto::McYawToUe(LookYaw), 0.0));
			}
			FCameraDriver::Get().Apply(Controller, Pioneer, Pose, LookYaw, LookPitch, Mc.fovDeg);
			State.posX = Pose.FeetX;
			State.posY = Pose.FeetY;
			State.posZ = Pose.FeetZ;
		} else if (!bMcMode) {
			FCameraDriver::Get().Release(Controller, Pioneer);
		}
		if (bPuppeting != bWasPuppeting) {
			bWasPuppeting = bPuppeting;
			UE_LOG(LogSatisCraftory, Log, TEXT("puppet %s"), bPuppeting ? TEXT("on (Minecraft drives the pioneer)") : TEXT("off"));
		}

		State.collisionEpoch = FCollision::Get().Epoch();
		LastPlayerMc = { State.posX, State.posY, State.posZ };
		Link.WriteHostState(State);

		proto::McEvent Event{};
		while (Link.PopEvent(Event)) {
			if (Event.type == proto::kEvHello) {
				UE_LOG(LogSatisCraftory, Log, TEXT("hello from Minecraft"));
			}
		}

		const double Now = FPlatformTime::Seconds();
		if (Now >= NextStatusLog) {
			NextStatusLog = Now + 10.0;
			UE_LOG(LogSatisCraftory, Verbose, TEXT("status: pioneer=%d mcAlive=%d mcMode=%d ui=%d pos=(%.2f, %.2f, %.2f) look=(%.1f, %.1f)"),
				Pioneer != nullptr, bMcAlive, bMcMode, bUiOpen, State.posX, State.posY, State.posZ, LookYaw, LookPitch);
		}
	}

	void FPioneerPuppet::Enter(AFGCharacterPlayer* Pioneer)
	{
		bMcMode = true;
		++TeleportSeq;  // Minecraft's player starts where the pioneer stands, looking where it looks
		FCameraDriver::Get().ResetHistory();
		const FRotator View = Pioneer->GetControlRotation();
		LookYaw = proto::UeYawToMc(View.Yaw);
		LookPitch = FMath::Clamp(proto::UePitchToMc(FRotator::NormalizeAxis(View.Pitch)), -90.0f, 90.0f);
		// The pioneer stays in the world (creature aggro, hazards, triggers) but stops moving itself.
		Pioneer->GetCharacterMovement()->DisableMovement();
		UE_LOG(LogSatisCraftory, Log, TEXT("Minecraft mode ON"));
	}

	void FPioneerPuppet::Leave(AFGCharacterPlayer* Pioneer)
	{
		bMcMode = false;
		FInputBridge::SetRouting(false, false, 1, 1);
		FCameraDriver::Get().Release(Cast<APlayerController>(Pioneer->GetController()), Pioneer);
		Pioneer->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
		UE_LOG(LogSatisCraftory, Log, TEXT("Minecraft mode OFF (pioneer mode)"));
	}
}
