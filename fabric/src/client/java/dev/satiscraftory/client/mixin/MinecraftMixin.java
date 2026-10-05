package dev.satiscraftory.client.mixin;

import dev.satiscraftory.client.SatisClient;
import net.minecraft.client.Minecraft;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;

@Mixin(Minecraft.class)
public abstract class MinecraftMixin {
	@Inject(method = "runTick", at = @At("HEAD"))
	private void satiscraftory$beginFrame(boolean advanceGameTime, CallbackInfo ci) {
		SatisClient.beginFrame();
	}

	@Inject(
		method = "renderFrame",
		at = @At(value = "INVOKE", target = "Lnet/minecraft/client/renderer/GameRenderer;render()V", shift = At.Shift.AFTER)
	)
	private void satiscraftory$afterRender(boolean advanceGameTime, CallbackInfo ci) {
		SatisClient.afterRender();
	}

	@Inject(method = "renderFrame", at = @At("TAIL"))
	private void satiscraftory$pace(boolean advanceGameTime, CallbackInfo ci) {
		SatisClient.paceFrame();
	}
}
