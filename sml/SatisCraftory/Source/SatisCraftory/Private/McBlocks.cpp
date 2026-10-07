#include "McBlocks.h"

#include "Components/PointLightComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Link.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "McRender.h"
#include "ProceduralMeshComponent.h"
#include "SatisCraftory.h"

namespace satiscraftory
{
	namespace
	{
		constexpr int32 kBuildsPerFrame = 16;
		constexpr int32 kCollisionBuildsPerFrame = 8;
		constexpr int32 kMaxLights = 32;
		constexpr double kLightRange = 48.0;  // blocks

		// Minecraft (blocks, Y up) -> Unreal (cm, Z up), relative.
		FVector McToUeRel(double X, double Y, double Z)
		{
			return FVector(X * proto::kUnitsPerBlock, Z * proto::kUnitsPerBlock, Y * proto::kUnitsPerBlock);
		}

		// Flat per-triangle normals; outward after the Y/Z mirror is (C - A) x (B - A) (see McRender).
		void ComputeFlatNormals(const TArray<FVector>& Positions, const TArray<int32>& Indices, TArray<FVector>& Normals)
		{
			Normals.SetNumUninitialized(Positions.Num());
			for (int32 I = 0; I + 2 < Indices.Num(); I += 3) {
				const FVector& A = Positions[Indices[I]];
				const FVector& B = Positions[Indices[I + 1]];
				const FVector& C = Positions[Indices[I + 2]];
				const FVector N = FVector::CrossProduct(C - A, B - A).GetSafeNormal();
				Normals[Indices[I]] = N;
				Normals[Indices[I + 1]] = N;
				Normals[Indices[I + 2]] = N;
			}
		}

		// A quad (corners in order) as two triangles in Minecraft's winding.
		void AddQuad(TArray<FVector>& P, TArray<FVector2D>& Uv, TArray<FColor>& Col, TArray<int32>& Idx, const FVector (&C)[4], const FVector2D (&T)[4], FColor Colour)
		{
			const int32 Base = P.Num();
			for (int K = 0; K < 4; ++K) {
				P.Add(C[K]);
				Uv.Add(T[K]);
				Col.Add(Colour);
			}
			Idx.Append({ Base, Base + 1, Base + 2, Base, Base + 2, Base + 3 });
		}

		// An axis-aligned box (Minecraft coords min/size) as six faces, every face showing UV rect R.
		void AddBox(TArray<FVector>& P, TArray<FVector2D>& Uv, TArray<FColor>& Col, TArray<int32>& Idx, const FVector& Min, const FVector& Size, const float* R, FColor Colour)
		{
			const FVector2D T[4] = { { R[0], R[3] }, { R[2], R[3] }, { R[2], R[1] }, { R[0], R[1] } };
			auto Corner = [&](int X, int Y, int Z) {
				return McToUeRel(Min.X + Size.X * X, Min.Y + Size.Y * Y, Min.Z + Size.Z * Z);
			};
			// Each face wound counter-clockwise seen from outside, in Minecraft space.
			const int Faces[6][4][3] = {
				{ { 0, 0, 1 }, { 1, 0, 1 }, { 1, 1, 1 }, { 0, 1, 1 } },  // +Z
				{ { 1, 0, 0 }, { 0, 0, 0 }, { 0, 1, 0 }, { 1, 1, 0 } },  // -Z
				{ { 1, 0, 1 }, { 1, 0, 0 }, { 1, 1, 0 }, { 1, 1, 1 } },  // +X
				{ { 0, 0, 0 }, { 0, 0, 1 }, { 0, 1, 1 }, { 0, 1, 0 } },  // -X
				{ { 0, 1, 1 }, { 1, 1, 1 }, { 1, 1, 0 }, { 0, 1, 0 } },  // +Y
				{ { 0, 0, 0 }, { 1, 0, 0 }, { 1, 0, 1 }, { 0, 0, 1 } },  // -Y
			};
			for (const auto& F : Faces) {
				const FVector C[4] = { Corner(F[0][0], F[0][1], F[0][2]), Corner(F[1][0], F[1][1], F[1][2]), Corner(F[2][0], F[2][1], F[2][2]), Corner(F[3][0], F[3][1], F[3][2]) };
				AddQuad(P, Uv, Col, Idx, C, T, Colour);
			}
		}
	}

	FMcBlocks& FMcBlocks::Get()
	{
		static FMcBlocks Blocks;
		return Blocks;
	}

	void FMcBlocks::OnSection(const uint8* Payload, uint32 Bytes)
	{
		if (Bytes < sizeof(proto::RenSection)) {
			return;
		}
		const auto* Head = reinterpret_cast<const proto::RenSection*>(Payload);
		if (Bytes < sizeof(proto::RenSection) + uint64(Head->vertexCount) * sizeof(proto::RenVertex)) {
			return;
		}
		const FIntVector Key(Head->sx, Head->sy, Head->sz);
		++SectionsReceived;
		if (Head->vertexCount == 0) {
			if (FSection* Gone = Sections.Find(Key)) {
				if (Gone->Mesh.IsValid()) {
					Gone->Mesh->DestroyComponent();
				}
				Sections.Remove(Key);
			}
			return;
		}
		FSection& Section = Sections.FindOrAdd(Key);
		Section.Coords = Key;
		Section.bDirty = true;
		for (FPart* Part : { &Section.Solid, &Section.Translucent }) {
			Part->Positions.Reset();
			Part->Uvs.Reset();
			Part->Glow.Reset();
			Part->Colors.Reset();
			Part->Indices.Reset();
		}
		const auto* V = reinterpret_cast<const proto::RenVertex*>(Payload + sizeof(proto::RenSection));
		for (uint32 I = 0; I + 2 < Head->vertexCount; I += 3) {
			FPart& Part = (V[I].flags & 2) ? Section.Translucent : Section.Solid;
			const int32 Base = Part.Positions.Num();
			for (int K = 0; K < 3; ++K) {
				const proto::RenVertex& Vx = V[I + K];
				Part.Positions.Add(McToUeRel(Vx.x, Vx.y, Vx.z));
				Part.Uvs.Add(FVector2D(Vx.u, Vx.v));
				Part.Glow.Add(FVector2D(double((Vx.flags >> 8) & 0xF) / 15.0, 0.0));  // the block's own light
				Part.Colors.Add(FColor(uint8(Vx.color), uint8(Vx.color >> 8), uint8(Vx.color >> 16), uint8(Vx.color >> 24)));
			}
			Part.Indices.Append({ Base, Base + 1, Base + 2 });
		}
		ComputeFlatNormals(Section.Solid.Positions, Section.Solid.Indices, Section.Solid.Normals);
		ComputeFlatNormals(Section.Translucent.Positions, Section.Translucent.Indices, Section.Translucent.Normals);
	}

	void FMcBlocks::OnLights(const uint8* Payload, uint32 Bytes)
	{
		if (Bytes < sizeof(proto::RenLights)) {
			return;
		}
		const auto* Head = reinterpret_cast<const proto::RenLights*>(Payload);
		const FIntVector Key(Head->sx, Head->sy, Head->sz);
		if (Head->count == 0 || Bytes < sizeof(proto::RenLights) + uint64(Head->count) * sizeof(proto::RenLight)) {
			LightSections.Remove(Key);
		} else {
			const auto* L = reinterpret_cast<const proto::RenLight*>(Payload + sizeof(proto::RenLights));
			TArray<FBlockLight>& Lights = LightSections.FindOrAdd(Key);
			Lights.Reset();
			for (uint32 I = 0; I < Head->count; ++I) {
				FBlockLight& Light = Lights.AddDefaulted_GetRef();
				Light.PositionMc = FVector(Key.X * 16 + L[I].x + 0.5, Key.Y * 16 + L[I].y + 0.5, Key.Z * 16 + L[I].z + 0.5);
				Light.Level = L[I].level;
				Light.Color = L[I].color;
			}
		}
		bLightsDirty = true;
	}

	void FMcBlocks::OnSolids(const uint8* Payload, uint32 Bytes)
	{
		if (Bytes < sizeof(proto::RenSolids)) {
			return;
		}
		const auto* Head = reinterpret_cast<const proto::RenSolids*>(Payload);
		const FIntVector Key(Head->sx, Head->sy, Head->sz);
		if (Head->count == 0 || Bytes < sizeof(proto::RenSolids) + 512) {
			if (FSolids* Gone = SolidSections.Find(Key)) {
				if (Gone->Collision.IsValid()) {
					Gone->Collision->DestroyComponent();
				}
				SolidSections.Remove(Key);
			}
			return;
		}
		FSolids& Solids = SolidSections.FindOrAdd(Key);
		Solids.Coords = Key;
		Solids.Bits.SetNumUninitialized(64);
		FMemory::Memcpy(Solids.Bits.GetData(), Payload + sizeof(proto::RenSolids), 512);
		Solids.bDirty = true;
	}

	void FMcBlocks::BuildCollision(FSolids& Solids, AActor* Owner)
	{
		UProceduralMeshComponent* Mesh = Solids.Collision.Get();
		if (!Mesh || Mesh->GetOwner() != Owner) {
			Mesh = NewObject<UProceduralMeshComponent>(Owner);
			Mesh->bUseAsyncCooking = true;
			Mesh->bUseComplexAsSimpleCollision = false;
			Mesh->SetVisibility(false);
			Mesh->SetCastShadow(false);
			Mesh->SetupAttachment(Owner->GetRootComponent());
			Mesh->RegisterComponent();
			Mesh->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
			Mesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
			Solids.Collision = Mesh;
		}
		const FIntVector& S = Solids.Coords;
		Mesh->SetWorldLocation(McToUeRel(double(S.X) * 16.0, double(S.Y) * 16.0, double(S.Z) * 16.0));

		// Greedy-merge the solid blocks into boxes: runs along X, grown along Z, then along Y.
		auto IsSet = [&](const TArray<bool>& Grid, int X, int Y, int Z) { return Grid[X + 16 * Z + 256 * Y]; };
		TArray<bool> Left;
		Left.SetNumZeroed(4096);
		for (int32 I = 0; I < 4096; ++I) {
			Left[I] = (Solids.Bits[I >> 6] >> (I & 63)) & 1;
		}
		Mesh->ClearCollisionConvexMeshes();
		int32 Boxes = 0;
		for (int Y = 0; Y < 16; ++Y) {
			for (int Z = 0; Z < 16; ++Z) {
				for (int X = 0; X < 16; ++X) {
					if (!IsSet(Left, X, Y, Z)) {
						continue;
					}
					int X1 = X;
					while (X1 + 1 < 16 && IsSet(Left, X1 + 1, Y, Z)) {
						++X1;
					}
					int Z1 = Z;
					auto RowFull = [&](int ZZ, int YY) {
						for (int XX = X; XX <= X1; ++XX) {
							if (!IsSet(Left, XX, YY, ZZ)) {
								return false;
							}
						}
						return true;
					};
					while (Z1 + 1 < 16 && RowFull(Z1 + 1, Y)) {
						++Z1;
					}
					int Y1 = Y;
					auto LayerFull = [&](int YY) {
						for (int ZZ = Z; ZZ <= Z1; ++ZZ) {
							if (!RowFull(ZZ, YY)) {
								return false;
							}
						}
						return true;
					};
					while (Y1 + 1 < 16 && LayerFull(Y1 + 1)) {
						++Y1;
					}
					for (int YY = Y; YY <= Y1; ++YY) {
						for (int ZZ = Z; ZZ <= Z1; ++ZZ) {
							for (int XX = X; XX <= X1; ++XX) {
								Left[XX + 16 * ZZ + 256 * YY] = false;
							}
						}
					}
					TArray<FVector> Corners;
					for (int K = 0; K < 8; ++K) {
						Corners.Add(McToUeRel((K & 1) ? X1 + 1 : X, (K & 2) ? Y1 + 1 : Y, (K & 4) ? Z1 + 1 : Z));
					}
					Mesh->AddCollisionConvexMesh(Corners);
					++Boxes;
				}
			}
		}
		Solids.bDirty = false;
	}

	void FMcBlocks::UpdateLights(AActor* Owner, const FVector& PlayerMc)
	{
		// Only the nearest lights are real (Unreal's cost grows with each), re-chosen as the player moves.
		if (!bLightsDirty && FVector::DistSquared(PlayerMc, LastLightCentre) < 4.0 * 4.0) {
			return;
		}
		bLightsDirty = false;
		LastLightCentre = PlayerMc;
		TArray<const FBlockLight*> Near;
		for (const auto& Pair : LightSections) {
			for (const FBlockLight& Light : Pair.Value) {
				if (FVector::DistSquared(Light.PositionMc, PlayerMc) <= kLightRange * kLightRange) {
					Near.Add(&Light);
				}
			}
		}
		Near.Sort([&](const FBlockLight& A, const FBlockLight& B) { return FVector::DistSquared(A.PositionMc, PlayerMc) < FVector::DistSquared(B.PositionMc, PlayerMc); });
		const int32 Count = FMath::Min(Near.Num(), kMaxLights);
		while (LightPool.Num() < Count) {
			UPointLightComponent* Light = NewObject<UPointLightComponent>(Owner);
			Light->SetupAttachment(Owner->GetRootComponent());
			Light->SetCastShadows(false);
			// Minecraft light ends at its range and has no blinding hot spot: Unreal's simple falloff
			// (fades to zero at the attenuation radius), not the physical inverse-square one.
			Light->bUseInverseSquaredFalloff = false;
			Light->LightFalloffExponent = 2.0f;
			Light->RegisterComponent();
			LightPool.Add(Light);
		}
		for (int32 I = 0; I < LightPool.Num(); ++I) {
			UPointLightComponent* Light = LightPool[I].Get();
			if (!Light) {
				continue;
			}
			if (I >= Count) {
				Light->SetVisibility(false);
				continue;
			}
			const FBlockLight& Src = *Near[I];
			const FVector P = McToUeRel(Src.PositionMc.X, Src.PositionMc.Y, Src.PositionMc.Z);
			Light->SetWorldLocation(P);
			Light->SetLightColor(FColor(uint8(Src.Color), uint8(Src.Color >> 8), uint8(Src.Color >> 16)));
			// Minecraft light falls off one level per block: a level-15 torch reaches about 15 blocks.
			Light->SetAttenuationRadius(float(Src.Level) * proto::kUnitsPerBlock);
			Light->SetIntensity(LightBrightness * float(Src.Level) / 15.0f);
			Light->SetVisibility(true);
		}
	}

	AActor* FMcBlocks::EnsureActor(UWorld* World, TWeakObjectPtr<AActor>& Actor, const TCHAR* Name)
	{
		if (Actor.IsValid() && Actor->GetWorld() == World) {
			return Actor.Get();
		}
		FActorSpawnParameters Params;
		Params.Name = MakeUniqueObjectName(World, AActor::StaticClass(), Name);
		Params.ObjectFlags |= RF_Transient;
		AActor* Spawned = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity, Params);
		Spawned->Tags.Add(TEXT("SatisCraftory"));  // the collision exporter must not send our own blocks back
		USceneComponent* Root = NewObject<USceneComponent>(Spawned, TEXT("Root"));
		Spawned->SetRootComponent(Root);
		Root->RegisterComponent();
		Actor = Spawned;
		return Spawned;
	}

	void FMcBlocks::BuildSection(FSection& Section, AActor* Owner)
	{
		UMaterialInstanceDynamic* Solid = FMcRender::Get().MaterialFor(0, false, true);
		UMaterialInstanceDynamic* Translucent = FMcRender::Get().MaterialFor(0, true, true);
		if (!Solid) {
			return;  // the atlas hasn't arrived yet: try again next frame
		}
		UProceduralMeshComponent* Mesh = Section.Mesh.Get();
		if (!Mesh || Mesh->GetOwner() != Owner) {
			Mesh = NewObject<UProceduralMeshComponent>(Owner);
			Mesh->bUseAsyncCooking = false;
			Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);  // Phase 3b: creature collision
			Mesh->SetCastShadow(true);
			Mesh->SetupAttachment(Owner->GetRootComponent());
			Mesh->RegisterComponent();
			Section.Mesh = Mesh;
		}
		const FIntVector& S = Section.Coords;
		Mesh->SetWorldLocation(McToUeRel(double(S.X) * 16.0, double(S.Y) * 16.0, double(S.Z) * 16.0));
		Mesh->ClearAllMeshSections();
		int32 Index = 0;
		if (Section.Solid.Indices.Num() > 0) {
			const FPart& P = Section.Solid;
			Mesh->CreateMeshSection(Index, P.Positions, P.Indices, P.Normals, P.Uvs, P.Glow, TArray<FVector2D>(), TArray<FVector2D>(), P.Colors, TArray<FProcMeshTangent>(), false);
			Mesh->SetMaterial(Index, Solid);
			++Index;
		}
		if (Section.Translucent.Indices.Num() > 0 && Translucent) {
			const FPart& P = Section.Translucent;
			Mesh->CreateMeshSection(Index, P.Positions, P.Indices, P.Normals, P.Uvs, P.Glow, TArray<FVector2D>(), TArray<FVector2D>(), P.Colors, TArray<FProcMeshTangent>(), false);
			Mesh->SetMaterial(Index, Translucent);
			++Index;
		}
		Section.bDirty = false;
	}

	void FMcBlocks::Tick(UWorld* World, const FVector& PlayerMc, bool bShowMarks)
	{
		if (!World) {
			return;
		}
		AActor* Owner = EnsureActor(World, BlocksActor, TEXT("SatisCraftoryBlocks"));
		if (LightPool.Num() > 0 && LightPool[0].IsValid() && LightPool[0]->GetOwner() != Owner) {
			LightPool.Reset();  // a new world: the old lights went with the old actor
			bLightsDirty = true;
		}
		// The atlas material changed (Minecraft re-sent its atlas): every mesh needs the new one.
		UMaterialInstanceDynamic* Atlas = FMcRender::Get().MaterialFor(0, false, true);
		if (Atlas != AtlasSolid) {
			AtlasSolid = Atlas;
			for (auto& Pair : Sections) {
				Pair.Value.bDirty = true;
			}
		}
		int32 Built = 0;
		for (auto& Pair : Sections) {
			FSection& Section = Pair.Value;
			const bool bLost = !Section.Mesh.IsValid() || Section.Mesh->GetOwner() != Owner;
			if ((Section.bDirty || bLost) && Built < kBuildsPerFrame) {
				BuildSection(Section, Owner);
				++Built;
			}
		}
		int32 Cooked = 0;
		for (auto& Pair : SolidSections) {
			FSolids& Solids = Pair.Value;
			const bool bLost = !Solids.Collision.IsValid() || Solids.Collision->GetOwner() != Owner;
			if ((Solids.bDirty || bLost) && Cooked < kCollisionBuildsPerFrame) {
				BuildCollision(Solids, Owner);
				++Cooked;
			}
		}
		UpdateLights(Owner, PlayerMc);
		UpdateMarks(World, bShowMarks);

		const double Now = FPlatformTime::Seconds();
		if (Now >= NextStatsLog && Sections.Num() > 0) {
			NextStatsLog = Now + 30.0;
			UE_LOG(LogSatisCraftory, Log, TEXT("blocks: %d sections shown (%llu section messages so far)"), Sections.Num(), SectionsReceived);
		}
	}

	void FMcBlocks::UpdateMarks(UWorld* World, bool bShow)
	{
		proto::WorldEntities* Ents = nullptr;
		static proto::WorldEntities Buffer;
		if (bShow && FLink::Get().ReadWorldEntities(Buffer)) {
			Ents = &Buffer;
		}
		const bool bAny = Ents && (Ents->hasSelection || Ents->count > 0);
		if (!bAny) {
			if (MarksMesh.IsValid()) {
				MarksMesh->SetVisibility(false);
			}
			return;
		}
		AActor* Owner = EnsureActor(World, MarksActor, TEXT("SatisCraftoryMarks"));
		UProceduralMeshComponent* Mesh = MarksMesh.Get();
		if (!Mesh || Mesh->GetOwner() != Owner) {
			Mesh = NewObject<UProceduralMeshComponent>(Owner);
			Mesh->bUseAsyncCooking = false;
			Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Mesh->SetCastShadow(false);
			Mesh->SetupAttachment(Owner->GetRootComponent());
			Mesh->RegisterComponent();
			MarksMesh = Mesh;
		}
		Mesh->ClearAllMeshSections();
		Mesh->SetWorldLocation(FVector::ZeroVector);
		int32 Index = 0;

		// The outline: twelve thin dark bars along the box's edges (Minecraft draws 1-2 px lines).
		if (Ents->hasSelection) {
			if (UMaterialInstanceDynamic* White = FMcRender::Get().WhiteMaterial()) {
				TArray<FVector> P;
				TArray<FVector2D> Uv;
				TArray<FColor> Col;
				TArray<int32> Idx;
				const float Grow = 0.002f, W = 0.005f;  // owner: thinner than the first 0.012
				const FVector Lo(Ents->selMin[0] - Grow, Ents->selMin[1] - Grow, Ents->selMin[2] - Grow);
				const FVector Hi(Ents->selMax[0] + Grow, Ents->selMax[1] + Grow, Ents->selMax[2] + Grow);
				const FVector Size = Hi - Lo;
				const float Full[4] = { 0, 0, 1, 1 };
				const FColor Dark(0, 0, 0, 255);
				for (int Axis = 0; Axis < 3; ++Axis) {
					for (int A = 0; A < 2; ++A) {
						for (int B = 0; B < 2; ++B) {
							FVector Min = Lo, BarSize(W, W, W);
							BarSize[Axis] = Size[Axis];
							const int U = (Axis + 1) % 3, Vv = (Axis + 2) % 3;
							Min[U] = A ? Hi[U] - W : Lo[U];
							Min[Vv] = B ? Hi[Vv] - W : Lo[Vv];
							AddBox(P, Uv, Col, Idx, Min, BarSize, Full, Dark);
						}
					}
				}
				TArray<FVector> N;
				ComputeFlatNormals(P, Idx, N);
				Mesh->CreateMeshSection(Index, P, Idx, N, Uv, Col, TArray<FProcMeshTangent>(), false);
				Mesh->SetMaterial(Index, White);
				++Index;
			}
		}
		// Block-breaking cracks: a box just around the block, textured with the crack stage.
		if (UMaterialInstanceDynamic* Atlas = FMcRender::Get().MaterialFor(0, false, true)) {
			TArray<FVector> P;
			TArray<FVector2D> Uv;
			TArray<FColor> Col;
			TArray<int32> Idx;
			for (uint32 I = 0; I < Ents->count; ++I) {
				const proto::WorldEntity& E = Ents->entities[I];
				if (E.kind == proto::kWeCrack) {
					AddBox(P, Uv, Col, Idx, FVector(E.x, E.y, E.z), FVector(E.ext[0], E.ext[1], E.ext[2]), E.uv[0], FColor::White);
				}
			}
			if (Idx.Num() > 0) {
				TArray<FVector> N;
				ComputeFlatNormals(P, Idx, N);
				Mesh->CreateMeshSection(Index, P, Idx, N, Uv, Col, TArray<FProcMeshTangent>(), false);
				Mesh->SetMaterial(Index, Atlas);
				++Index;
			}
		}
		Mesh->SetVisibility(Index > 0);
	}

	void FMcBlocks::Reset()
	{
		for (auto& Pair : Sections) {
			if (Pair.Value.Mesh.IsValid()) {
				Pair.Value.Mesh->DestroyComponent();
			}
		}
		Sections.Reset();
		for (auto& Pair : SolidSections) {
			if (Pair.Value.Collision.IsValid()) {
				Pair.Value.Collision->DestroyComponent();
			}
		}
		SolidSections.Reset();
		LightSections.Reset();
		bLightsDirty = true;
		AtlasSolid = nullptr;
		if (MarksMesh.IsValid()) {
			MarksMesh->SetVisibility(false);
		}
	}
}
