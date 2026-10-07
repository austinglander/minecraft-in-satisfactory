#include "McRender.h"

#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Link.h"
#include "McBlocks.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "SatisCraftory.h"
#include "TextureResource.h"

#include <cstring>

namespace satiscraftory
{
	namespace
	{
		constexpr uint64 kMaxDrainBytesPerFrame = 96ull << 20;

		// Minecraft (blocks, Y up) relative position -> Unreal (cm, Z up).
		FVector McToUeRel(float X, float Y, float Z)
		{
			return FVector(double(X) * proto::kUnitsPerBlock, double(Z) * proto::kUnitsPerBlock, double(Y) * proto::kUnitsPerBlock);
		}
	}

	FMcRender& FMcRender::Get()
	{
		static FMcRender Render;
		return Render;
	}

	void FMcRender::Drain()
	{
		FLink::Get().DrainRender([this](uint32 Type, const uint8* Payload, uint32 Bytes) { OnMessage(Type, Payload, Bytes); }, kMaxDrainBytesPerFrame);
	}

	void FMcRender::OnMessage(uint32 Type, const uint8* Payload, uint32 Bytes)
	{
		switch (Type) {
		case proto::kRenClearAll:
			Reset();
			FMcBlocks::Get().Reset();
			break;
		case proto::kRenAtlas: {
			if (Bytes < sizeof(proto::RenAtlas)) {
				break;
			}
			const auto* A = reinterpret_cast<const proto::RenAtlas*>(Payload);
			if (Bytes >= sizeof(proto::RenAtlas) + uint64(A->width) * A->height * 4) {
				MakeTexture(0, A->width, A->height, Payload + sizeof(proto::RenAtlas));
				UE_LOG(LogSatisCraftory, Log, TEXT("render: Minecraft's atlas %ux%u"), A->width, A->height);
			}
			break;
		}
		case proto::kRenAtlasRegion: {
			const auto* R = reinterpret_cast<const proto::RenAtlasRegion*>(Payload);
			UTexture2D** Atlas = Textures.Find(0);
			if (Atlas && Bytes >= sizeof(proto::RenAtlasRegion) + uint64(R->width) * R->height * 4) {
				UpdateRegion(*Atlas, R->x, R->y, R->width, R->height, Payload + sizeof(proto::RenAtlasRegion));
			}
			break;
		}
		case proto::kRenTexture: {
			const auto* T = reinterpret_cast<const proto::RenTexture*>(Payload);
			if (Bytes >= sizeof(proto::RenTexture) + uint64(T->width) * T->height * 4 && T->id != 0) {
				MakeTexture(T->id, T->width, T->height, Payload + sizeof(proto::RenTexture));
				UE_LOG(LogSatisCraftory, Log, TEXT("render: Minecraft texture %u (%ux%u)"), T->id, T->width, T->height);
			}
			break;
		}
		case proto::kRenAvatar:
			ReadAvatar(Payload, Bytes);
			break;
		case proto::kRenSection:
			FMcBlocks::Get().OnSection(Payload, Bytes);
			break;
		case proto::kRenLights:
			FMcBlocks::Get().OnLights(Payload, Bytes);
			break;
		case proto::kRenSolids:
			FMcBlocks::Get().OnSolids(Payload, Bytes);
			break;
		case proto::kRenScene:
			ReadScene(Payload, Bytes);
			break;
		default:
			break;  // later phases (blocks, entities)
		}
	}

	UTexture2D* FMcRender::MakeTexture(uint32 Id, uint32 Width, uint32 Height, const uint8* Pixels)
	{
		UTexture2D* Texture = nullptr;
		if (UTexture2D** Existing = Textures.Find(Id)) {
			if (uint32((*Existing)->GetSizeX()) == Width && uint32((*Existing)->GetSizeY()) == Height) {
				Texture = *Existing;
			} else {
				(*Existing)->RemoveFromRoot();
				Textures.Remove(Id);
			}
		}
		if (!Texture) {
			Texture = UTexture2D::CreateTransient(int32(Width), int32(Height), PF_R8G8B8A8, *FString::Printf(TEXT("SatisCraftoryMc%u"), Id));
			if (!Texture) {
				return nullptr;
			}
			Texture->AddToRoot();
			Texture->SRGB = true;
			Texture->Filter = TF_Nearest;  // Minecraft's pixel art
			Texture->NeverStream = true;
			Texture->UpdateResource();
			Textures.Add(Id, Texture);
			// Materials made for the old texture object are stale.
			for (auto It = Materials.CreateIterator(); It; ++It) {
				if ((It.Key() >> 2) == Id) {
					It.Value()->RemoveFromRoot();
					It.RemoveCurrent();
				}
			}
		}
		UpdateRegion(Texture, 0, 0, Width, Height, Pixels);
		return Texture;
	}

	void FMcRender::UpdateRegion(UTexture2D* Texture, uint32 X, uint32 Y, uint32 Width, uint32 Height, const uint8* Pixels)
	{
		if (!Texture || X + Width > uint32(Texture->GetSizeX()) || Y + Height > uint32(Texture->GetSizeY())) {
			return;
		}
		// Copy out of shared memory now; the render thread uploads the copy and frees it.
		const size_t Bytes = size_t(Width) * Height * 4;
		uint8* Copy = new uint8[Bytes];
		std::memcpy(Copy, Pixels, Bytes);
		auto* Region = new FUpdateTextureRegion2D(X, Y, 0, 0, Width, Height);
		Texture->UpdateTextureRegions(0, 1, Region, Width * 4, 4, Copy, [](uint8* Data, const FUpdateTextureRegion2D* Regions) {
			delete[] Data;
			delete Regions;
		});
	}

	void FMcRender::ReadAvatar(const uint8* Payload, uint32 Bytes)
	{
		if (Bytes < sizeof(proto::RenAvatar)) {
			return;
		}
		const auto* Head = reinterpret_cast<const proto::RenAvatar*>(Payload);
		const uint64 Need = sizeof(proto::RenAvatar) + uint64(Head->batchCount) * sizeof(proto::RenBatch) + uint64(Head->vertexCount) * sizeof(proto::RenVertex);
		if (Bytes < Need) {
			return;
		}
		const auto* Batches = reinterpret_cast<const proto::RenBatch*>(Payload + sizeof(proto::RenAvatar));
		const auto* Vertices = reinterpret_cast<const proto::RenVertex*>(Batches + Head->batchCount);

		FAvatarFrame& Frame = Frames.AddDefaulted_GetRef();
		Frame.Qpc = Head->poseQpc;
		Frame.Batches.SetNum(int32(Head->batchCount));
		for (uint32 B = 0; B < Head->batchCount; ++B) {
			const proto::RenBatch& In = Batches[B];
			FBatch& Out = Frame.Batches[int32(B)];
			Out.Texture = In.texture;
			Out.bTranslucent = (In.flags & 1) != 0;
			if (uint64(In.first) + In.count > Head->vertexCount) {
				continue;
			}
			Out.Positions.Reserve(In.count);
			Out.Uvs.Reserve(In.count);
			Out.Colors.Reserve(In.count);
			Out.Indices.Reserve(In.count);
			for (uint32 V = 0; V + 2 < In.count; V += 3) {
				const proto::RenVertex* Tri = Vertices + In.first + V;
				const int32 Base = Out.Positions.Num();
				for (int K = 0; K < 3; ++K) {
					const proto::RenVertex& Vx = Tri[K];
					Out.Positions.Add(McToUeRel(Vx.x, Vx.y, Vx.z));
					Out.Uvs.Add(FVector2D(Vx.u, Vx.v));
					Out.Colors.Add(FColor(uint8(Vx.color), uint8(Vx.color >> 8), uint8(Vx.color >> 16), uint8(Vx.color >> 24)));
				}
				// Minecraft's order: after the Y/Z mirror Unreal sees the outside as the front face
				// (reversing it made the outside a back face, whose flipped normals lit Steve backwards).
				Out.Indices.Add(Base);
				Out.Indices.Add(Base + 1);
				Out.Indices.Add(Base + 2);
			}
		}
		while (Frames.Num() > 6) {
			Frames.RemoveAt(0);
		}
		++AvatarFrames;
	}

	void FMcRender::ReadBatches(const proto::RenBatch* Batches, uint32 BatchCount, const proto::RenVertex* Vertices, uint32 VertexCount, TArray<FBatch>& Out)
	{
		Out.SetNum(int32(BatchCount));
		for (uint32 B = 0; B < BatchCount; ++B) {
			const proto::RenBatch& In = Batches[B];
			FBatch& Dst = Out[int32(B)];
			Dst.Texture = In.texture;
			Dst.bTranslucent = (In.flags & 1) != 0;
			Dst.Positions.Reset();
			Dst.Uvs.Reset();
			Dst.Colors.Reset();
			Dst.Indices.Reset();
			if (uint64(In.first) + In.count > VertexCount) {
				continue;
			}
			for (uint32 V = 0; V + 2 < In.count; V += 3) {
				const proto::RenVertex* Tri = Vertices + In.first + V;
				const int32 Base = Dst.Positions.Num();
				for (int K = 0; K < 3; ++K) {
					const proto::RenVertex& Vx = Tri[K];
					Dst.Positions.Add(McToUeRel(Vx.x, Vx.y, Vx.z));
					Dst.Uvs.Add(FVector2D(Vx.u, Vx.v));
					Dst.Colors.Add(FColor(uint8(Vx.color), uint8(Vx.color >> 8), uint8(Vx.color >> 16), uint8(Vx.color >> 24)));
				}
				Dst.Indices.Add(Base);
				Dst.Indices.Add(Base + 1);
				Dst.Indices.Add(Base + 2);
			}
		}
	}

	void FMcRender::ReadScene(const uint8* Payload, uint32 Bytes)
	{
		if (Bytes < sizeof(proto::RenScene)) {
			return;
		}
		const auto* Head = reinterpret_cast<const proto::RenScene*>(Payload);
		const uint64 Need = sizeof(proto::RenScene) + uint64(Head->batchCount) * sizeof(proto::RenBatch) + uint64(Head->vertexCount) * sizeof(proto::RenVertex);
		if (Bytes < Need) {
			return;
		}
		const auto* Batches = reinterpret_cast<const proto::RenBatch*>(Payload + sizeof(proto::RenScene));
		const auto* Vertices = reinterpret_cast<const proto::RenVertex*>(Batches + Head->batchCount);
		const proto::Vec3d Origin = proto::McToUe({ Head->originX, Head->originY, Head->originZ });
		SceneOriginUe = FVector(Origin.x, Origin.y, Origin.z);
		ReadBatches(Batches, Head->batchCount, Vertices, Head->vertexCount, Scene);
		bSceneDirty = true;
	}

	namespace
	{
		// Flat per-triangle normals (Minecraft's models are boxes), outward after the Y/Z mirror.
		void ComputeNormals(const TArray<FVector>& Positions, const TArray<int32>& Indices, TArray<FVector>& Normals)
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
	}

	bool FMcRender::SameTopology(const TArray<FBatch>& A, const TArray<FBatch>& B)
	{
		if (A.Num() != B.Num()) {
			return false;
		}
		for (int32 I = 0; I < A.Num(); ++I) {
			if (A[I].Texture != B[I].Texture || A[I].bTranslucent != B[I].bTranslucent || A[I].Positions.Num() != B[I].Positions.Num()) {
				return false;
			}
		}
		return true;
	}

	bool FMcRender::PoseNow(TArray<FBatch>& Out, bool& bOutTopologyChanged)
	{
		if (Frames.Num() == 0) {
			return false;
		}
		// The newest pose Minecraft sent, at once. (Drawing slightly in the past and blending poses
		// was smoother but the delay was more noticeable than the steps.)
		const FAvatarFrame& Newest = Frames.Last();
		bOutTopologyChanged = !SameTopology(Out, Newest.Batches);
		if (bOutTopologyChanged) {
			Out = Newest.Batches;
		} else {
			for (int32 Bi = 0; Bi < Out.Num(); ++Bi) {
				Out[Bi].Positions = Newest.Batches[Bi].Positions;
				Out[Bi].Colors = Newest.Batches[Bi].Colors;
			}
		}
		for (FBatch& Batch : Out) {
			ComputeNormals(Batch.Positions, Batch.Indices, Batch.Normals);
		}
		if (Frames.Num() > 1) {
			Frames.RemoveAt(0, Frames.Num() - 1);
		}
		return Out.Num() > 0;
	}

	UMaterialInstanceDynamic* FMcRender::MaterialFor(uint32 Texture, bool bTranslucent, bool bBlock)
	{
		const uint64 Key = (uint64(Texture) << 2) | (bTranslucent ? 2 : 0) | (bBlock ? 1 : 0);
		if (UMaterialInstanceDynamic** Found = Materials.Find(Key)) {
			return *Found;
		}
		UTexture2D** Tex = Textures.Find(Texture);
		if (!Tex) {
			return nullptr;
		}
		if (!CutoutBase) {
			CutoutBase = LoadObject<UMaterialInterface>(nullptr, TEXT("/SatisCraftory/Materials/M_McCutout.M_McCutout"));
			TranslucentBase = LoadObject<UMaterialInterface>(nullptr, TEXT("/SatisCraftory/Materials/M_McTranslucent.M_McTranslucent"));
			if (!CutoutBase) {
				UE_LOG(LogSatisCraftory, Error, TEXT("render: couldn't load SatisCraftory's materials"));
				return nullptr;
			}
			CutoutBase->AddToRoot();
			if (TranslucentBase) {
				TranslucentBase->AddToRoot();
			}
		}
		UMaterialInterface* Base = bTranslucent && TranslucentBase ? TranslucentBase : CutoutBase;
		UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(Base, GetTransientPackage());
		Mid->SetTextureParameterValue(TEXT("Tex"), *Tex);
		Mid->SetScalarParameterValue(TEXT("Albedo"), bBlock ? BlockAlbedo : Albedo);
		Mid->SetScalarParameterValue(TEXT("Ambient"), bBlock ? BlockAmbient : Ambient);
		Mid->SetScalarParameterValue(TEXT("Glow"), bBlock ? BlockGlow : 0.0f);
		Mid->AddToRoot();
		Materials.Add(Key, Mid);
		return Mid;
	}

	void FMcRender::UpdateAvatar(UWorld* World, const FVector& FeetUe, bool bShow)
	{
		bool bTopologyChanged = false;
		const bool bHasPose = World && bShow && PoseNow(Shown, bTopologyChanged);
		if (!bHasPose) {
			if (AvatarMesh.IsValid()) {
				AvatarMesh->SetVisibility(false);
			}
		} else {
			if (!AvatarActor.IsValid() || AvatarActor->GetWorld() != World) {
				FActorSpawnParameters Params;
				Params.Name = MakeUniqueObjectName(World, AActor::StaticClass(), TEXT("SatisCraftorySteve"));
				Params.ObjectFlags |= RF_Transient;
				AActor* Actor = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity, Params);
				Actor->Tags.Add(TEXT("SatisCraftory"));
				UProceduralMeshComponent* Mesh = NewObject<UProceduralMeshComponent>(Actor, TEXT("Steve"));
				Mesh->bUseAsyncCooking = false;
				Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Mesh->SetCastShadow(true);
				Actor->SetRootComponent(Mesh);
				Mesh->RegisterComponent();
				AvatarActor = Actor;
				AvatarMesh = Mesh;
				SectionsShown = 0;
				bTopologyChanged = true;
				UE_LOG(LogSatisCraftory, Log, TEXT("render: Steve spawned"));
			}
			AvatarActor->SetActorLocation(FeetUe);
			UProceduralMeshComponent* Mesh = AvatarMesh.Get();
			int32 Section = 0;
			for (const FBatch& B : Shown) {
				UMaterialInstanceDynamic* Material = MaterialFor(B.Texture, B.bTranslucent);
				if (!Material || B.Indices.Num() == 0) {
					continue;
				}
				if (bTopologyChanged || Section >= SectionsShown) {
					Mesh->CreateMeshSection(Section, B.Positions, B.Indices, B.Normals, B.Uvs, B.Colors, TArray<FProcMeshTangent>(), false);
					Mesh->SetMaterial(Section, Material);
				} else {
					Mesh->UpdateMeshSection(Section, B.Positions, B.Normals, B.Uvs, B.Colors, TArray<FProcMeshTangent>());
				}
				++Section;
			}
			for (int32 Stale = Section; Stale < SectionsShown; ++Stale) {
				Mesh->ClearMeshSection(Stale);
			}
			SectionsShown = Section;
			Mesh->SetVisibility(true);
		}

		const double Now = FPlatformTime::Seconds();
		if (bShow && Now >= NextStatsLog) {
			NextStatsLog = Now + 30.0;
			UE_LOG(LogSatisCraftory, Log, TEXT("render: %llu Steve poses so far, %d sections, %d textures"), AvatarFrames, SectionsShown, Textures.Num());
		}
	}

	UMaterialInstanceDynamic* FMcRender::WhiteMaterial()
	{
		if (!Textures.Contains(kWhiteTexture)) {
			const uint8 White[4] = { 255, 255, 255, 255 };
			MakeTexture(kWhiteTexture, 1, 1, White);
		}
		return MaterialFor(kWhiteTexture, false);
	}

	void FMcRender::SetLighting(float InAlbedo, float InAmbient, float InBlockAlbedo, float InBlockAmbient, float InBlockGlow)
	{
		if (InAlbedo == Albedo && InAmbient == Ambient && InBlockAlbedo == BlockAlbedo && InBlockAmbient == BlockAmbient && InBlockGlow == BlockGlow) {
			return;
		}
		Albedo = InAlbedo;
		Ambient = InAmbient;
		BlockAlbedo = InBlockAlbedo;
		BlockAmbient = InBlockAmbient;
		BlockGlow = InBlockGlow;
		for (auto& Pair : Materials) {
			const bool bBlock = (Pair.Key & 1) != 0;
			Pair.Value->SetScalarParameterValue(TEXT("Albedo"), bBlock ? BlockAlbedo : Albedo);
			Pair.Value->SetScalarParameterValue(TEXT("Ambient"), bBlock ? BlockAmbient : Ambient);
			Pair.Value->SetScalarParameterValue(TEXT("Glow"), bBlock ? BlockGlow : 0.0f);
		}
		UE_LOG(LogSatisCraftory, Log, TEXT("render: lighting entities Albedo %.2f Ambient %.2f, blocks Albedo %.2f Ambient %.2f"), Albedo, Ambient, BlockAlbedo, BlockAmbient);
	}

	void FMcRender::UpdateScene(UWorld* World)
	{
		if (!World) {
			return;
		}
		if (!SceneActor.IsValid() || SceneActor->GetWorld() != World) {
			FActorSpawnParameters Params;
			Params.Name = MakeUniqueObjectName(World, AActor::StaticClass(), TEXT("SatisCraftoryScene"));
			Params.ObjectFlags |= RF_Transient;
			AActor* Actor = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity, Params);
			Actor->Tags.Add(TEXT("SatisCraftory"));
			UProceduralMeshComponent* Mesh = NewObject<UProceduralMeshComponent>(Actor, TEXT("Scene"));
			Mesh->bUseAsyncCooking = false;
			Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Mesh->SetCastShadow(true);
			Actor->SetRootComponent(Mesh);
			Mesh->RegisterComponent();
			SceneActor = Actor;
			SceneMesh = Mesh;
			SceneSectionsShown = 0;
			bSceneDirty = true;
		}
		if (!bSceneDirty) {
			return;
		}
		bSceneDirty = false;
		UProceduralMeshComponent* Mesh = SceneMesh.Get();
		SceneActor->SetActorLocation(SceneOriginUe);
		int32 Section = 0;
		for (FBatch& B : Scene) {
			UMaterialInstanceDynamic* Material = MaterialFor(B.Texture, B.bTranslucent);
			if (!Material || B.Indices.Num() == 0) {
				continue;
			}
			ComputeNormals(B.Positions, B.Indices, B.Normals);
			Mesh->CreateMeshSection(Section, B.Positions, B.Indices, B.Normals, B.Uvs, B.Colors, TArray<FProcMeshTangent>(), false);
			Mesh->SetMaterial(Section, Material);
			++Section;
		}
		for (int32 Stale = Section; Stale < SceneSectionsShown; ++Stale) {
			Mesh->ClearMeshSection(Stale);
		}
		SceneSectionsShown = Section;
		Mesh->SetVisibility(Section > 0);
	}

	void FMcRender::DestroyTextures()
	{
		for (auto& Pair : Materials) {
			Pair.Value->RemoveFromRoot();
		}
		Materials.Empty();
		for (auto& Pair : Textures) {
			Pair.Value->RemoveFromRoot();
		}
		Textures.Empty();
	}

	void FMcRender::Reset()
	{
		DestroyTextures();
		Frames.Reset();
		Shown.Reset();
		Scene.Reset();
		bSceneDirty = true;
		if (AvatarMesh.IsValid()) {
			AvatarMesh->ClearAllMeshSections();
			AvatarMesh->SetVisibility(false);
		}
		SectionsShown = 0;
	}
}
