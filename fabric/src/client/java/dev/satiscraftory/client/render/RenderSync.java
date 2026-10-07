package dev.satiscraftory.client.render;

import dev.satiscraftory.SatisCraftory;
import dev.satiscraftory.link.Proto;
import dev.satiscraftory.link.SatisLink;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import net.minecraft.client.Minecraft;
import net.minecraft.client.multiplayer.ClientLevel;

/**
 * Keeps Satisfactory's copy of Minecraft's render resources current and ships this frame's geometry
 * (SkyCraft's WorldExporter, split up): after a (re)link, a new level or a
 * resource reload it sends everything again (clear, combined atlas); animated sprites follow Minecraft's
 * game time; then changed block sections, the block outline and the player model. Render thread only, after Minecraft has rendered its frame.
 */
public final class RenderSync {
	private static SatisAtlas atlas;
	private static int sentGeneration = -1;
	private static ClientLevel sentLevel;

	private RenderSync() {
	}

	public static void frame(Minecraft minecraft, float partialTick) {
		ClientLevel level = minecraft.level;
		if (level == null || minecraft.player == null || !SatisLink.active()) {
			return;
		}
		if (sentGeneration != SatisLink.generation() || sentLevel != level || atlas == null || atlas.stale(minecraft)) {
			if (!resendEverything(minecraft, level)) {
				return;
			}
		}
		// Animated textures (water, lava, fire, ...): the frame for this game tick.
		atlas.animate(level.getGameTime(), region -> {
			ByteBuffer header = ByteBuffer.allocate(16).order(ByteOrder.LITTLE_ENDIAN).putInt(region.x()).putInt(region.y()).putInt(region.w()).putInt(region.h()).flip();
			return SatisLink.tryWriteRender(Proto.REN_ATLAS_REGION, header, region.pixels());
		});
		SectionExporter.frame(minecraft, level);
		AvatarExporter.frame(minecraft, atlas, partialTick);
	}

	private static boolean resendEverything(Minecraft minecraft, ClientLevel level) {
		atlas = SatisAtlas.build(minecraft);
		AvatarExporter.reset();
		SectionExporter.resendAll(minecraft, level, atlas);
		SatisLink.writeRender(Proto.REN_CLEAR_ALL, ByteBuffer.allocate(0), null);
		ByteBuffer header = ByteBuffer.allocate(8).order(ByteOrder.LITTLE_ENDIAN).putInt(atlas.width).putInt(atlas.height).flip();
		boolean ok = SatisLink.writeRender(Proto.REN_ATLAS, header, atlas.pixels.duplicate().clear());
		if (!ok) {
			SatisCraftory.LOG.warn("SatisCraftory: couldn't send the {}x{} atlas yet (render ring full); trying again", atlas.width, atlas.height);
			atlas = null;
			return false;
		}
		sentGeneration = SatisLink.generation();
		sentLevel = level;
		SatisCraftory.LOG.info("SatisCraftory: sent the {}x{} block+item atlas ({} animated sprites)", atlas.width, atlas.height, atlas.animatedSprites());
		return true;
	}
}
