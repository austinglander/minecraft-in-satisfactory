package dev.satiscraftory.mixin;

import dev.satiscraftory.world.SatisCollision;
import net.minecraft.core.BlockPos;
import net.minecraft.world.entity.ai.navigation.PathNavigation;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfoReturnable;

/**
 * Mobs wander on Satisfactory ground. Wandering (RandomStrollGoal and co.) only accepts a random spot
 * whose block below is solid; Satisfactory's ground is air to Minecraft, so every spot was refused and
 * mobs stood still unless they had a target to chase (which doesn't ask).
 */
@Mixin(PathNavigation.class)
public abstract class WanderMixin {
	@Inject(method = "isStableDestination", at = @At("RETURN"), cancellable = true)
	private void satiscraftory$standOnSatisfactory(BlockPos pos, CallbackInfoReturnable<Boolean> cir) {
		if (!cir.getReturnValueZ() && SatisCollision.supportsFromBelow(pos) && SatisCollision.groundTop(pos) < 0.5F) {
			cir.setReturnValue(true);
		}
	}
}
