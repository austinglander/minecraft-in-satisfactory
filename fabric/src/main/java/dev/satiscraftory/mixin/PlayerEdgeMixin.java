package dev.satiscraftory.mixin;

import dev.satiscraftory.SlideState;
import dev.satiscraftory.world.SatisCollision;
import dev.satiscraftory.world.SatisTri;
import dev.satiscraftory.world.TriCollider;
import java.util.ArrayList;
import java.util.List;
import net.minecraft.world.entity.MoverType;
import net.minecraft.world.entity.player.Player;
import net.minecraft.world.phys.AABB;
import net.minecraft.world.phys.Vec3;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfoReturnable;

/**
 * Crouching stops at edges of Satisfactory ground too. Minecraft finds edges by looking for block
 * collision under the player, but the player collides with Satisfactory's exact triangles (not its
 * voxels), so every direction looked like a drop and crouching froze the player there. The fall test
 * also looks for walkable triangles under the moved feet. A slide (SlideState) goes off edges like Satisfactory's.
 */
@Mixin(Player.class)
public abstract class PlayerEdgeMixin {
	@Inject(method = "maybeBackOffFromEdge", at = @At("HEAD"), cancellable = true)
	private void satiscraftory$slideOffEdges(Vec3 delta, MoverType moverType, CallbackInfoReturnable<Vec3> cir) {
		Player self = (Player) (Object) this;
		if (SlideState.sliding && self.level().isClientSide()) {
			cir.setReturnValue(delta);
		}
	}

	@Inject(method = "canFallAtLeast", at = @At("RETURN"), cancellable = true)
	private void satiscraftory$satisfactoryGround(double dx, double dz, double maxFall, CallbackInfoReturnable<Boolean> cir) {
		Player self = (Player) (Object) this;
		if (!cir.getReturnValueZ() || !SatisCollision.usesSmoothCollider(self)) {
			return;
		}
		AABB bb = self.getBoundingBox();
		double minX = bb.minX + dx, maxX = bb.maxX + dx, minZ = bb.minZ + dz, maxZ = bb.maxZ + dz;
		List<SatisTri> tris = new ArrayList<>();
		SatisCollision.trianglesNear(new AABB(minX, bb.minY - maxFall - 0.1, minZ, maxX, bb.minY + 0.1, maxZ), tris);
		if (tris.isEmpty()) {
			return;
		}
		double lowest = bb.minY - maxFall - 1.0E-5;
		double[][] feet = { { (minX + maxX) / 2, (minZ + maxZ) / 2 }, { minX, minZ }, { maxX, minZ }, { minX, maxZ }, { maxX, maxZ } };
		for (double[] p : feet) {
			// Only ground you could stand on: a cliff face just past the rim is a drop, not a slope to creep down.
			double g = TriCollider.walkableGroundAt(tris, p[0], bb.minY, p[1], 1.0E-3);
			if (!Double.isNaN(g) && g >= lowest) {
				cir.setReturnValue(false); // ground within reach: not a drop
				return;
			}
		}
	}
}
