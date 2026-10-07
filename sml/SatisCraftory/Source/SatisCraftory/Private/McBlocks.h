#pragma once

#include "CoreMinimal.h"
#include "satiscraftory_protocol.h"

class AActor;
class UPointLightComponent;
class UProceduralMeshComponent;
class UMaterialInstanceDynamic;
class UWorld;

namespace satiscraftory
{
	// Minecraft's blocks in Satisfactory's world (DESIGN.md section 9, as SkyCraft's WorldRender):
	// each 16^3 section Minecraft meshed becomes a procedural mesh at its place in the world, textured
	// from Minecraft's atlas and lit by Satisfactory (sun, shadows). Also the outline of the block the
	// crosshair targets and block-breaking cracks. Section data is kept here, so the meshes come back
	// if Satisfactory's world reloads.
	class FMcBlocks
	{
	public:
		static FMcBlocks& Get();

		// Render-ring messages: a section's mesh, its light-emitting blocks, which of its blocks are solid.
		void OnSection(const uint8* Payload, uint32 Bytes);
		void OnLights(const uint8* Payload, uint32 Bytes);
		void OnSolids(const uint8* Payload, uint32 Bytes);
		// Once per frame, game thread: (re)builds section meshes, collision, lights near the player
		// (Minecraft coords), outline and cracks in this world.
		void Tick(UWorld* World, const FVector& PlayerMc, bool bShowMarks);
		// How bright Minecraft's light-emitting blocks are in Satisfactory (SatisCraftory.ini).
		void SetLightBrightness(float Brightness) { LightBrightness = Brightness; bLightsDirty = true; }
		// Minecraft dropped everything (kRenClearAll).
		void Reset();

	private:
		struct FPart
		{
			TArray<FVector> Positions;  // Unreal units, relative to the section origin
			TArray<FVector2D> Uvs;
			TArray<FVector2D> Glow;  // UV1: x = the block's own light level / 15
			TArray<FColor> Colors;
			TArray<FVector> Normals;
			TArray<int32> Indices;
		};
		struct FSection
		{
			FIntVector Coords;
			FPart Solid;        // opaque and cutout quads
			FPart Translucent;  // water, stained glass, ice...
			bool bDirty = true;
			TWeakObjectPtr<UProceduralMeshComponent> Mesh;
		};
		// Which blocks of a section are solid, and the Satisfactory collision built from them.
		struct FSolids
		{
			FIntVector Coords;
			TArray<uint64> Bits;  // 64 words: bit x + 16z + 256y
			bool bDirty = true;
			TWeakObjectPtr<UProceduralMeshComponent> Collision;
		};
		struct FBlockLight
		{
			FVector PositionMc;  // block centre
			uint8 Level = 15;
			uint32 Color = 0;    // RGB8 + kind
		};

		AActor* EnsureActor(UWorld* World, TWeakObjectPtr<AActor>& Actor, const TCHAR* Name);
		void BuildSection(FSection& Section, AActor* Owner);
		void BuildCollision(FSolids& Solids, AActor* Owner);
		void UpdateLights(AActor* Owner, const FVector& PlayerMc);
		void UpdateMarks(UWorld* World, bool bShow);

		TMap<FIntVector, FSection> Sections;
		TMap<FIntVector, FSolids> SolidSections;
		TMap<FIntVector, TArray<FBlockLight>> LightSections;
		TArray<TWeakObjectPtr<UPointLightComponent>> LightPool;
		bool bLightsDirty = true;
		FVector LastLightCentre = FVector(1e30);
		float LightBrightness = 2.0f;
		TWeakObjectPtr<AActor> BlocksActor;
		TWeakObjectPtr<AActor> MarksActor;
		TWeakObjectPtr<UProceduralMeshComponent> MarksMesh;
		UMaterialInstanceDynamic* AtlasSolid = nullptr;  // as last applied to the section meshes
		uint64 SectionsReceived = 0;
		double NextStatsLog = 0.0;
	};
}
