#include "CameraDriver.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Equipment/FGEquipment.h"
#include "FGCharacterPlayer.h"
#include "GameFramework/PlayerController.h"
#include "SatisCraftory.h"

#include <algorithm>
#include <cmath>

#include "Windows/AllowWindowsPlatformTypes.h"
#include <Windows.h>
#include "Windows/HideWindowsPlatformTypes.h"

namespace satiscraftory
{
	namespace
	{
		int64 QpcNow()
		{
			LARGE_INTEGER Now;
			::QueryPerformanceCounter(&Now);
			return Now.QuadPart;
		}

		int64 QpcFrequency()
		{
			static const int64 Freq = [] {
				LARGE_INTEGER F;
				::QueryPerformanceFrequency(&F);
				return F.QuadPart;
			}();
			return Freq;
		}

		FVector McToUeVec(double X, double Y, double Z)
		{
			const proto::Vec3d Ue = proto::McToUe({ X, Y, Z });
			return FVector(Ue.x, Ue.y, Ue.z);
		}
	}

	FCameraDriver& FCameraDriver::Get()
	{
		static FCameraDriver Driver;
		return Driver;
	}

	FCameraDriver::FPose FCameraDriver::Interpolate(const proto::McState& Mc)
	{
		FPose Pose;
		Pose.FeetX = Mc.x;
		Pose.FeetY = Mc.y;
		Pose.FeetZ = Mc.z;
		Pose.EyeHeight = Mc.eyeHeight > 0.0f ? Mc.eyeHeight : 1.62;
		Pose.BobPhase = Mc.bobPhase;
		Pose.BobAmount = Mc.bobAmount;
		if (Mc.tickQpc == 0 || Mc.tickMs <= 0.0f) {
			return Pose;
		}

		const double QpcPerMs = double(QpcFrequency()) / 1000.0;
		const int64 Period = FMath::Max<int64>(1, int64(std::llround(double(Mc.tickMs) * QpcPerMs)));
		const int64 Now = QpcNow();

		// Keep a short history of Minecraft's ticks and render slightly in the past, so the next tick
		// has always arrived before it's needed.
		if (History.empty() || History.back().S.tickQpc != Mc.tickQpc) {
			if (!History.empty() && Mc.tickQpc < History.back().S.tickQpc) {
				History.clear();  // Minecraft restarted
			}
			FTick Tick{ Mc, Mc.tickQpc, 1 };
			if (!History.empty()) {
				FTick& Last = History.back();
				const int64 N = std::llround(double(Mc.tickQpc - Last.At) / double(Period));
				const int64 Err = Mc.tickQpc - (Last.At + N * Period);
				if (N == 0 && Last.Slots >= 2) {
					// Minecraft ran two ticks in one frame and we saw both: the first one carries the
					// second's stamp. It belongs a tick earlier.
					Last.At -= Period;
					Last.Slots -= 1;
					Tick.At = Last.At + Period;
				} else if (N >= 1 && N <= 10 && std::llabs(Err) < Period * 3 / 10) {
					Tick.At = Last.At + N * Period + Err / 16;  // the rhythm is exact; the stamps are noisy
					Tick.Slots = int(N);
					StampOutliers = 0;
				} else if (N <= 10 && ++StampOutliers < 3) {
					Tick.Slots = int(FMath::Max<int64>(N, 1));
					Tick.At = Last.At + Tick.Slots * Period;  // one odd stamp (a hitch): keep the rhythm
				} else {
					StampOutliers = 0;  // lost the rhythm (a pause, a new tick rate): start from this stamp
				}
			}
			// Was it already due on our last frame? Then rendering had to wait for it.
			if (LastFrameQpc != 0) {
				if (!bTickDueInit) {
					TickDue.fill(RenderDelayMs - 1.0);
					bTickDueInit = true;
				}
				const double DueMs = double(LastFrameQpc - Tick.At) / QpcPerMs;
				if (DueMs < 30.0) {
					TickDue[TickDueNext++ % TickDue.size()] = DueMs;
				}
			}
			History.push_back(Tick);
			if (History.size() > 8) {
				History.pop_front();
			}
		}

		// The render delay follows how late ticks have been lately: it grows quickly and shrinks
		// slowly, too little to see either way.
		const double FrameMs = LastFrameQpc != 0 ? double(Now - LastFrameQpc) / QpcPerMs : 0.0;
		LastFrameQpc = Now;
		if (bTickDueInit) {
			const double Target = FMath::Clamp(*std::max_element(TickDue.begin(), TickDue.end()) + 1.0, 4.0, 30.0);
			const double Dt = FMath::Min(FrameMs, 100.0) / 1000.0;
			RenderDelayMs = Target > RenderDelayMs ? FMath::Min(Target, RenderDelayMs + 20.0 * Dt) : FMath::Max(Target, RenderDelayMs - 2.0 * Dt);
		}
		const int64 RenderQpc = Now - int64(std::llround(RenderDelayMs * QpcPerMs));

		// The feet go through each tick's start (prev) and end (cur) positions.
		size_t I = 0;
		for (size_t K = History.size(); K-- > 0;) {
			if (History[K].At <= RenderQpc) {
				I = K;
				break;
			}
		}
		const FTick& Tick = History[I];
		const FTick* Next = I + 1 < History.size() ? &History[I + 1] : nullptr;
		const double Ticks = double(RenderQpc - Tick.At) / double(Period);
		const double T = FMath::Clamp(Ticks, 0.0, 1.0);
		const proto::McState& S = Tick.S;
		Pose.FeetX = S.prevX + (S.curX - S.prevX) * T;
		Pose.FeetY = S.prevY + (S.curY - S.prevY) * T;
		Pose.FeetZ = S.prevZ + (S.curZ - S.prevZ) * T;
		Pose.EyeHeight = S.tickEyeO + (S.tickEye - S.tickEyeO) * T;
		Pose.BobPhase = -(S.walkDist + (S.walkDist - S.walkDistO) * float(T));
		Pose.BobAmount = S.bobO + (S.bob - S.bobO) * float(T);
		if (Ticks > 1.0 && Next) {
			// Past this tick's end, and the next tick we have starts later: Minecraft ran one we
			// never saw. Carry on from this tick's end to the next one's start.
			const proto::McState& N = Next->S;
			const double Gap = double(Next->At - (Tick.At + Period));
			const double U = Gap > 0.0 ? FMath::Clamp(double(RenderQpc - (Tick.At + Period)) / Gap, 0.0, 1.0) : 1.0;
			Pose.FeetX = S.curX + (N.prevX - S.curX) * U;
			Pose.FeetY = S.curY + (N.prevY - S.curY) * U;
			Pose.FeetZ = S.curZ + (N.prevZ - S.curZ) * U;
			Pose.EyeHeight = S.tickEye + (N.tickEyeO - S.tickEye) * U;
			const float EndPhase = -(S.walkDist + (S.walkDist - S.walkDistO));
			Pose.BobPhase = EndPhase + (-N.walkDist - EndPhase) * float(U);
			Pose.BobAmount = S.bob + (N.bobO - S.bob) * float(U);
		}
		if (Pose.EyeHeight <= 0.0) {
			Pose.EyeHeight = 1.62;
		}
		return Pose;
	}

	void FCameraDriver::Apply(APlayerController* Controller, AFGCharacterPlayer* Pioneer, const FPose& Pose, float McYaw, float McPitch, float VerticalFovDeg,
		uint32 CameraMode, float CameraDistance)
	{
		if (!Controller || !Pioneer) {
			return;
		}
		UWorld* World = Pioneer->GetWorld();
		if (!Camera.IsValid() || Camera->GetWorld() != World) {
			FActorSpawnParameters Params;
			Params.Name = MakeUniqueObjectName(World, ACameraActor::StaticClass(), TEXT("SatisCraftoryCamera"));
			Params.ObjectFlags |= RF_Transient;
			Camera = World->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform::Identity, Params);
			if (!Camera.IsValid()) {
				UE_LOG(LogSatisCraftory, Error, TEXT("camera: couldn't spawn the camera actor"));
				return;
			}
			Camera->GetCameraComponent()->bConstrainAspectRatio = false;
			UE_LOG(LogSatisCraftory, Log, TEXT("camera: spawned %s"), *Camera->GetName());
		}

		// Minecraft's walk bob (GameRenderer.bobView) as a camera offset: sway sideways, lift, and
		// dip the view (from SkyCraft).
		const float Phase = Pose.BobPhase * PI;
		const float Bob = Pose.BobAmount;
		const float SideBlocks = -FMath::Sin(Phase) * Bob * 0.5f;
		const float LiftBlocks = FMath::Abs(FMath::Cos(Phase) * Bob);
		const float BobPitchDeg = FMath::Abs(FMath::Cos(Phase - 0.2f) * Bob) * 5.0f;
		// The player's right in MC space: yaw 0 faces +Z (south), whose right is -X.
		const double YawRad = FMath::DegreesToRadians(double(McYaw));
		const double RightX = -FMath::Cos(YawRad), RightZ = -FMath::Sin(YawRad);
		FVector Eye = McToUeVec(Pose.FeetX + RightX * SideBlocks, Pose.FeetY + Pose.EyeHeight + LiftBlocks, Pose.FeetZ + RightZ * SideBlocks);

		// Minecraft's F5 camera (as SkyCraft): behind the player, or in front looking back at them, at
		// the distance Minecraft's own zoom collision allowed. Pull in at once (never through a wall),
		// ease back out so a ray grazing the ground can't shake it.
		const double Now = FPlatformTime::Seconds();
		const float Dt = LastApply > 0.0 ? float(FMath::Min(Now - LastApply, 0.1)) : 0.0f;
		LastApply = Now;
		const bool bMirrored = CameraMode == 2;
		const bool bDetached = CameraMode != 0 && CameraDistance > 0.0f;
		const float CamYaw = bMirrored ? McYaw + 180.0f : McYaw;
		const float LookPitch = bMirrored ? -McPitch : McPitch;
		if (!bDetached || ZoomMode != CameraMode || CameraDistance < Zoom) {
			Zoom = bDetached ? CameraDistance : 0.0f;
		} else {
			Zoom += (CameraDistance - Zoom) * (1.0f - FMath::Exp(-Dt / 0.2f));
		}
		ZoomMode = CameraMode;
		if (bDetached) {
			// Along the look direction without the walk bob (Minecraft tilts the view for the bob
			// around the camera itself).
			const FVector Forward = FRotator(proto::McPitchToUe(LookPitch), proto::McYawToUe(CamYaw), 0.0).Vector();
			Eye -= Forward * (Zoom * proto::kUnitsPerBlock);
		}
		FRotator Rotation(proto::McPitchToUe(LookPitch + BobPitchDeg), proto::McYawToUe(CamYaw), 0.0);
		if (CameraMode == proto::kCameraSkate) {
			// Skate 3's own camera, as Minecraft computed it (SkateMode), at its offset from the feet we draw
			// Steve at: locked to him, whatever the two games' frame clocks do (v9).
			Eye = McToUeVec(Pose.FeetX + SkateX, Pose.FeetY + SkateY, Pose.FeetZ + SkateZ);
			Rotation = FRotator(proto::McPitchToUe(SkatePitch), proto::McYawToUe(SkateYaw), 0.0);
			Zoom = 0.0f;
		}
		Camera->SetActorLocationAndRotation(Eye, Rotation);

		// Minecraft's FOV is vertical; Unreal's (by default) horizontal.
		if (VerticalFovDeg > 1.0f) {
			FVector2D Size(16, 9);
			if (const ULocalPlayer* Local = Controller->GetLocalPlayer(); Local && Local->ViewportClient) {
				Local->ViewportClient->GetViewportSize(Size);
			}
			const double Aspect = Size.Y > 0 ? Size.X / Size.Y : 16.0 / 9.0;
			const double HorizontalFov = FMath::RadiansToDegrees(2.0 * FMath::Atan(FMath::Tan(FMath::DegreesToRadians(VerticalFovDeg) * 0.5) * Aspect));
			Camera->GetCameraComponent()->SetFieldOfView(float(FMath::Clamp(HorizontalFov, 5.0, 170.0)));
		}

		if (Controller->GetViewTarget() != Camera.Get()) {
			Controller->SetViewTarget(Camera.Get());
			if (bApplied && ++ViewTargetResets <= 5) {
				UE_LOG(LogSatisCraftory, Warning, TEXT("camera: Satisfactory took the view back; taking it again (%d)"), ViewTargetResets);
			}
		}
		if (!bApplied) {
			UE_LOG(LogSatisCraftory, Log, TEXT("camera: Minecraft's view on"));
		}
		bApplied = true;

		// Minecraft draws the hands (Phase 2); the pioneer's own body and tools stay hidden.
		Pioneer->SetActorHiddenInGame(true);
		for (AFGEquipment* Equipment : Pioneer->GetActiveEquipments()) {
			if (Equipment) {
				Equipment->SetActorHiddenInGame(true);
			}
		}
	}

	void FCameraDriver::Release(APlayerController* Controller, AFGCharacterPlayer* Pioneer)
	{
		if (!bApplied) {
			return;
		}
		bApplied = false;
		if (Pioneer) {
			Pioneer->SetActorHiddenInGame(false);
			for (AFGEquipment* Equipment : Pioneer->GetActiveEquipments()) {
				if (Equipment) {
					Equipment->SetActorHiddenInGame(false);
				}
			}
			if (Controller && Controller->GetViewTarget() == Camera.Get()) {
				Controller->SetViewTarget(Pioneer);
			}
		}
		UE_LOG(LogSatisCraftory, Log, TEXT("camera: view back to the pioneer"));
	}
}
