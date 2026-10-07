#pragma once

#include "CoreMinimal.h"
#include "satiscraftory_protocol.h"

class AActor;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UProceduralMeshComponent;
class UTexture2D;
class UWorld;

namespace satiscraftory
{
	// What Minecraft's own renderers built, drawn by Satisfactory (DESIGN.md section 9, as SkyCraft's
	// WorldRender): the render ring brings Minecraft's textures (the combined block+item atlas and entity
	// textures such as the player skin) and, every frame in third person, the posed player model.
	// Steve is a procedural mesh at his feet, lit by Satisfactory's scene.
	class FMcRender
	{
	public:
		static FMcRender& Get();

		// Once per frame, game thread: takes everything new from the render ring.
		void Drain();
		// Shows Steve at Minecraft's feet (Unreal world position), or hides him.
		void UpdateAvatar(UWorld* World, const FVector& FeetUe, bool bShow);
		// Everything else Minecraft draws (mobs, dropped items, arrows, block entities such as chests and
		// moving pistons, particles), as Minecraft rendered it this frame.
		void UpdateScene(UWorld* World);
		// Everything Minecraft sent is gone (Minecraft restarted, world unloaded).
		void Reset();
		// How Satisfactory's light lands on Minecraft surfaces (SatisCraftory.ini): Albedo scales their
		// colours (less washed out in sunlight), Ambient adds a share of their own colour as light (shadowed
		// sides stay readable, like Minecraft's flat entity shading).
		// BlockGlow: how strongly light-emitting blocks (glowstone, torches, lava) glow on their own faces.
		void SetLighting(float InAlbedo, float InAmbient, float InBlockAlbedo, float InBlockAmbient, float InBlockGlow);

		// A material showing one of Minecraft's textures (0 = the combined atlas), or null if Minecraft
		// hasn't sent it yet. Shared by Steve and the blocks.
		// bBlock: Minecraft blocks get their own lighting values (BlockAlbedo/BlockAmbient).
		UMaterialInstanceDynamic* MaterialFor(uint32 Texture, bool bTranslucent, bool bBlock = false);
		// A plain white material (outlines, tinted with vertex colours).
		UMaterialInstanceDynamic* WhiteMaterial();
		static constexpr uint32 kWhiteTexture = 0xFFFFFFFFu;

	private:
		struct FBatch
		{
			uint32 Texture = 0;
			bool bTranslucent = false;
			TArray<FVector> Positions;  // Unreal units, relative to the feet
			TArray<FVector2D> Uvs;
			TArray<FColor> Colors;
			TArray<FVector> Normals;
			TArray<int32> Indices;
		};
		// One pose of Steve as Minecraft rendered it, and the moment (QPC) it shows.
		struct FAvatarFrame
		{
			int64 Qpc = 0;
			TArray<FBatch> Batches;
		};

		void OnMessage(uint32 Type, const uint8* Payload, uint32 Bytes);
		UTexture2D* MakeTexture(uint32 Id, uint32 Width, uint32 Height, const uint8* Pixels);
		void UpdateRegion(UTexture2D* Texture, uint32 X, uint32 Y, uint32 Width, uint32 Height, const uint8* Pixels);
		void ReadAvatar(const uint8* Payload, uint32 Bytes);
		void ReadScene(const uint8* Payload, uint32 Bytes);
		static void ReadBatches(const proto::RenBatch* Batches, uint32 BatchCount, const proto::RenVertex* Vertices, uint32 VertexCount, TArray<FBatch>& Out);
		// The pose to draw now: the newest Minecraft sent. Returns false if there's nothing to show.
		bool PoseNow(TArray<FBatch>& Out, bool& bOutTopologyChanged);
		static bool SameTopology(const TArray<FBatch>& A, const TArray<FBatch>& B);
		void DestroyTextures();

		TMap<uint32, UTexture2D*> Textures;  // rooted; 0 = the combined atlas
		TMap<uint64, UMaterialInstanceDynamic*> Materials;  // rooted; key = texture << 2 | translucent << 1 | block
		UMaterialInterface* CutoutBase = nullptr;
		UMaterialInterface* TranslucentBase = nullptr;

		TArray<FBatch> Scene;
		FVector SceneOriginUe = FVector::ZeroVector;
		bool bSceneDirty = false;
		TWeakObjectPtr<AActor> SceneActor;
		TWeakObjectPtr<UProceduralMeshComponent> SceneMesh;
		int32 SceneSectionsShown = 0;
		TArray<FAvatarFrame> Frames;  // oldest first, a few deep
		TArray<FBatch> Shown;         // what the mesh holds now
		float Albedo = 0.7f;
		float Ambient = 0.35f;
		float BlockAlbedo = 0.6f;
		float BlockAmbient = 0.0f;
		float BlockGlow = 1.0f;
		TWeakObjectPtr<AActor> AvatarActor;
		TWeakObjectPtr<UProceduralMeshComponent> AvatarMesh;
		int32 SectionsShown = 0;
		uint64 AvatarFrames = 0;
		double NextStatsLog = 0.0;
	};
}
