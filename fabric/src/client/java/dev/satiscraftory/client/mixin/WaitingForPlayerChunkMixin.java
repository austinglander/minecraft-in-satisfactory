package dev.satiscraftory.client.mixin;

import dev.satiscraftory.client.SatisClient;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfoReturnable;

/**
 * The "Loading terrain" screen waits for the player's chunk section to be compiled for rendering.
 * We never render Minecraft's level while linked, so don't wait for it (as SkyCraft).
 */
@Mixin(targets = "net.minecraft.client.multiplayer.LevelLoadTracker$WaitingForPlayerChunk")
public abstract class WaitingForPlayerChunkMixin {
	@Inject(method = "isReady", at = @At("HEAD"), cancellable = true)
	private void satiscraftory$ready(CallbackInfoReturnable<Boolean> cir) {
		if (SatisClient.linked()) {
			cir.setReturnValue(true);
		}
	}
}
