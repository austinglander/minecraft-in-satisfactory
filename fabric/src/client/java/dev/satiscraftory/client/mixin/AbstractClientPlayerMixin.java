package dev.satiscraftory.client.mixin;

import dev.satiscraftory.client.SkinOverride;
import net.minecraft.client.Minecraft;
import net.minecraft.client.player.AbstractClientPlayer;
import net.minecraft.world.entity.player.PlayerSkin;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfoReturnable;

/** The local player wears the skin of the username in the config (SkinOverride): hand and body alike. */
@Mixin(AbstractClientPlayer.class)
public abstract class AbstractClientPlayerMixin {
	@Inject(method = "getSkin", at = @At("HEAD"), cancellable = true)
	private void satiscraftory$configuredSkin(CallbackInfoReturnable<PlayerSkin> cir) {
		PlayerSkin skin = SkinOverride.skin();
		if (skin != null && (Object) this == Minecraft.getInstance().player) {
			cir.setReturnValue(skin);
		}
	}
}
