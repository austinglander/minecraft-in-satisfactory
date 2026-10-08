package dev.satiscraftory.mixin;

import dev.satiscraftory.skate.SkateState;
import dev.satiscraftory.world.SatisCollision;
import net.minecraft.server.level.ServerPlayer;
import net.minecraft.world.entity.Entity;
import net.minecraft.world.entity.MoverType;
import net.minecraft.world.phys.Vec3;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;

/**
 * The integrated server takes the player's moves as the client made them while linked to Satisfactory.
 * It normally re-runs each move packet with its own collision and warns "moved wrongly" (pulling the player
 * back near blocks) when the result differs. The client already moved with the same Satisfactory collision
 * (or Skate 3's simulation), so a second run could only disagree: skating every other packet, walking now and
 * then (owner logs 2026-10-07/08). Only packet moves (MoverType.PLAYER) are trusted; the server's own moves of
 * the player (gravity in its tick, which item pickup depends on) still collide.
 */
@Mixin(Entity.class)
public abstract class PlayerMoveTrustMixin {
	@Inject(method = "move", at = @At("HEAD"), cancellable = true)
	private void satiscraftory$trustClientMoves(MoverType type, Vec3 delta, CallbackInfo ci) {
		if (type == MoverType.PLAYER && (Object) this instanceof ServerPlayer player
			&& (SkateState.skating || SatisCollision.usesSmoothCollider(player))) {
			player.setPos(player.getX() + delta.x, player.getY() + delta.y, player.getZ() + delta.z);
			ci.cancel();
		}
	}
}
