package dev.satiscraftory.client.mixin;

import dev.satiscraftory.client.skate.SkateboardLayer;
import net.minecraft.client.renderer.entity.EntityRendererProvider;
import net.minecraft.client.renderer.entity.player.AvatarRenderer;
import net.minecraft.client.renderer.entity.state.AvatarRenderState;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;

/**
 * Players get the skateboard layer (drawn only for the local player while skating), and a skating
 * player holds nothing in their hands (the skateboard item would otherwise show in the right hand).
 */
@Mixin(AvatarRenderer.class)
public abstract class AvatarRendererSkateMixin {
	@Inject(method = "<init>", at = @At("TAIL"))
	@SuppressWarnings("unchecked")
	private void satiscraftory$addSkateboard(EntityRendererProvider.Context context, boolean slim, CallbackInfo ci) {
		var self = (AvatarRenderer<?>) (Object) this;
		((LivingEntityRendererAccessor) self).satiscraftory$addLayer(new SkateboardLayer(self, context.getItemModelResolver()));
	}

	@Inject(method = "extractRenderState(Lnet/minecraft/world/entity/Avatar;Lnet/minecraft/client/renderer/entity/state/AvatarRenderState;F)V", at = @At("TAIL"))
	private void satiscraftory$emptyHandsSkating(net.minecraft.world.entity.Avatar avatar, AvatarRenderState state, float partialTick, CallbackInfo ci) {
		var player = net.minecraft.client.Minecraft.getInstance().player;
		if (player != null && avatar == player && dev.satiscraftory.client.skate.SkateMode.active()) {
			state.rightHandItemState.clear();
			state.leftHandItemState.clear();
			state.showCape = false; // it flaps with speed, and skating is fast
			// Worn equipment (armor, elytra) is drawn with its own models in the standing pose, not the
			// skater's, so it would float beside Steve: left off while skating for now.
			state.headEquipment = net.minecraft.world.item.ItemStack.EMPTY;
			state.chestEquipment = net.minecraft.world.item.ItemStack.EMPTY;
			state.legsEquipment = net.minecraft.world.item.ItemStack.EMPTY;
			state.feetEquipment = net.minecraft.world.item.ItemStack.EMPTY;
			state.parrotOnLeftShoulder = null;
			state.parrotOnRightShoulder = null;
		}
	}
}
