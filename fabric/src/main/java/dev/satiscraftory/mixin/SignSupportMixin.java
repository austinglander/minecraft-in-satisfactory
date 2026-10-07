package dev.satiscraftory.mixin;

import dev.satiscraftory.world.SatisCollision;
import net.minecraft.core.BlockPos;
import net.minecraft.world.level.LevelReader;
import net.minecraft.world.level.block.BannerBlock;
import net.minecraft.world.level.block.StandingSignBlock;
import net.minecraft.world.level.block.state.BlockState;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfoReturnable;

/**
 * Standing signs and banners stand on Satisfactory's ground (they check the block below with isSolid,
 * which BlockStateBaseMixin's sturdiness rule doesn't reach).
 */
@Mixin({ StandingSignBlock.class, BannerBlock.class })
public abstract class SignSupportMixin {
	@Inject(method = "canSurvive", at = @At("HEAD"), cancellable = true)
	private void satiscraftory$standsOnSatisfactory(BlockState state, LevelReader level, BlockPos pos, CallbackInfoReturnable<Boolean> cir) {
		if (SatisCollision.supportsFromBelow(pos)) {
			cir.setReturnValue(true);
		}
	}
}
