package dev.satiscraftory.mixin;

import dev.satiscraftory.skate.SkateState;
import net.minecraft.server.level.ServerPlayer;
import net.minecraft.world.entity.Entity;
import net.minecraft.world.entity.MoverType;
import net.minecraft.world.phys.Vec3;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;

/**
 * While skating, the server takes the player's moves as they come. It normally re-runs each move from
 * the client with its own collision and warns "moved wrongly" when the result differs; but a skater's
 * moves come from Skate 3's simulation (ollies, ramps, riding at deck height), which that collision
 * can't reproduce, so every other packet disagreed (owner's log: 401 warnings in a few minutes).
 */
@Mixin(Entity.class)
public abstract class SkateMoveMixin {
	@Inject(method = "move", at = @At("HEAD"), cancellable = true)
	private void satiscraftory$trustSkater(MoverType type, Vec3 delta, CallbackInfo ci) {
		if (type == MoverType.PLAYER && SkateState.skating && (Object) this instanceof ServerPlayer player) {
			player.setPos(player.getX() + delta.x, player.getY() + delta.y, player.getZ() + delta.z);
			ci.cancel();
		}
	}
}
