package dev.satiscraftory.client.mixin;

import com.llamalad7.mixinextras.injector.wrapoperation.Operation;
import com.llamalad7.mixinextras.injector.wrapoperation.WrapOperation;
import dev.satiscraftory.world.SatisClip;
import net.minecraft.client.Camera;
import net.minecraft.world.level.ClipContext;
import net.minecraft.world.level.Level;
import net.minecraft.world.phys.BlockHitResult;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;

/**
 * The third-person camera (F5) pulls in against Satisfactory's walls, terrain and buildings as well
 * as Minecraft blocks, the way Minecraft's own camera does against blocks (as SkyCraft).
 */
@Mixin(Camera.class)
public abstract class CameraZoomMixin {
	@WrapOperation(
		method = "getMaxZoom",
		at = @At(value = "INVOKE", target = "Lnet/minecraft/world/level/Level;clip(Lnet/minecraft/world/level/ClipContext;)Lnet/minecraft/world/phys/BlockHitResult;")
	)
	private BlockHitResult satiscraftory$zoomAgainstSatisfactory(Level level, ClipContext context, Operation<BlockHitResult> original) {
		return SatisClip.refine(context.getFrom(), context.getTo(), original.call(level, context), SatisClip.Use.PROJECTILE);
	}
}
