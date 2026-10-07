package dev.satiscraftory.mixin;

import com.llamalad7.mixinextras.injector.wrapoperation.Operation;
import com.llamalad7.mixinextras.injector.wrapoperation.WrapOperation;
import net.minecraft.world.entity.projectile.arrow.AbstractArrow;
import net.minecraft.world.level.ClipContext;
import net.minecraft.world.level.Level;
import net.minecraft.world.phys.BlockHitResult;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import dev.satiscraftory.world.SatisClip;

/**
 * Arrows and tridents hit Satisfactory's exact surfaces (as SkyCraft). They then stick where they hit:
 * the block state there is air, the same as what they recorded on impact, so vanilla never makes them
 * fall out.
 */
@Mixin(AbstractArrow.class)
public abstract class AbstractArrowMixin {
	@WrapOperation(
		method = "tick",
		at = @At(value = "INVOKE", target = "Lnet/minecraft/world/level/Level;clipIncludingBorder(Lnet/minecraft/world/level/ClipContext;)Lnet/minecraft/world/phys/BlockHitResult;")
	)
	private BlockHitResult satiscraftory$hitSatisfactory(Level level, ClipContext context, Operation<BlockHitResult> original) {
		return SatisClip.refine(context.getFrom(), context.getTo(), original.call(level, context), SatisClip.Use.PROJECTILE);
	}
}
