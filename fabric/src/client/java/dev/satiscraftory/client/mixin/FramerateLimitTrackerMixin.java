package dev.satiscraftory.client.mixin;

import com.mojang.blaze3d.platform.FramerateLimitTracker;
import dev.satiscraftory.client.SatisClient;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfoReturnable;

/** SatisClient.paceFrame() locks us to Satisfactory's frame rate; don't let MC throttle on its own (as SkyCraft). */
@Mixin(FramerateLimitTracker.class)
public abstract class FramerateLimitTrackerMixin {
	@Inject(method = "getFramerateLimit", at = @At("HEAD"), cancellable = true)
	private void satiscraftory$unlimited(CallbackInfoReturnable<Integer> cir) {
		if (SatisClient.linked()) {
			cir.setReturnValue(260);
		}
	}
}
