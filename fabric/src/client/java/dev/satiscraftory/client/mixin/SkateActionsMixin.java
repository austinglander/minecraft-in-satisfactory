package dev.satiscraftory.client.mixin;

import dev.satiscraftory.client.skate.SkateMode;
import net.minecraft.client.Minecraft;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfoReturnable;

/** While skating the mouse buttons are grabs (SkateMode): no attacking, mining or using items. */
@Mixin(Minecraft.class)
public abstract class SkateActionsMixin {
	@Inject(method = "startAttack", at = @At("HEAD"), cancellable = true)
	private void satiscraftory$noAttack(CallbackInfoReturnable<Boolean> cir) {
		if (SkateMode.active()) {
			cir.setReturnValue(false);
		}
	}

	@Inject(method = "continueAttack", at = @At("HEAD"), cancellable = true)
	private void satiscraftory$noMining(boolean down, CallbackInfo ci) {
		if (SkateMode.active()) {
			ci.cancel();
		}
	}

	@Inject(method = "startUseItem", at = @At("HEAD"), cancellable = true)
	private void satiscraftory$noUse(CallbackInfo ci) {
		if (SkateMode.active()) {
			ci.cancel();
		}
	}
}
