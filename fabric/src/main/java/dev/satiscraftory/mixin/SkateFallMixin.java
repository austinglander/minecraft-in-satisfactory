package dev.satiscraftory.mixin;

import dev.satiscraftory.skate.SkateState;
import net.minecraft.world.damagesource.DamageSource;
import net.minecraft.world.entity.LivingEntity;
import net.minecraft.world.entity.player.Player;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfoReturnable;

/** No fall damage while skating: the skate simulation lands drops (and bails) on its own terms. */
@Mixin(LivingEntity.class)
public abstract class SkateFallMixin {
	@Inject(method = "causeFallDamage", at = @At("HEAD"), cancellable = true)
	private void satiscraftory$noFallDamageSkating(double distance, float multiplier, DamageSource source, CallbackInfoReturnable<Boolean> cir) {
		if (SkateState.skating && (Object) this instanceof Player) {
			cir.setReturnValue(false);
		}
	}
}
