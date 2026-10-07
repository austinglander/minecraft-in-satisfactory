package dev.satiscraftory.world;

import java.util.ArrayList;
import java.util.List;
import net.minecraft.core.BlockPos;
import net.minecraft.core.Direction;
import net.minecraft.world.phys.AABB;
import net.minecraft.world.phys.BlockHitResult;
import net.minecraft.world.phys.HitResult;
import net.minecraft.world.phys.Vec3;

/**
 * Makes Minecraft ray casts (the F5 camera's zoom, later projectiles and the crosshair pick) hit
 * Satisfactory's exact collision triangles (ported from SkyCraft's SkyClip, without its digging).
 * Vanilla still clips against real Minecraft blocks; whichever is nearer wins.
 */
public final class SatisClip {
	private SatisClip() {
	}

	public enum Use {
		/** A projectile or the camera: the hit cell is the one the surface is in. */
		PROJECTILE,
		/** The player's crosshair: the hit cell is where a block placed against the surface goes. */
		PICK
	}

	private static final ThreadLocal<List<SatisTri>> SCRATCH = ThreadLocal.withInitial(ArrayList::new);

	public static BlockHitResult refine(Vec3 from, Vec3 to, BlockHitResult vanilla, Use use) {
		SatisRay.Hit hit = cast(from, to);
		if (hit == null) {
			return vanilla;
		}
		Vec3 location = new Vec3(hit.x(), hit.y(), hit.z());
		if (vanilla.getType() != HitResult.Type.MISS && from.distanceToSqr(vanilla.getLocation()) <= from.distanceToSqr(location)) {
			return vanilla;
		}
		Direction face = Direction.values()[SatisRay.dominantFace(hit.nx(), hit.ny(), hit.nz())];
		int[] cell = use == Use.PICK ? SatisRay.placementCell(hit) : SatisRay.surfaceCell(hit);
		return new SatisHitResult(location, face, new BlockPos(cell[0], cell[1], cell[2]), hit);
	}

	/** Nearest Satisfactory triangle hit on the segment, or null. */
	public static SatisRay.Hit cast(Vec3 from, Vec3 to) {
		List<SatisTri> tris = SCRATCH.get();
		tris.clear();
		SatisCollision.trianglesNear(new AABB(from, to).inflate(0.01), tris);
		if (tris.isEmpty()) {
			return null;
		}
		SatisRay.Hit hit = SatisRay.cast(tris, from.x, from.y, from.z, to.x, to.y, to.z);
		tris.clear();
		return hit;
	}

	/** A hit on Satisfactory geometry (not a Minecraft block). Keeps the exact surface normal and triangle. */
	public static final class SatisHitResult extends BlockHitResult {
		public final double nx, ny, nz;
		public final SatisRay.Hit hit;

		public SatisHitResult(Vec3 location, Direction direction, BlockPos pos, SatisRay.Hit hit) {
			super(location, direction, pos, false);
			this.nx = hit.nx();
			this.ny = hit.ny();
			this.nz = hit.nz();
			this.hit = hit;
		}
	}
}
