package dev.satiscraftory.client.mixin;

import dev.satiscraftory.client.skate.SkatePose;
import net.minecraft.client.Minecraft;
import net.minecraft.client.model.player.PlayerModel;
import net.minecraft.client.renderer.entity.state.AvatarRenderState;
import net.minecraft.util.Mth;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;

/** While skating, the local player's model takes the skater's pose (SkatePose). */
@Mixin(PlayerModel.class)
public abstract class PlayerModelSkateMixin {
	@Inject(method = "setupAnim(Lnet/minecraft/client/renderer/entity/state/AvatarRenderState;)V", at = @At("TAIL"))
	private void satiscraftory$skaterPose(AvatarRenderState state, CallbackInfo ci) {
		var player = Minecraft.getInstance().player;
		if (player != null && state.id == player.getId() && SkatePose.ready()) {
			SkatePose.apply((PlayerModel) (Object) this, state.ageInTicks - Mth.floor(state.ageInTicks));
		}
	}
}
