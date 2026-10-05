package dev.satiscraftory.client.mixin;

import com.mojang.blaze3d.platform.Window;
import dev.satiscraftory.client.SatisClient;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfoReturnable;

/** The MC window is hidden while linked; Satisfactory has the real focus, so pretend we do too (as SkyCraft). */
@Mixin(Window.class)
public abstract class WindowMixin {
	@Inject(method = "isFocused", at = @At("HEAD"), cancellable = true)
	private void satiscraftory$focused(CallbackInfoReturnable<Boolean> cir) {
		if (SatisClient.tookOver()) {
			// Focused while Satisfactory is connected; if it goes away, act unfocused so MC never
			// tries to grab the (hidden) mouse.
			cir.setReturnValue(SatisClient.linked());
		}
	}

	@Inject(method = "isIconified", at = @At("HEAD"), cancellable = true)
	private void satiscraftory$notIconified(CallbackInfoReturnable<Boolean> cir) {
		if (SatisClient.linked()) {
			cir.setReturnValue(false);
		}
	}
}
