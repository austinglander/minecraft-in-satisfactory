#include "Collision.h"

#include "Chaos/Box.h"
#include "Chaos/Capsule.h"
#include "Chaos/Convex.h"
#include "Chaos/HeightField.h"
#include "Chaos/ImplicitObject.h"
#include "Chaos/ImplicitObjectScaled.h"
#include "Chaos/Sphere.h"
#include "Chaos/TriangleMeshImplicitObject.h"
#include "CollisionQueryParams.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Link.h"
#include "PhysicsEngine/BodyInstance.h"
#include "PhysicsProxy/SingleParticlePhysicsProxy.h"
#include "SatisCraftory.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <unordered_set>

namespace satiscraftory
{
	using Clock = std::chrono::steady_clock;
	using namespace std::chrono_literals;

	namespace
	{
		constexpr int kRegionSize = proto::kColRegionSize;
		constexpr int kRadius = 5;  // regions around the player horizontally
		constexpr int kBelow = 3;   // regions below the player
		constexpr int kAbove = 2;   // regions above the player
		constexpr int kGrid = kRegionSize * 8;  // voxels per region edge (64)
		constexpr auto kRefreshNear = 1000ms;   // re-send regions next to the player this often (doors, building)
		constexpr double kFrameBudgetSeconds = 0.0025;
		constexpr int kMaxHarvestsPerFrame = 3;
		constexpr float kSteepMin = 0.1f;    // |n.y| below this is a wall: keep it fine-grained
		constexpr float kSteepMax = 0.643f;  // |n.y| below this (steeper than ~50 deg) gets block-coarsened

		uint64 RegionKey(int X, int Y, int Z)
		{
			return (uint64(uint32(X) & 0x1FFFFF) << 42) | (uint64(uint32(Y) & 0x1FFFFF) << 21) | uint64(uint32(Z) & 0x1FFFFF);
		}

		inline void Sub(const float* a, const float* b, float* o) { o[0] = a[0] - b[0], o[1] = a[1] - b[1], o[2] = a[2] - b[2]; }
		inline void Cross(const float* a, const float* b, float* o)
		{
			o[0] = a[1] * b[2] - a[2] * b[1];
			o[1] = a[2] * b[0] - a[0] * b[2];
			o[2] = a[0] * b[1] - a[1] * b[0];
		}
		inline float Dot(const float* a, const float* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

		bool Finite(const float* V, int N)
		{
			for (int i = 0; i < N; ++i) {
				if (!std::isfinite(V[i])) {
					return false;
				}
			}
			return true;
		}

		bool Overlaps(const float* aLo, const float* aHi, const float* bLo, const float* bHi)
		{
			return aLo[0] <= bHi[0] && aHi[0] >= bLo[0] && aLo[1] <= bHi[1] && aHi[1] >= bLo[1] && aLo[2] <= bHi[2] && aHi[2] >= bLo[2];
		}

		// ---- triangle / box overlap (Akenine-Moller SAT), voxel units (from SkyCraft) ---------
		bool AxisTest(const float* v0, const float* v1, const float* v2, const float* axis, float h)
		{
			const float p0 = Dot(v0, axis), p1 = Dot(v1, axis), p2 = Dot(v2, axis);
			const float mn = std::min({ p0, p1, p2 }), mx = std::max({ p0, p1, p2 });
			const float r = h * (std::fabs(axis[0]) + std::fabs(axis[1]) + std::fabs(axis[2]));
			return !(mn > r || mx < -r);
		}

		bool TriBoxOverlap(const float* c, float h, const float* ta, const float* tb, const float* tc, const float* n)
		{
			float v0[3], v1[3], v2[3];
			Sub(ta, c, v0);
			Sub(tb, c, v1);
			Sub(tc, c, v2);
			for (int i = 0; i < 3; ++i) {
				const float mn = std::min({ v0[i], v1[i], v2[i] }), mx = std::max({ v0[i], v1[i], v2[i] });
				if (mn > h || mx < -h) {
					return false;
				}
			}
			const float d = Dot(n, v0);
			const float r = h * (std::fabs(n[0]) + std::fabs(n[1]) + std::fabs(n[2]));
			if (std::fabs(d) > r) {
				return false;
			}
			float e[3][3];
			Sub(v1, v0, e[0]);
			Sub(v2, v1, e[1]);
			Sub(v0, v2, e[2]);
			static constexpr float kAxes[3][3] = { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } };
			for (auto& edge : e) {
				for (auto& unit : kAxes) {
					float axis[3];
					Cross(edge, unit, axis);
					if (!AxisTest(v0, v1, v2, axis, h)) {
						return false;
					}
				}
			}
			return true;
		}

		// Unreal world position (cm, Z up) -> Minecraft (blocks, Y up).
		void UeToMcF(const FVector& P, float* Out)
		{
			const proto::Vec3d Mc = proto::UeToMc({ P.X, P.Y, P.Z });
			Out[0] = float(Mc.x);
			Out[1] = float(Mc.y);
			Out[2] = float(Mc.z);
		}
	}

	FCollision& FCollision::Get()
	{
		static FCollision Collision;
		return Collision;
	}

	void FCollision::Start()
	{
		if (Worker.joinable()) {
			return;
		}
		for (int dx = -kRadius; dx <= kRadius; ++dx) {
			for (int dz = -kRadius; dz <= kRadius; ++dz) {
				for (int dy = -kBelow; dy <= kAbove; ++dy) {
					Offsets.push_back({ dx, dy, dz });
				}
			}
		}
		std::ranges::sort(Offsets, {}, [](const auto& o) { return o[0] * o[0] + o[2] * o[2] + o[1] * o[1] * 2; });
		bStop = false;
		Worker = std::thread([this] { WorkerLoop(); });
	}

	void FCollision::Stop()
	{
		if (!Worker.joinable()) {
			return;
		}
		{
			std::scoped_lock Lock(Mutex);
			bStop = true;
			Queue.clear();
		}
		Cv.notify_one();
		Worker.join();
	}

	void FCollision::Reset()
	{
		const uint32 NewEpoch = EpochValue.fetch_add(1) + 1;
		Harvested.clear();
		std::scoped_lock Lock(Mutex);
		Queue.clear();
		FJob Job;
		Job.clear = true;
		Job.epoch = NewEpoch;
		Queue.push_back(std::move(Job));
		Cv.notify_one();
		UE_LOG(LogSatisCraftory, Log, TEXT("collision: reset (epoch %u)"), NewEpoch);
	}

	void FCollision::Update(UWorld* World, const AActor* Ignore, const proto::Vec3d& PlayerMc)
	{
		if (!World) {
			return;
		}
		if (LastWorld.Get() != World) {
			LastWorld = World;
			Reset();  // a different map (or a reload): everything Minecraft has is stale
		}

		const int Prx = int(std::floor(PlayerMc.x / kRegionSize));
		const int Pry = int(std::floor(PlayerMc.y / kRegionSize));
		const int Prz = int(std::floor(PlayerMc.z / kRegionSize));
		const auto Now = Clock::now();
		const double Start = FPlatformTime::Seconds();
		int Done = 0;
		for (const auto& O : Offsets) {
			const int Rx = Prx + O[0], Ry = Pry + O[1], Rz = Prz + O[2];
			const uint64 Key = RegionKey(Rx, Ry, Rz);
			const auto It = Harvested.find(Key);
			const bool bNear = std::abs(O[0]) <= 1 && std::abs(O[2]) <= 1 && O[1] >= -1 && O[1] <= 0;
			if (It != Harvested.end() && !(bNear && Now - It->second > kRefreshNear)) {
				continue;
			}
			Harvest(World, Ignore, Rx, Ry, Rz);
			Harvested[Key] = Now;
			if (++Done >= kMaxHarvestsPerFrame || FPlatformTime::Seconds() - Start > kFrameBudgetSeconds) {
				break;
			}
		}
		// Bound memory: drop bookkeeping for far-away regions.
		if (Harvested.size() > Offsets.size() * 4) {
			Harvested.clear();
		}

		const double T = FPlatformTime::Seconds();
		if (T >= NextStatsLog) {
			NextStatsLog = T + 30.0;
			UE_LOG(LogSatisCraftory, Log, TEXT("collision: %llu regions, %llu triangles sent so far (epoch %u)"), RegionsSent.load(), TrianglesSent.load(), Epoch());
		}
	}

	void FCollision::Harvest(UWorld* World, const AActor* Ignore, int Rx, int Ry, int Rz)
	{
		FJob Job;
		Job.rx = Rx;
		Job.ry = Ry;
		Job.rz = Rz;
		Job.epoch = Epoch();
		const float Margin = 0.25f;
		const float Lo[3] = { float(Rx * kRegionSize) - Margin, float(Ry * kRegionSize) - Margin, float(Rz * kRegionSize) - Margin };
		const float Hi[3] = { float((Rx + 1) * kRegionSize) + Margin, float((Ry + 1) * kRegionSize) + Margin, float((Rz + 1) * kRegionSize) + Margin };

		// The region as an Unreal box (MC x -> UE X, MC z -> UE Y, MC y -> UE Z).
		const FVector UeLo(Lo[0] * proto::kUnitsPerBlock, Lo[2] * proto::kUnitsPerBlock, Lo[1] * proto::kUnitsPerBlock);
		const FVector UeHi(Hi[0] * proto::kUnitsPerBlock, Hi[2] * proto::kUnitsPerBlock, Hi[1] * proto::kUnitsPerBlock);
		const FVector Centre = (UeLo + UeHi) * 0.5;
		const FVector Half = (UeHi - UeLo) * 0.5;

		// Everything here that blocks a walking character: the landscape, buildings (instanced
		// ones report one result per instance), rocks, trees...
		FCollisionQueryParams Params(SCENE_QUERY_STAT(SatisCraftoryCollision), false);
		if (Ignore) {
			Params.AddIgnoredActor(Ignore);
		}
		TArray<FOverlapResult> Results;
		World->OverlapMultiByChannel(Results, Centre, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeBox(Half), Params);

		std::unordered_set<const FBodyInstance*> Seen;
		for (const FOverlapResult& Result : Results) {
			if (!Result.bBlockingHit) {
				continue;
			}
			UPrimitiveComponent* Component = Result.GetComponent();
			if (!Component || Component->IsSimulatingPhysics()) {
				continue;  // loose physics objects move; they're not world geometry
			}
			if (Component->GetOwner() && Component->GetOwner()->Tags.Contains(TEXT("SatisCraftory"))) {
				continue;  // Minecraft's own blocks (their Satisfactory collision): Minecraft has them already
			}
			if (Cast<APawn>(Component->GetOwner())) {
				continue;  // creatures and vehicles' drivers become Minecraft entities, not walls (Phase 4)
			}
			const FBodyInstance* Body = Component->GetBodyInstance(NAME_None, true, Result.ItemIndex);
			if (!Body || !Seen.insert(Body).second) {
				continue;
			}
			CollectBody(Body, Lo, Hi, Job);
		}

		std::scoped_lock Lock(Mutex);
		Queue.push_back(std::move(Job));
		Cv.notify_one();
	}

	void FCollision::CollectBody(const FBodyInstance* Body, const float McLo[3], const float McHi[3], FJob& Job)
	{
		Chaos::FSingleParticlePhysicsProxy* Proxy = Body->GetPhysicsActor();
		if (!Proxy) {
			return;
		}
		const auto& Api = Proxy->GetGameThreadAPI();
		const Chaos::FImplicitObject* Geometry = Api.GetGeometry();
		if (!Geometry) {
			return;
		}
		const Chaos::FRigidTransform3 ParticleXf(Api.X(), Api.R());

		// The region in Unreal space, for culling inside big meshes / heightfields.
		const FVector UeLo(McLo[0] * proto::kUnitsPerBlock, McLo[2] * proto::kUnitsPerBlock, McLo[1] * proto::kUnitsPerBlock);
		const FVector UeHi(McHi[0] * proto::kUnitsPerBlock, McHi[2] * proto::kUnitsPerBlock, McHi[1] * proto::kUnitsPerBlock);

		auto Emit = [&](const FVector& A, const FVector& B, const FVector& C, uint32 Flags) {
			FTri T;
			UeToMcF(A, T.v);
			UeToMcF(B, T.v + 3);
			UeToMcF(C, T.v + 6);
			T.flags = Flags;
			if (Finite(T.v, 9)) {
				Job.tris.push_back(T);
			}
		};
		// Local-space bounds of the region under Xf (Xf may carry scale).
		auto LocalBounds = [&](const FTransform& Xf) {
			Chaos::FAABB3 Box = Chaos::FAABB3::EmptyAABB();
			for (int i = 0; i < 8; ++i) {
				const FVector Corner((i & 1) ? UeHi.X : UeLo.X, (i & 2) ? UeHi.Y : UeLo.Y, (i & 4) ? UeHi.Z : UeLo.Z);
				Box.GrowToInclude(Xf.InverseTransformPosition(Corner));
			}
			return Box;
		};
		auto EmitBox = [&](const FTransform& Xf, const FVector& Min, const FVector& Max) {
			FVector C[8];
			for (int i = 0; i < 8; ++i) {
				C[i] = Xf.TransformPosition(FVector((i & 1) ? Max.X : Min.X, (i & 2) ? Max.Y : Min.Y, (i & 4) ? Max.Z : Min.Z));
			}
			static constexpr int kFaces[6][4] = { { 0, 1, 3, 2 }, { 4, 5, 7, 6 }, { 0, 1, 5, 4 }, { 2, 3, 7, 6 }, { 0, 2, 6, 4 }, { 1, 3, 7, 5 } };
			for (const auto& F : kFaces) {
				Emit(C[F[0]], C[F[1]], C[F[2]], 0);
				Emit(C[F[0]], C[F[2]], C[F[3]], 0);
			}
		};

		Geometry->VisitLeafObjects([&](const Chaos::FImplicitObject* Leaf, const Chaos::FRigidTransform3& LeafXf, int32, int32, int32) {
			if (!Leaf) {
				return;
			}
			const FTransform World = LeafXf * ParticleXf;
			const Chaos::EImplicitObjectType Type = Chaos::GetInnerType(Leaf->GetType());
			Chaos::FVec3 Scale(1);
			Chaos::FReal Margin = 0;
			switch (Type) {
			case Chaos::ImplicitObjectType::Box:
				if (const auto* Box = Chaos::UnwrapImplicit<Chaos::FImplicitBox3>(*Leaf, Scale, Margin)) {
					FTransform Xf = World;
					Xf.SetScale3D(FVector(Scale));
					EmitBox(Xf, FVector(Box->Min()), FVector(Box->Max()));
				}
				break;
			case Chaos::ImplicitObjectType::Sphere:
				if (const auto* Sphere = Chaos::UnwrapImplicit<Chaos::FImplicitSphere3>(*Leaf, Scale, Margin)) {
					FTransform Xf = World;
					Xf.SetScale3D(FVector(Scale));
					const FVector C(Sphere->GetCenter());
					const FVector R(Sphere->GetRadius());
					EmitBox(Xf, C - R, C + R);
				}
				break;
			case Chaos::ImplicitObjectType::Capsule:
				if (const auto* Capsule = Chaos::UnwrapImplicit<Chaos::FCapsule>(*Leaf, Scale, Margin)) {
					// As a box around the capsule, aligned with its axis.
					FTransform Xf = World;
					Xf.SetScale3D(FVector(Scale));
					const FVector X1(Capsule->GetX1()), X2(Capsule->GetX2());
					const double R = Capsule->GetRadius();
					const FVector Axis = (X2 - X1).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
					const FQuat Align = FQuat::FindBetweenNormals(FVector::UpVector, Axis);
					const double HalfLen = (X2 - X1).Size() * 0.5 + R;
					const FTransform Local(Align, (X1 + X2) * 0.5);
					EmitBox(Local * Xf, FVector(-R, -R, -HalfLen), FVector(R, R, HalfLen));
				}
				break;
			case Chaos::ImplicitObjectType::Convex:
				if (const auto* Convex = Chaos::UnwrapImplicit<Chaos::FImplicitConvex3>(*Leaf, Scale, Margin)) {
					FTransform Xf = World;
					Xf.SetScale3D(FVector(Scale));
					for (int32 Plane = 0; Plane < Convex->NumPlanes(); ++Plane) {
						const int32 N = Convex->NumPlaneVertices(Plane);
						if (N < 3) {
							continue;
						}
						const FVector A = Xf.TransformPosition(FVector(Convex->GetVertex(Convex->GetPlaneVertex(Plane, 0))));
						for (int32 V = 1; V + 1 < N; ++V) {
							const FVector B = Xf.TransformPosition(FVector(Convex->GetVertex(Convex->GetPlaneVertex(Plane, V))));
							const FVector C = Xf.TransformPosition(FVector(Convex->GetVertex(Convex->GetPlaneVertex(Plane, V + 1))));
							Emit(A, B, C, 0);
						}
					}
				}
				break;
			case Chaos::ImplicitObjectType::TriangleMesh:
				if (const auto* Mesh = Chaos::UnwrapImplicit<Chaos::FTriangleMeshImplicitObject>(*Leaf, Scale, Margin)) {
					FTransform Xf = World;
					Xf.SetScale3D(FVector(Scale));
					Mesh->VisitTriangles(LocalBounds(Xf), Xf, [&](const Chaos::FTriangle& T, int32, int32, int32, int32) {
						Emit(FVector(T.GetVertex(0)), FVector(T.GetVertex(1)), FVector(T.GetVertex(2)), 0);
					});
				}
				break;
			case Chaos::ImplicitObjectType::HeightField:
				if (const auto* Field = Chaos::UnwrapImplicit<Chaos::FHeightField>(*Leaf, Scale, Margin)) {
					// Heightfield points come out already scaled; the transform is rigid.
					FTransform Xf = World;
					Xf.SetScale3D(FVector::OneVector);
					Field->VisitTriangles(LocalBounds(Xf), Xf, [&](const Chaos::FTriangle& T, int32, int32, int32, int32) {
						Emit(FVector(T.GetVertex(0)), FVector(T.GetVertex(1)), FVector(T.GetVertex(2)), proto::kTriTerrain);
					});
				}
				break;
			default: {
				static std::unordered_set<int> Logged;
				if (Logged.insert(Type).second) {
					UE_LOG(LogSatisCraftory, Warning, TEXT("collision: skipping unsupported Chaos shape type %d"), int(Type));
				}
				break;
			}
			}
		});
	}

	// ---- worker -----------------------------------------------------------------------------

	void FCollision::WorkerLoop()
	{
		while (true) {
			FJob Job;
			{
				std::unique_lock Lock(Mutex);
				Cv.wait(Lock, [this] { return bStop.load() || !Queue.empty(); });
				if (bStop) {
					return;
				}
				Job = std::move(Queue.front());
				Queue.pop_front();
			}
			if (Job.clear) {
				std::vector<uint8> Payload(4);
				std::memcpy(Payload.data(), &Job.epoch, 4);
				Send(Payload, proto::kColClear);
			} else if (Job.epoch == EpochValue.load()) {
				SendTriangles(Job);
				Voxelize(Job);
				++RegionsSent;
			}
		}
	}

	void FCollision::Send(const std::vector<uint8>& Payload, proto::ColType Type)
	{
		FLink& Link = FLink::Get();
		for (int Attempt = 0; Attempt < 2000 && !bStop; ++Attempt) {
			if (Link.WriteCollision(Type, Payload.data(), uint32(Payload.size()))) {
				return;
			}
			std::this_thread::sleep_for(1ms);  // ring full: Minecraft is behind (or not running)
		}
		UE_LOG(LogSatisCraftory, Warning, TEXT("collision ring stayed full; dropped a message"));
	}

	void FCollision::SendTriangles(const FJob& Job)
	{
		const float Lo[3] = { float(Job.rx * kRegionSize) - 0.5f, float(Job.ry * kRegionSize) - 0.5f, float(Job.rz * kRegionSize) - 0.5f };
		const float Hi[3] = { Lo[0] + kRegionSize + 1.0f, Lo[1] + kRegionSize + 1.0f, Lo[2] + kRegionSize + 1.0f };
		std::vector<proto::ColTri> Out;
		Out.reserve(Job.tris.size());
		for (const FTri& T : Job.tris) {
			float TLo[3], THi[3];
			for (int k = 0; k < 3; ++k) {
				TLo[k] = std::min({ T.v[k], T.v[3 + k], T.v[6 + k] });
				THi[k] = std::max({ T.v[k], T.v[3 + k], T.v[6 + k] });
			}
			if (Overlaps(TLo, THi, Lo, Hi)) {
				proto::ColTri C{};
				std::memcpy(C.v, T.v, sizeof(C.v));
				C.flags = T.flags;
				Out.push_back(C);
			}
		}
		proto::ColRegion Header{};
		Header.minX = Job.rx * kRegionSize;
		Header.minY = Job.ry * kRegionSize;
		Header.minZ = Job.rz * kRegionSize;
		Header.maxX = Header.minX + kRegionSize - 1;
		Header.maxY = Header.minY + kRegionSize - 1;
		Header.maxZ = Header.minZ + kRegionSize - 1;
		Header.epoch = Job.epoch;
		Header.count = uint32(Out.size());
		std::vector<uint8> Payload(sizeof(Header) + Out.size() * sizeof(proto::ColTri));
		std::memcpy(Payload.data(), &Header, sizeof(Header));
		if (!Out.empty()) {
			std::memcpy(Payload.data() + sizeof(Header), Out.data(), Out.size() * sizeof(proto::ColTri));
		}
		TrianglesSent += Out.size();
		Send(Payload, proto::kColTris);
	}

	void FCollision::Voxelize(const FJob& Job)
	{
		constexpr int G = kGrid;
		std::vector<uint64> Solid(G * G, 0), Steep(G * G, 0);
		auto Set = [&](std::vector<uint64>& Grid, int x, int y, int z) { Grid[y * G + z] |= 1ull << x; };

		const float Ox = float(Job.rx * kRegionSize), Oy = float(Job.ry * kRegionSize), Oz = float(Job.rz * kRegionSize);
		auto ToVoxel = [&](const float* Mc, float* Out) {
			Out[0] = (Mc[0] - Ox) * 8.0f;
			Out[1] = (Mc[1] - Oy) * 8.0f;
			Out[2] = (Mc[2] - Oz) * 8.0f;
		};
		auto ClampLo = [](float v) { return std::clamp(int(std::floor(v)), 0, G - 1); };
		auto ClampHi = [](float v) { return std::clamp(int(std::ceil(v)) - 1, 0, G - 1); };

		// Plane-guided SAT test so big triangles cost O(area) instead of O(volume) (from SkyCraft).
		for (const FTri& Tri : Job.tris) {
			float a[3], b[3], c[3];
			ToVoxel(Tri.v, a);
			ToVoxel(Tri.v + 3, b);
			ToVoxel(Tri.v + 6, c);
			float lo[3], hi[3];
			for (int i = 0; i < 3; ++i) {
				lo[i] = std::min({ a[i], b[i], c[i] });
				hi[i] = std::max({ a[i], b[i], c[i] });
			}
			if (hi[0] < 0 || hi[1] < 0 || hi[2] < 0 || lo[0] > G || lo[1] > G || lo[2] > G) {
				continue;
			}
			float e1[3], e2[3], n[3];
			Sub(b, a, e1);
			Sub(c, a, e2);
			Cross(e1, e2, n);
			const float len = std::sqrt(Dot(n, n));
			if (len < 1e-9f) {
				continue;
			}
			n[0] /= len, n[1] /= len, n[2] /= len;
			const float ny = std::fabs(n[1]);
			const bool bFlat = ny >= kSteepMax || ny < kSteepMin;
			auto& Grid = bFlat ? Solid : Steep;

			int dom = 0;
			if (std::fabs(n[1]) > std::fabs(n[dom])) dom = 1;
			if (std::fabs(n[2]) > std::fabs(n[dom])) dom = 2;
			const int u = (dom + 1) % 3, v = (dom + 2) % 3;
			const float d = Dot(n, a);
			const float r = 0.5f * (std::fabs(n[0]) + std::fabs(n[1]) + std::fabs(n[2]));
			const int iu0 = ClampLo(lo[u]), iu1 = ClampHi(hi[u]), iv0 = ClampLo(lo[v]), iv1 = ClampHi(hi[v]);
			const int id0 = ClampLo(lo[dom]), id1 = ClampHi(hi[dom]);
			for (int iu = iu0; iu <= iu1; ++iu) {
				for (int iv = iv0; iv <= iv1; ++iv) {
					const float cu = iu + 0.5f, cv = iv + 0.5f;
					const float s0 = (d - r - n[u] * cu - n[v] * cv) / n[dom];
					const float s1 = (d + r - n[u] * cu - n[v] * cv) / n[dom];
					const int a0 = std::max(id0, int(std::floor(std::min(s0, s1) - 0.5f)));
					const int a1 = std::min(id1, int(std::ceil(std::max(s0, s1) - 0.5f)));
					for (int id = a0; id <= a1; ++id) {
						float cen[3];
						cen[dom] = id + 0.5f;
						cen[u] = cu;
						cen[v] = cv;
						if (TriBoxOverlap(cen, 0.5f, a, b, c, n)) {
							int p[3];
							p[dom] = id, p[u] = iu, p[v] = iv;
							Set(Grid, p[0], p[1], p[2]);
						}
					}
				}
			}
		}

		// Steep (50-84 degree) surfaces: snap to whole-block footprints so the risers between
		// neighbouring columns exceed MC's 0.6 step height (a cliff made of blocks).
		for (int by = 0; by < kRegionSize; ++by) {
			for (int bz = 0; bz < kRegionSize; ++bz) {
				for (int bx = 0; bx < kRegionSize; ++bx) {
					const uint64 XMask = 0xFFull << (bx * 8);
					int MinY = 99, MaxY = -1;
					for (int y = by * 8; y < by * 8 + 8; ++y) {
						for (int z = bz * 8; z < bz * 8 + 8; ++z) {
							if (Steep[y * G + z] & XMask) {
								MinY = std::min(MinY, y);
								MaxY = std::max(MaxY, y);
							}
						}
					}
					for (int y = MinY; y <= MaxY; ++y) {
						for (int z = bz * 8; z < bz * 8 + 8; ++z) {
							Solid[y * G + z] |= XMask;
						}
					}
				}
			}
		}

		// Pack non-empty blocks.
		std::vector<proto::ColBlock> Blocks;
		Blocks.reserve(64);
		for (int by = 0; by < kRegionSize; ++by) {
			for (int bz = 0; bz < kRegionSize; ++bz) {
				for (int bx = 0; bx < kRegionSize; ++bx) {
					proto::ColBlock Blk{};
					bool bAny = false;
					for (int sy = 0; sy < 8; ++sy) {
						uint64 Layer = 0;
						for (int sz = 0; sz < 8; ++sz) {
							const uint64 Row = (Solid[(by * 8 + sy) * G + (bz * 8 + sz)] >> (bx * 8)) & 0xFF;
							Layer |= Row << (sz * 8);
						}
						Blk.bits[sy] = Layer;
						bAny |= Layer != 0;
					}
					if (bAny) {
						Blk.x = Job.rx * kRegionSize + bx;
						Blk.y = Job.ry * kRegionSize + by;
						Blk.z = Job.rz * kRegionSize + bz;
						Blocks.push_back(Blk);
					}
				}
			}
		}

		proto::ColRegion Header{};
		Header.minX = Job.rx * kRegionSize;
		Header.minY = Job.ry * kRegionSize;
		Header.minZ = Job.rz * kRegionSize;
		Header.maxX = Header.minX + kRegionSize - 1;
		Header.maxY = Header.minY + kRegionSize - 1;
		Header.maxZ = Header.minZ + kRegionSize - 1;
		Header.epoch = Job.epoch;
		Header.count = uint32(Blocks.size());
		std::vector<uint8> Payload(sizeof(Header) + Blocks.size() * sizeof(proto::ColBlock));
		std::memcpy(Payload.data(), &Header, sizeof(Header));
		if (!Blocks.empty()) {
			std::memcpy(Payload.data() + sizeof(Header), Blocks.data(), Blocks.size() * sizeof(proto::ColBlock));
		}
		Send(Payload, proto::kColRegion);
	}
}
