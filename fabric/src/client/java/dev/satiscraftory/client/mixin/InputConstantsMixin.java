package dev.satiscraftory.client.mixin;

import com.mojang.blaze3d.platform.InputConstants;
import com.mojang.blaze3d.platform.Window;
import dev.satiscraftory.client.InputBridge;
import dev.satiscraftory.client.SatisClient;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfoReturnable;

/** Keyboard state and mouse capture come from Satisfactory while linked, not from SDL (as SkyCraft). */
@Mixin(InputConstants.class)
public abstract class InputConstantsMixin {
	@Inject(method = "isKeyDown", at = @At("HEAD"), cancellable = true)
	private static void satiscraftory$isKeyDown(int key, CallbackInfoReturnable<Boolean> cir) {
		if (SatisClient.tookOver()) {
			cir.setReturnValue(InputBridge.isKeyDown(key));
		}
	}

	@Inject(method = "grabMouse", at = @At("HEAD"), cancellable = true)
	private static void satiscraftory$grabMouse(Window window, double xpos, double ypos, CallbackInfo ci) {
		if (SatisClient.tookOver()) {
			ci.cancel();
		}
	}

	@Inject(method = "releaseMouse", at = @At("HEAD"), cancellable = true)
	private static void satiscraftory$releaseMouse(Window window, double xpos, double ypos, CallbackInfo ci) {
		if (SatisClient.tookOver()) {
			ci.cancel();
		}
	}
}
