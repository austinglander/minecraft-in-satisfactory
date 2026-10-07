package dev.satiscraftory.mixin;

import dev.satiscraftory.world.SatisCollision;
import net.minecraft.core.BlockPos;
import net.minecraft.core.Direction;
import net.minecraft.world.level.LevelReader;
import net.minecraft.world.level.block.WallBannerBlock;
import net.minecraft.world.level.block.WallSignBlock;
import net.minecraft.world.level.block.state.BlockState;
import net.minecraft.world.level.block.state.properties.BlockStateProperties;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfoReturnable;

/** Wall signs and wall banners hang on Satisfactory's walls (the cell behind them holds its geometry). */
@Mixin({ WallSignBlock.class, WallBannerBlock.class })
public abstract class WallSignSupportMixin {
	@Inject(method = "canSurvive", at = @At("HEAD"), cancellable = true)
	private void satiscraftory$hangsOnSatisfactory(BlockState state, LevelReader level, BlockPos pos, CallbackInfoReturnable<Boolean> cir) {
		if (!state.hasProperty(BlockStateProperties.HORIZONTAL_FACING)) {
			return;
		}
		Direction facing = state.getValue(BlockStateProperties.HORIZONTAL_FACING);
		BlockPos behind = pos.relative(facing.getOpposite());
		if (SatisCollision.solidFraction(behind) >= 0.2F || SatisCollision.solidFraction(pos) >= 0.2F) {
			cir.setReturnValue(true);
		}
	}
}
