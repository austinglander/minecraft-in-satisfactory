#pragma once

#include "CoreMinimal.h"
#include "satiscraftory_protocol.h"

#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <vector>

class AActor;
class UWorld;
struct FBodyInstance;

namespace satiscraftory
{
	// Streams Satisfactory's collision around the player to Minecraft (DESIGN.md section 5.1,
	// structure ported from SkyCraft's Collision):
	//
	// Game thread: picks which 8x8x8-block regions need (re)sending, asks Unreal's physics which
	// components in that box block a walking character, and copies their Chaos geometry
	// (heightfields, triangle meshes, convex hulls, boxes, spheres, capsules) out as triangles in
	// Minecraft space.
	// Worker thread: sends those triangles (the player's smooth collider) and voxelizes them into
	// 1/8-block occupancy masks (everything else), via the collision ring.
	class FCollision
	{
	public:
		static FCollision& Get();

		void Start();
		void Stop();
		// Drops everything; Minecraft clears its store when it sees the new epoch.
		void Reset();
		[[nodiscard]] uint32 Epoch() const { return EpochValue.load(); }
		// Once per frame, game thread. PlayerMc: the player's feet in Minecraft coordinates.
		void Update(UWorld* World, const AActor* Ignore, const proto::Vec3d& PlayerMc);

	private:
		struct FTri
		{
			float v[9];  // three vertices, MC space
			uint32 flags = 0;
		};
		struct FJob
		{
			int rx = 0, ry = 0, rz = 0;
			uint32 epoch = 0;
			bool clear = false;
			std::vector<FTri> tris;
		};

		void Harvest(UWorld* World, const AActor* Ignore, int Rx, int Ry, int Rz);
		void CollectBody(const FBodyInstance* Body, const float McLo[3], const float McHi[3], FJob& Job);

		void WorkerLoop();
		void SendTriangles(const FJob& Job);
		void Voxelize(const FJob& Job);
		void Send(const std::vector<uint8>& Payload, proto::ColType Type);

		std::mutex Mutex;
		std::condition_variable Cv;
		std::deque<FJob> Queue;
		std::thread Worker;
		std::atomic<bool> bStop{ false };

		std::atomic<uint32> EpochValue{ 1 };
		std::unordered_map<uint64, std::chrono::steady_clock::time_point> Harvested;
		std::vector<std::array<int, 3>> Offsets;
		TWeakObjectPtr<UWorld> LastWorld;
		std::atomic<uint64> RegionsSent{ 0 };
		std::atomic<uint64> TrianglesSent{ 0 };
		double NextStatsLog = 0.0;
	};
}
