package dev.satiscraftory.client.skate;

import com.mojang.blaze3d.vertex.PoseStack;
import dev.satiscraftory.SatisCraftory;
import dev.satiscraftory.skate.SkateItems;
import net.minecraft.client.Minecraft;
import net.minecraft.client.model.player.PlayerModel;
import net.minecraft.client.renderer.SubmitNodeCollector;
import net.minecraft.client.renderer.entity.RenderLayerParent;
import net.minecraft.client.renderer.entity.layers.RenderLayer;
import net.minecraft.client.renderer.entity.state.AvatarRenderState;
import net.minecraft.client.renderer.item.ItemModelResolver;
import net.minecraft.client.renderer.item.ItemStackRenderState;
import net.minecraft.client.renderer.texture.OverlayTexture;
import net.minecraft.core.component.DataComponents;
import net.minecraft.resources.Identifier;
import net.minecraft.util.Mth;
import net.minecraft.world.item.ItemDisplayContext;
import net.minecraft.world.item.ItemStack;
import org.joml.Matrix4f;
import org.joml.Quaternionf;

/**
 * The board under the skater (S3): the 3D skateboard item model ({@code satiscraftory:skateboard_3d}),
 * placed and turned where Skate 3's board is (SkatePose.board). Drawn as part of the player, so the
 * avatar capture takes it to Satisfactory with Steve.
 */
public final class SkateboardLayer extends RenderLayer<AvatarRenderState, PlayerModel> {
	private static final Identifier MODEL = Identifier.fromNamespaceAndPath(SatisCraftory.MOD_ID, "skateboard_3d");
	/** Turns the player's frame (facing +Z) into this layer's unflipped frame: half a turn about Y. */
	private static final Quaternionf HALF_TURN = new Quaternionf().rotationY(Mth.PI);

	private final ItemModelResolver items;
	private final ItemStackRenderState board = new ItemStackRenderState();
	private ItemStack stack;

	public SkateboardLayer(RenderLayerParent<AvatarRenderState, PlayerModel> parent, ItemModelResolver items) {
		super(parent);
		this.items = items;
	}

	@Override
	public void submit(PoseStack poseStack, SubmitNodeCollector collector, int light, AvatarRenderState state, float yRot, float xRot) {
		var player = Minecraft.getInstance().player;
		if (player == null || state.id != player.getId() || !SkatePose.ready()) {
			return;
		}
		SkatePose.Board b = SkatePose.board(state.ageInTicks - Mth.floor(state.ageInTicks));
		if (b == null) {
			return;
		}
		if (this.stack == null) {
			this.stack = new ItemStack(SkateItems.SKATEBOARD);
			this.stack.set(DataComponents.ITEM_MODEL, MODEL);
		}
		this.items.updateForLiving(this.board, this.stack, ItemDisplayContext.NONE, player);
		poseStack.pushPose();
		// Undo the model's flip and offset (and the player's 15/16 scale): back to the player's frame,
		// half-turned (x and z negated).
		poseStack.translate(0.0F, 1.501F, 0.0F);
		poseStack.scale(-1.0F, -1.0F, 1.0F);
		poseStack.scale(1.0F / 0.9375F, 1.0F / 0.9375F, 1.0F / 0.9375F);
		float k = b.scale();
		poseStack.translate(-b.position().x * k, b.position().y * k, -b.position().z * k);
		poseStack.mulPose(new Matrix4f().rotation(new Quaternionf(HALF_TURN).mul(b.rotation()).mul(new Quaternionf(HALF_TURN).conjugate())));
		poseStack.scale(k, k, k);
		this.board.submit(poseStack, collector, light, OverlayTexture.NO_OVERLAY, 0);
		poseStack.popPose();
	}
}
