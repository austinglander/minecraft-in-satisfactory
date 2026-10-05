package dev.satiscraftory.client.mixin;

import dev.satiscraftory.client.SatisClient;
import dev.satiscraftory.client.SatisCollider;
import net.minecraft.client.player.LocalPlayer;
import net.minecraft.world.entity.Entity;
import net.minecraft.world.phys.Vec3;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfoReturnable;

/**
 * After vanilla has collided the local player's movement with Minecraft blocks, collide it with
 * Satisfactory's exact triangles (smooth slopes instead of voxel stair-steps), as SkyCraft does.
 */
@Mixin(Entity.class)
public abstract class EntityCollideMixin {
	@Inject(method = "collide", at = @At("RETURN"), cancellable = true)
	private void satiscraftory$smoothSatisfactoryCollision(Vec3 movement, CallbackInfoReturnable<Vec3> cir) {
		if ((Object) this instanceof LocalPlayer player && SatisClient.linked() && !player.noPhysics) {
			cir.setReturnValue(SatisCollider.collide(player, cir.getReturnValue()));
		}
	}
}
