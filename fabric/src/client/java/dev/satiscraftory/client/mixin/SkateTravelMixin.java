package dev.satiscraftory.client.mixin;

import dev.satiscraftory.client.skate.SkateMode;
import net.minecraft.client.player.LocalPlayer;
import net.minecraft.world.entity.LivingEntity;
import net.minecraft.world.phys.Vec3;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;

/** While skating, Skate 3's simulation moves the local player (SkateMode); Minecraft's own movement is off. */
@Mixin(LivingEntity.class)
public abstract class SkateTravelMixin {
	@Inject(method = "travel", at = @At("HEAD"), cancellable = true)
	private void satiscraftory$skaterMoves(Vec3 input, CallbackInfo ci) {
		if (SkateMode.active() && (Object) this instanceof LocalPlayer) {
			ci.cancel();
		}
	}
}
