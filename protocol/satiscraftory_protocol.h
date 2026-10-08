// SatisCraftory shared-memory protocol (Satisfactory SML mod <-> Minecraft Fabric mod).
//
// This header is the single source of truth for the byte layout. The Java side mirrors it in
// fabric/src/main/java/dev/satiscraftory/link/Proto.java; if you change anything here, change it
// there too and bump kVersion.
//
// Layout and mechanisms follow SkyCraft's protocol (MIT, SkyCraft/protocol/skycraft_protocol.h):
// seqlock state slots, SPSC rings, an overlay triple buffer. Regions that later phases fill in are
// reserved at the same offsets so their code ports over unchanged.
//
// All multi-byte values are little-endian. Satisfactory creates the mapping; Minecraft opens it.
// Coordinates in this protocol are always Minecraft space (blocks, Y up, Z south) unless noted;
// the Satisfactory side converts with the helpers at the bottom.
#pragma once

#include <cstdint>

namespace satiscraftory::proto
{
	inline constexpr std::uint32_t kMagic = 0x43544153;  // "SATC"
	inline constexpr std::uint32_t kVersion = 9;
	inline constexpr wchar_t       kMappingName[] = L"Local\\SatisCraftory_v1";

	// 1 Minecraft block == 1 m == 100 Unreal units (DESIGN.md D1).
	inline constexpr double kUnitsPerBlock = 100.0;

	// ---- region offsets ---------------------------------------------------------------------
	inline constexpr std::uint64_t kOffHeader = 0x0;
	inline constexpr std::uint64_t kOffHostState = 0x100;
	inline constexpr std::uint64_t kOffMcState = 0x200;
	inline constexpr std::uint64_t kOffOverlayCtl = 0x300;      // Phase 2
	inline constexpr std::uint64_t kOffOverlaySlotHdr = 0x340;  // Phase 2, 3 x 0x40
	inline constexpr std::uint64_t kOffWaterGrid = 0x400;       // Phase 6
	inline constexpr std::uint64_t kOffInputRing = 0x1000;
	inline constexpr std::uint64_t kOffCreatureTable = 0x12000;  // Phase 4
	inline constexpr std::uint64_t kOffEventRing = 0x17000;
	inline constexpr std::uint64_t kOffWorldEntities = 0x1C000;  // Phase 3
	inline constexpr std::uint64_t kOffCollisionRing = 0x20000;  // Phase 1
	inline constexpr std::uint64_t kCollisionRingBytes = 32ull << 20;
	inline constexpr std::uint64_t kOffOverlayPixels = kOffCollisionRing + kCollisionRingBytes;
	inline constexpr std::uint32_t kMaxOverlayW = 3840;
	inline constexpr std::uint32_t kMaxOverlayH = 2160;
	inline constexpr std::uint64_t kOverlaySlotBytes = std::uint64_t(kMaxOverlayW) * kMaxOverlayH * 4;
	inline constexpr std::uint32_t kOverlaySlots = 3;
	inline constexpr std::uint64_t kOffRenderRing = kOffOverlayPixels + kOverlaySlotBytes * kOverlaySlots;  // Phase 3
	inline constexpr std::uint64_t kRenderRingBytes = 64ull << 20;
	inline constexpr std::uint64_t kMappingBytes = kOffRenderRing + kRenderRingBytes;

	// ---- header @0x0 ------------------------------------------------------------------------
	struct Header
	{
		std::uint32_t magic;
		std::uint32_t version;
		std::uint32_t hostPid;            // Satisfactory
		std::uint32_t mcPid;
		std::uint64_t hostHeartbeatMs;    // GetTickCount64() at last Satisfactory frame
		std::uint64_t mcHeartbeatMs;      // GetTickCount64() at last MC frame
	};
	static_assert(sizeof(Header) == 0x20);

	// ---- Satisfactory -> MC state @0x100 (seqlock: seq odd while writing) ----------------------
	enum HostFlags : std::uint32_t
	{
		kHostInGame = 1u << 0,    // a save is loaded and the pioneer exists
		kHostMenuOpen = 1u << 1,  // a Satisfactory UI owns input; MC should drop held keys
		kHostLoading = 1u << 2,   // loading screen in progress
		kHostMcMode = 1u << 3,    // Minecraft mode is on (off: plain Pioneer mode, MC frozen)
	};

	struct HostState
	{
		std::uint32_t seq;
		std::uint32_t flags;           // HostFlags
		std::uint32_t sessionId;       // hash of the Satisfactory session name (one MC world per session, D9)
		std::uint32_t collisionEpoch;  // bumps when MC must drop all collision data
		double        posX, posY, posZ;  // pioneer feet, MC coords
		float         yaw, pitch;        // authoritative look (MC degrees)
		std::uint32_t teleportSeq;       // MC teleports its player to pos when this changes
		std::uint32_t viewportW, viewportH;
		float         dayHour;           // Satisfactory time of day, 0..24
	};
	static_assert(sizeof(HostState) == 0x40);

	// ---- MC -> Satisfactory state @0x200 (seqlock) --------------------------------------------
	enum McFlags : std::uint32_t
	{
		kMcInWorld = 1u << 0,
		kMcScreenOpen = 1u << 1,  // an MC GUI screen (inventory, chat, ...) is open
		kMcOnGround = 1u << 2,
		kMcSneaking = 1u << 3,
		kMcSprinting = 1u << 4,
		kMcDead = 1u << 5,
		kMcSwimming = 1u << 6,
		kMcFlying = 1u << 7,
	};

	// Identical to SkyCraft's McState (same offsets).
	struct McState
	{
		std::uint32_t seq;
		std::uint32_t flags;          // McFlags
		double        x, y, z;        // interpolated feet position (MC coords)
		float         yaw, pitch;     // MC rotation (degrees)
		float         eyeHeight;      // blocks above feet
		float         sensitivity;    // MC mouse sensitivity option (0..1)
		std::uint32_t teleportAck;    // last HostState::teleportSeq applied
		std::uint32_t guiScale;
		std::uint64_t frameCounter;
		float         fovDeg;         // effective vertical FOV (includes sprint / fluid modifiers)
		float         bobPhase;       // MC walk-bob phase; 0 if bobbing is off
		float         bobAmount;      // MC walk-bob amplitude
		std::uint32_t pad4C;
		double        eyeX, eyeY, eyeZ;  // MC camera position (interpolated, includes sneak eye lerp)

		// Raw 20 Hz physics ticks, so Satisfactory can interpolate on its own frame clock exactly like
		// Minecraft's renderer does with partial ticks.
		std::int64_t tickQpc;             // QueryPerformanceCounter at the (remainder-corrected) tick
		double       prevX, prevY, prevZ;  // feet at the previous tick
		double       curX, curY, curZ;     // feet at the latest tick
		float        tickEyeO, tickEye;      // Camera's smoothed eye height, previous/latest tick
		float        walkDistO, walkDist;    // walk-bob phase inputs
		float        bobO, bob;              // walk-bob amplitude inputs
		float        tickMs;                 // milliseconds per tick (50 unless /tick rate changed)
		std::uint32_t tickPad;

		// Minecraft's camera (F5): 0 first person, 1 third person behind, 2 third person in front,
		// 3 skate camera (Skate 3 mode, v8): Satisfactory shows the view at cam* (with fovDeg) and, while it
		// is on, sends the raw mouse to Minecraft (kInMouseMove) instead of turning its own look angles.
		// v9: cam* is the camera's offset from the feet (x, y, z above), added to the feet Satisfactory
		// draws Steve at, so the camera can't drift against him (the two run on different clocks).
		std::uint32_t cameraMode;
		float         cameraDistance;
		double        camX, camY, camZ;     // skate camera, offset from the feet (MC blocks)
		float         camYaw, camPitch;     // skate camera rotation (MC degrees)
	};
	static_assert(sizeof(McState) == 0xE8);
	inline constexpr std::uint32_t kCameraSkate = 3;  // McState::cameraMode: Skate 3's camera
	static_assert(sizeof(McState) <= 0x100);

	// ---- overlay triple buffer @0x300 (as SkyCraft) -------------------------------------------
	// Minecraft's hand + HUD + screens on a transparent background, premultiplied alpha, RGBA8.
	// state: bits 0-1 = index of the "middle" slot, bit 2 = middle holds an unread frame.
	// Writer (MC) renders into its private back slot, then xchg(state, back | kDirty) and keeps the
	// returned index as its new back slot. Reader (Satisfactory) does xchg(state, front) only when the
	// dirty bit is set and keeps the returned index as its new front slot.
	inline constexpr std::uint32_t kOverlayDirty = 1u << 2;

	struct OverlayCtl
	{
		std::uint32_t state;
		std::uint32_t pad;
		std::uint64_t framesPublished;
	};

	struct OverlaySlotHdr
	{
		std::uint32_t width;
		std::uint32_t height;
		std::uint32_t flags;  // bit0: rows are bottom-up
		std::uint32_t pad;
		std::uint64_t frameId;
		std::uint8_t  reserved[0x40 - 0x18];
	};
	static_assert(sizeof(OverlaySlotHdr) == 0x40);

	// ---- input ring @0x1000 (Satisfactory produces, MC consumes) -------------------------------
	inline constexpr std::uint32_t kInputRingEntries = 4096;  // power of two
	inline constexpr std::uint64_t kInputRingHeadOff = 0x00;  // u64, written by Satisfactory
	inline constexpr std::uint64_t kInputRingTailOff = 0x40;  // u64, written by MC
	inline constexpr std::uint64_t kInputRingDataOff = 0x80;

	enum InputType : std::uint16_t
	{
		kInKey = 1,          // code = SDL scancode, a = 1 press / 0 release
		kInMouseButton = 2,  // code = SDL button (1 L, 2 M, 3 R, 4 X1, 5 X2), a = 1 press / 0 release
		kInScroll = 3,       // a = wheel notches * 120 (positive = up)
		kInCursor = 4,       // a, b = absolute cursor position in overlay pixels
		kInText = 5,         // a = unicode code point
		kInReleaseAll = 6,   // release every held key/button (input focus left MC)
		kInHurt = 7,         // Phase 4: Satisfactory hurt the pioneer
		kInOpenMenu = 8,     // open Minecraft's pause/options menu
		kInMouseMove = 9,    // a, b = raw mouse delta (counts)
	};

	struct InputEvent
	{
		std::uint16_t type;
		std::uint16_t code;
		std::int32_t  a;
		std::int32_t  b;
		std::int32_t  c;
	};
	static_assert(sizeof(InputEvent) == 16);

	// ---- event ring @0x17000 (MC -> Satisfactory) ----------------------------------------------
	inline constexpr std::uint32_t kEventRingEntries = 512;  // power of two
	inline constexpr std::uint64_t kEventRingHeadOff = 0x00;  // u64, written by MC
	inline constexpr std::uint64_t kEventRingTailOff = 0x40;  // u64, written by Satisfactory
	inline constexpr std::uint64_t kEventRingDataOff = 0x80;

	enum McEventType : std::uint32_t
	{
		kEvHello = 0,       // MC opened the mapping (debug)
		kEvPlayerDied = 2,  // the Minecraft player died: kill the pioneer
	};

	struct McEvent
	{
		std::uint32_t type;
		std::uint32_t id;
		float         a, b, c, d;
		std::uint32_t flags;
		std::uint32_t extra;
	};
	static_assert(sizeof(McEvent) == 32);

	// ---- collision ring @0x20000 (Satisfactory produces, MC consumes) --------------------------
	// Byte ring (as SkyCraft). Every message starts 8-byte aligned with {u32 type, u32 payloadBytes}.
	// A kColPad message means "skip to the start of the ring".
	inline constexpr std::uint64_t kColRingHeadOff = 0x00;  // u64 total bytes written
	inline constexpr std::uint64_t kColRingTailOff = 0x40;  // u64 total bytes consumed
	inline constexpr std::uint64_t kColRingDataOff = 0x80;
	inline constexpr std::uint64_t kColRingDataBytes = kCollisionRingBytes - kColRingDataOff;

	// Satisfactory's world is streamed in cubes of this many blocks (must match Java).
	inline constexpr int kColRegionSize = 8;

	enum ColType : std::uint32_t
	{
		kColPad = 0,
		kColClear = 1,   // payload: u32 epoch
		kColRegion = 2,  // payload: ColRegion + ColBlock[count]
		kColTris = 3,    // payload: ColRegion (count = triangles) + ColTri[count]; sent before kColRegion
	};

	// Exact Satisfactory collision triangle (MC space) for the player's smooth collider.
	enum ColTriFlags : std::uint32_t
	{
		kTriStairHelper = 1u << 0,  // walkable, never a wall (unused so far)
		kTriTerrain = 1u << 3,      // the land (a heightfield)
	};

	struct ColTri
	{
		float         v[9];
		std::uint32_t flags;
	};
	static_assert(sizeof(ColTri) == 40);

	struct ColMsgHeader
	{
		std::uint32_t type;
		std::uint32_t payloadBytes;
	};

	// Replaces all Satisfactory collision inside the inclusive block box [min, max].
	struct ColRegion
	{
		std::int32_t  minX, minY, minZ;
		std::int32_t  maxX, maxY, maxZ;
		std::uint32_t epoch;
		std::uint32_t count;
	};
	static_assert(sizeof(ColRegion) == 32);

	// One block's worth of Satisfactory collision as an 8x8x8 occupancy mask.
	// bits[y] bit (z * 8 + x) is sub-voxel (x, y, z), each 1/8 block, in MC axes.
	struct ColBlock
	{
		std::int32_t  x, y, z;
		std::uint32_t pad;
		std::uint64_t bits[8];
	};
	static_assert(sizeof(ColBlock) == 80);

	// ---- render ring (MC -> Satisfactory, as SkyCraft) ------------------------------------------
	// Byte ring like the collision ring. Minecraft ships what its own renderers build (posed models,
	// item quads) plus the textures they use; Satisfactory draws them as its own meshes, lit by its
	// scene. Every message starts 8-byte aligned with {u32 type, u32 payloadBytes}; kRenPad = skip to
	// the start of the ring.
	inline constexpr std::uint64_t kRenRingHeadOff = 0x00;
	inline constexpr std::uint64_t kRenRingTailOff = 0x40;
	inline constexpr std::uint64_t kRenRingDataOff = 0x80;
	inline constexpr std::uint64_t kRenRingDataBytes = kRenderRingBytes - kRenRingDataOff;

	enum RenType : std::uint32_t
	{
		kRenPad = 0,
		kRenAtlas = 1,        // RenAtlas + RGBA8 pixels (w * h * 4), top row first: texture 0
		kRenSection = 2,      // RenSection + RenVertex[vertexCount] (triangle list, atlas UVs, positions
		                      // relative to the section origin); 0 vertices = remove
		kRenClearAll = 3,     // drop everything (new link, resource reload)
		kRenTexture = 4,      // RenTexture + RGBA8 pixels: an entity texture (player skin, armour, ...)
		kRenAvatar = 5,       // RenAvatar + RenBatch[batchCount] + RenVertex[vertexCount]: the player's
		                      // model this frame, relative to the feet; 0 batches = not shown (first person)
		kRenScene = 6,        // RenScene + RenBatch[batchCount] + RenVertex[vertexCount]: every other entity,
		                      // block entity and particle this frame, relative to RenScene's origin
		kRenAtlasRegion = 7,  // RenAtlasRegion + RGBA8 pixels: an animated sprite's current frame
		kRenLights = 8,       // RenLights + RenLight[count]: a section's light-emitting blocks (sent after
		                      // its kRenSection; 0 = none)
		kRenSolids = 10,      // RenSolids + 512-byte bitset (bit x + 16z + 256y): which blocks of a section
		                      // Satisfactory's pioneer, creatures and vehicles collide with (0 = none)
	};

	struct RenLights
	{
		std::int32_t  sx, sy, sz;  // section coords, as in RenSection
		std::uint32_t count;
	};

	enum LightKind : std::uint8_t
	{
		kLightSteady = 0,
		kLightFlame = 1,  // torches, fire, campfires, candles: flicker
		kLightLava = 2,   // lava, magma: a slow glow
	};

	struct RenLight
	{
		std::uint8_t  x, y, z;  // block within the section
		std::uint8_t  level;    // Minecraft light emission, 1-15
		std::uint32_t color;    // RGB8 (r low byte); top byte: LightKind in bits 0-3, hazard in 4-7
	};
	static_assert(sizeof(RenLight) == 8);

	struct RenSolids
	{
		std::int32_t  sx, sy, sz;  // section coords, as in RenSection
		std::uint32_t count;       // solid blocks (0: none, and no bitset follows)
	};

	struct RenSection
	{
		std::int32_t  sx, sy, sz;   // section coords (16-block cubes)
		std::uint32_t vertexCount;  // multiple of 3
	};
	static_assert(sizeof(RenSection) == 16);

	struct RenAtlas
	{
		std::uint32_t width, height;
	};

	struct RenAtlasRegion
	{
		std::uint32_t x, y, width, height;  // pixels in the combined atlas (kRenAtlas)
	};

	struct RenTexture
	{
		std::uint32_t id;  // 1+, referenced by RenBatch::texture
		std::uint32_t width, height;
		std::uint32_t pad;
	};

	struct RenAvatar
	{
		std::uint32_t batchCount;
		std::uint32_t vertexCount;
		std::int64_t  poseQpc;  // QueryPerformanceCounter of the moment this pose shows (Satisfactory
		                        // interpolates between poses on its own clock, like the camera's ticks)
	};
	static_assert(sizeof(RenAvatar) == 16);

	struct RenScene
	{
		double        originX, originY, originZ;  // MC block the positions are relative to
		std::uint32_t batchCount;
		std::uint32_t vertexCount;
	};
	static_assert(sizeof(RenScene) == 32);

	struct RenBatch
	{
		std::uint32_t texture;  // 0: the block/item atlas, else a RenTexture id
		std::uint32_t first;    // first vertex
		std::uint32_t count;    // vertices (multiple of 3)
		std::uint32_t flags;    // bit0: translucent (blended)
	};

	struct RenVertex
	{
		float         x, y, z;  // MC coords (blocks), relative to the message's origin
		float         u, v;     // texture UV
		std::uint32_t color;    // RGBA8 (r in the low byte): tint * ambient occlusion
		std::uint32_t light;    // low byte: block light 0-15, next byte: sky light 0-15
		std::uint32_t flags;    // bit0: cutout (alpha test), bit1: translucent, bits 4-6: face normal
		                        // (Direction ordinal + 1), bits 8-11: block light emission (0-15, sections)
	};
	static_assert(sizeof(RenVertex) == 32);

	// ---- world entities @0x1C000 (MC -> Satisfactory, seqlock, as SkyCraft) ----------------------
	// Small Minecraft things drawn each frame, and the outline of the targeted block. Phase 3a uses the
	// outline and block-breaking cracks; dropped items and arrows come later.
	inline constexpr std::uint32_t kMaxWorldEntities = 160;

	enum WorldEntityKind : std::uint32_t
	{
		kWeArrow = 1,
		kWeItem = 2,
		kWeTrident = 3,
		kWeBlock = 4,
		kWeCrack = 5,   // block-breaking cracks over the box at (x, y, z) of size ext, uv[0] = crack stage
		kWeShadow = 6,
	};

	struct WorldEntity
	{
		std::uint32_t kind;        // WorldEntityKind
		std::uint32_t id;          // MC entity id (stable while it exists)
		float         x, y, z;     // MC coords
		float         yaw, pitch;  // MC degrees
		float         scale;
		float         ext[3];      // kWeCrack: box size
		float         uv[3][4];    // atlas rects {u0, v0, u1, v1}
		std::uint32_t tint;        // RGBA8; 0 = none
	};
	static_assert(sizeof(WorldEntity) == 96);

	struct WorldEntities
	{
		std::uint32_t seq;
		std::uint32_t count;
		std::uint32_t hasSelection;           // draw an outline around the targeted block
		float         selMin[3], selMax[3];   // MC coords
		std::uint8_t  pad[0x40 - 36];
		WorldEntity   entities[kMaxWorldEntities];
	};
	static_assert(sizeof(WorldEntities) == 0x40 + sizeof(WorldEntity) * kMaxWorldEntities);
	static_assert(kOffWorldEntities + sizeof(WorldEntities) <= kOffCollisionRing);

	// ---- coordinate mapping (Satisfactory side) ------------------------------------------------
	// Unreal: Z up, left-handed, centimetres. Minecraft: Y up, right-handed, blocks. Swapping the Y
	// and Z axes also swaps handedness, so no sign flips are needed for positions.
	struct Vec3d
	{
		double x, y, z;
	};

	constexpr Vec3d UeToMc(Vec3d ue) { return { ue.x / kUnitsPerBlock, ue.z / kUnitsPerBlock, ue.y / kUnitsPerBlock }; }
	constexpr Vec3d McToUe(Vec3d mc) { return { mc.x * kUnitsPerBlock, mc.z * kUnitsPerBlock, mc.y * kUnitsPerBlock }; }

	// UE yaw 0 faces +X and turns toward +Y; MC yaw 0 faces +Z (south) and 90 faces -X.
	// Facing +X in UE (yaw 0) is MC +X, which MC calls yaw -90. UE pitch up is MC pitch negative.
	constexpr float UeYawToMc(float ueYaw) { return ueYaw - 90.0f; }
	constexpr float McYawToUe(float mcYaw) { return mcYaw + 90.0f; }
	constexpr float UePitchToMc(float uePitch) { return -uePitch; }
	constexpr float McPitchToUe(float mcPitch) { return -mcPitch; }
}
