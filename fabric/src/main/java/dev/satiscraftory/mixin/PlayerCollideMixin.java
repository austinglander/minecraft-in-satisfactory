package dev.satiscraftory.mixin;

import dev.satiscraftory.world.SatisCollider;
import dev.satiscraftory.world.SatisCollision;
import net.minecraft.world.entity.Entity;
import net.minecraft.world.entity.player.Player;
import net.minecraft.world.phys.Vec3;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfoReturnable;

/**
 * Players walk on Satisfactory's exact triangles (SatisCollider), on the client and on the integrated
 * server alike, so both agree on where the ground is.
 */
@Mixin(Entity.class)
public abstract class PlayerCollideMixin {
	@Inject(method = "collide", at = @At("RETURN"), cancellable = true)
	private void satiscraftory$smoothSatisfactoryCollision(Vec3 movement, CallbackInfoReturnable<Vec3> cir) {
		if ((Object) this instanceof Player player && !player.noPhysics && SatisCollision.usesSmoothCollider(player)) {
			cir.setReturnValue(SatisCollider.collide(player, cir.getReturnValue()));
		}
	}
}
