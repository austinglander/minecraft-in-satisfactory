#pragma once

#include "CoreMinimal.h"
#include "satiscraftory_protocol.h"

#include <array>
#include <deque>

class ACameraActor;
class AFGCharacterPlayer;
class APlayerController;

namespace satiscraftory
{
	// Satisfactory's view in Minecraft mode (DESIGN.md section 6): Minecraft's eye, walk bob and FOV,
	// with the position interpolated between Minecraft's 20 Hz physics ticks on Satisfactory's own
	// frame clock (ported from SkyCraft's Game.cpp: a short tick history rendered slightly in the
	// past, so it's pure interpolation and never judders when the two games' frames drift).
	class FCameraDriver
	{
	public:
		struct FPose
		{
			double FeetX = 0, FeetY = 0, FeetZ = 0;  // MC coords
			double EyeHeight = 1.62;
			float BobPhase = 0.0f, BobAmount = 0.0f;
		};

		static FCameraDriver& Get();

		// Minecraft's player for this frame (call once per frame while Minecraft drives the pioneer).
		FPose Interpolate(const proto::McState& Mc);
		// Points Satisfactory's view at the pose (Minecraft look angles in degrees, vertical FOV).
		// CameraMode/CameraDistance: Minecraft's F5 camera (0 first person, 1 behind, 2 in front) and
		// how far from the eye Minecraft's own zoom collision let it go.
		void Apply(APlayerController* Controller, AFGCharacterPlayer* Pioneer, const FPose& Pose, float McYaw, float McPitch, float VerticalFovDeg,
			uint32 CameraMode, float CameraDistance);
		// Skate 3 mode's camera for the next Apply with CameraMode 3: offset from the feet (MC blocks), degrees.
		void SetSkateCamera(double X, double Y, double Z, float Yaw, float Pitch)
		{
			SkateX = X;
			SkateY = Y;
			SkateZ = Z;
			SkateYaw = Yaw;
			SkatePitch = Pitch;
		}
		// Gives the view and the pioneer's own body back.
		void Release(APlayerController* Controller, AFGCharacterPlayer* Pioneer);
		// Minecraft restarted or the pioneer was teleported: forget the tick history.
		void ResetHistory() { History.clear(); }

	private:
		struct FTick
		{
			proto::McState S;
			int64 At = 0;
			int Slots = 1;
		};

		std::deque<FTick> History;
		std::array<double, 64> TickDue{};
		size_t TickDueNext = 0;
		bool bTickDueInit = false;
		double RenderDelayMs = 8.0;
		int64 LastFrameQpc = 0;
		int StampOutliers = 0;

		TWeakObjectPtr<ACameraActor> Camera;
		float Zoom = 0.0f;
		uint32 ZoomMode = 0;
		double LastApply = 0.0;
		double SkateX = 0, SkateY = 0, SkateZ = 0;
		float SkateYaw = 0.0f, SkatePitch = 0.0f;
		bool bApplied = false;
		int ViewTargetResets = 0;
	};
}
