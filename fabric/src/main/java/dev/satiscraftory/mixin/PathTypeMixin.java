package dev.satiscraftory.mixin;

import dev.satiscraftory.world.SatisCollision;
import net.minecraft.core.BlockPos;
import net.minecraft.world.level.BlockGetter;
import net.minecraft.world.level.pathfinder.PathType;
import net.minecraft.world.level.pathfinder.WalkNodeEvaluator;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfoReturnable;

/**
 * Minecraft's pathfinder only sees blocks, so to it Satisfactory's ground is open air (a drop) and its
 * walls aren't there. A cell holding a fair share of Satisfactory geometry counts as solid: mobs then
 * walk on the terrain (the cell above solid ground is walkable) and path around buildings.
 */
@Mixin(WalkNodeEvaluator.class)
public abstract class PathTypeMixin {
	@Inject(method = "getPathTypeFromState", at = @At("RETURN"), cancellable = true)
	private static void satiscraftory$satisfactoryIsSolid(BlockGetter level, BlockPos pos, CallbackInfoReturnable<PathType> cir) {
		if (cir.getReturnValue() != PathType.OPEN || !SatisCollision.hasGeometry(pos)) {
			return;
		}
		// Thin terrain surfaces: the cell is ground if the surface reaches its upper half or fills enough of it.
		if (SatisCollision.groundTop(pos) >= 0.5F || SatisCollision.solidFraction(pos) >= 0.25F) {
			cir.setReturnValue(PathType.BLOCKED);
		}
	}
}
