package dev.satiscraftory.mixin;

import dev.satiscraftory.world.SatisCollision;
import net.minecraft.core.BlockPos;
import net.minecraft.world.entity.PathfinderMob;
import net.minecraft.world.entity.ai.util.GoalUtils;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfoReturnable;

/**
 * Random wander spots inside Satisfactory ground are moved up out of it (LandRandomPos), as they are
 * out of solid blocks: such cells count as solid, by the same rule the pathfinder uses (PathTypeMixin).
 */
@Mixin(GoalUtils.class)
public abstract class GoalSolidMixin {
	@Inject(method = "isSolid", at = @At("RETURN"), cancellable = true)
	private static void satiscraftory$satisfactoryIsSolid(PathfinderMob mob, BlockPos pos, CallbackInfoReturnable<Boolean> cir) {
		if (!cir.getReturnValueZ() && SatisCollision.hasGeometry(pos)
			&& (SatisCollision.groundTop(pos) >= 0.5F || SatisCollision.solidFraction(pos) >= 0.25F)) {
			cir.setReturnValue(true);
		}
	}
}
