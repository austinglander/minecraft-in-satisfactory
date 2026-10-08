package dev.satiscraftory.client.skate;

import dev.satiscraftory.world.SatisCollision;
import dev.satiscraftory.world.SatisTri;
import java.util.ArrayList;
import java.util.List;
import net.minecraft.client.multiplayer.ClientLevel;
import net.minecraft.core.BlockPos;
import net.minecraft.core.Direction;
import net.minecraft.world.level.block.state.BlockState;
import net.minecraft.world.phys.AABB;
import net.minecraft.world.phys.Vec3;
import net.minecraft.world.phys.shapes.Shapes;
import net.minecraft.world.phys.shapes.VoxelShape;

/**
 * The skater's world around a point: Satisfactory's collision triangles and Minecraft's block
 * collision boxes (as triangles, faces between two full blocks left out), relative to {@code origin}.
 * Rails come later (DESIGN.md §16.3, S4).
 */
public final class SkateWorld {
	/** Horizontal and vertical reach (m) of one build. */
	static final double RADIUS = 48.0, HEIGHT = 24.0;

	private SkateWorld() {
	}

	public static SkateNative.World build(ClientLevel level, Vec3 around, Vec3 origin) {
		FloatList out = new FloatList();
		AABB box = new AABB(around.x - RADIUS, around.y - HEIGHT, around.z - RADIUS, around.x + RADIUS, around.y + HEIGHT, around.z + RADIUS);
		List<SatisTri> tris = new ArrayList<>();
		SatisCollision.trianglesNear(box, tris);
		for (SatisTri t : tris) {
			// Satisfactory's winding isn't reliable; floors (mostly horizontal) are turned to face up.
			double ux = t.bx - t.ax, uy = t.by - t.ay, uz = t.bz - t.az, vx = t.cx - t.ax, vy = t.cy - t.ay, vz = t.cz - t.az;
			double nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx;
			boolean flip = ny < 0 && ny * ny > 0.25 * (nx * nx + ny * ny + nz * nz);
			out.add(t.ax - origin.x, t.ay - origin.y, t.az - origin.z);
			if (flip) {
				out.add(t.cx - origin.x, t.cy - origin.y, t.cz - origin.z);
				out.add(t.bx - origin.x, t.by - origin.y, t.bz - origin.z);
			} else {
				out.add(t.bx - origin.x, t.by - origin.y, t.bz - origin.z);
				out.add(t.cx - origin.x, t.cy - origin.y, t.cz - origin.z);
			}
		}
		if (level != null) {
			addBlocks(level, box, origin, out);
		}
		return new SkateNative.World(out.toArray(), List.of());
	}

	private static void addBlocks(ClientLevel level, AABB box, Vec3 origin, FloatList out) {
		BlockPos.MutableBlockPos pos = new BlockPos.MutableBlockPos();
		BlockPos.MutableBlockPos next = new BlockPos.MutableBlockPos();
		int x0 = (int) Math.floor(box.minX), x1 = (int) Math.floor(box.maxX);
		int y0 = Math.max((int) Math.floor(box.minY), level.getMinY()), y1 = Math.min((int) Math.floor(box.maxY), level.getMaxY());
		int z0 = (int) Math.floor(box.minZ), z1 = (int) Math.floor(box.maxZ);
		// By chunk section, skipping all-air ones (most of them: this is a void world).
		for (int cx = x0 >> 4; cx <= x1 >> 4; cx++) {
			for (int cz = z0 >> 4; cz <= z1 >> 4; cz++) {
				if (!level.hasChunk(cx, cz)) {
					continue;
				}
				var chunk = level.getChunk(cx, cz);
				for (int sy = y0 >> 4; sy <= y1 >> 4; sy++) {
					var section = chunk.getSection(level.getSectionIndexFromSectionY(sy));
					if (section == null || section.hasOnlyAir()) {
						continue;
					}
					int bx0 = Math.max(x0, cx << 4), bx1 = Math.min(x1, (cx << 4) + 15);
					int bz0 = Math.max(z0, cz << 4), bz1 = Math.min(z1, (cz << 4) + 15);
					int by0 = Math.max(y0, sy << 4), by1 = Math.min(y1, (sy << 4) + 15);
					for (int x = bx0; x <= bx1; x++) {
						for (int z = bz0; z <= bz1; z++) {
							for (int y = by0; y <= by1; y++) {
								addBlock(level, pos.set(x, y, z), next, origin, out);
							}
						}
					}
				}
			}
		}
	}

	private static void addBlock(ClientLevel level, BlockPos.MutableBlockPos pos, BlockPos.MutableBlockPos next, Vec3 origin, FloatList out) {
		BlockState state = level.getBlockState(pos);
		if (state.isAir()) {
			return;
		}
		VoxelShape shape = state.getCollisionShape(level, pos);
		if (shape.isEmpty()) {
			return;
		}
		boolean full = shape == Shapes.block() || Shapes.block().equals(shape);
		for (AABB b : shape.toAabbs()) {
			for (Direction face : Direction.values()) {
				if (full) {
					next.setWithOffset(pos, face);
					BlockState neighbour = level.getBlockState(next);
					if (!neighbour.isAir() && neighbour.isCollisionShapeFullBlock(level, next)) {
						continue; // hidden between two full blocks
					}
				}
				addFace(out, b.move(pos.getX() - origin.x, pos.getY() - origin.y, pos.getZ() - origin.z), face);
			}
		}
	}

	/** One face of a box as two triangles, wound so its normal points out. */
	private static void addFace(FloatList out, AABB b, Direction face) {
		double x0 = b.minX, y0 = b.minY, z0 = b.minZ, x1 = b.maxX, y1 = b.maxY, z1 = b.maxZ;
		double[][] q = switch (face) {
			case UP -> new double[][] { { x0, y1, z0 }, { x0, y1, z1 }, { x1, y1, z1 }, { x1, y1, z0 } };
			case DOWN -> new double[][] { { x0, y0, z0 }, { x1, y0, z0 }, { x1, y0, z1 }, { x0, y0, z1 } };
			case NORTH -> new double[][] { { x0, y0, z0 }, { x0, y1, z0 }, { x1, y1, z0 }, { x1, y0, z0 } };
			case SOUTH -> new double[][] { { x0, y0, z1 }, { x1, y0, z1 }, { x1, y1, z1 }, { x0, y1, z1 } };
			case WEST -> new double[][] { { x0, y0, z0 }, { x0, y0, z1 }, { x0, y1, z1 }, { x0, y1, z0 } };
			case EAST -> new double[][] { { x1, y0, z0 }, { x1, y1, z0 }, { x1, y1, z1 }, { x1, y0, z1 } };
		};
		for (int i : new int[] { 0, 1, 2, 0, 2, 3 }) {
			out.add(q[i][0], q[i][1], q[i][2]);
		}
	}

	/** A growable float array. */
	private static final class FloatList {
		private float[] data = new float[4096];
		private int size;

		void add(double x, double y, double z) {
			if (this.size + 3 > this.data.length) {
				this.data = java.util.Arrays.copyOf(this.data, this.data.length * 2);
			}
			this.data[this.size++] = (float) x;
			this.data[this.size++] = (float) y;
			this.data[this.size++] = (float) z;
		}

		float[] toArray() {
			return java.util.Arrays.copyOf(this.data, this.size);
		}
	}
}
