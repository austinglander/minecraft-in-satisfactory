package dev.satiscraftory.client.mixin;

import dev.satiscraftory.client.SatisClient;
import net.minecraft.client.gui.screens.Screen;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfoReturnable;

/**
 * Satisfactory keeps running while a Minecraft screen (pause menu, options, inventory) is open, so
 * the Minecraft world must too (as SkyCraft).
 */
@Mixin(Screen.class)
public abstract class ScreenMixin {
	@Inject(method = "isPauseScreen", at = @At("HEAD"), cancellable = true)
	private void satiscraftory$neverPauseWhileLinked(CallbackInfoReturnable<Boolean> cir) {
		if (SatisClient.linked()) {
			cir.setReturnValue(false);
		}
	}
}
