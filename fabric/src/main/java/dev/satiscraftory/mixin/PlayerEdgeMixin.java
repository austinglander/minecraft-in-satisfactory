package dev.satiscraftory.mixin;

import dev.satiscraftory.SlideState;
import dev.satiscraftory.world.SatisCollision;
import dev.satiscraftory.world.SatisTri;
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
 * Crouching on Satisfactory ground. Minecraft finds edges by looking for block collision under the
 * player, but the player collides with Satisfactory's exact triangles (not its voxels), so every
 * direction looked like a drop and crouching froze the player there. Near Satisfactory geometry nothing
 * counts as a drop: crouch doesn't stop at its edges (owner's call in R02.1; finding real edges on
 * triangle ground was too unreliable, revisit later, DESIGN §14b). Minecraft blocks keep vanilla
 * edge-stopping. A slide (SlideState) goes off any edge, like Satisfactory's.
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
		List<SatisTri> tris = new ArrayList<>();
		SatisCollision.trianglesNear(new AABB(bb.minX + dx - 0.5, bb.minY - maxFall - 0.5, bb.minZ + dz - 0.5, bb.maxX + dx + 0.5, bb.minY + 0.1, bb.maxZ + dz + 0.5), tris);
		if (!tris.isEmpty()) {
			cir.setReturnValue(false);
		}
	}
}
