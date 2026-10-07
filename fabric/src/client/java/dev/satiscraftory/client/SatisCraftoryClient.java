package dev.satiscraftory.client;

import dev.satiscraftory.link.SatisLink;
import net.fabricmc.api.ClientModInitializer;
import net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents;

public final class SatisCraftoryClient implements ClientModInitializer {
	@Override
	public void onInitializeClient() {
		SatisLink.announceRunning();
		ClientTickEvents.END_CLIENT_TICK.register(SatisClient::clientTick);
		ClientTickEvents.END_CLIENT_TICK.register(SkinOverride::tick);
		ClientTickEvents.START_CLIENT_TICK.register(minecraft -> {
			if (minecraft.player != null) {
				dev.satiscraftory.SprintBoost.update(minecraft.player);
			}
		});
		ClientTickEvents.START_CLIENT_TICK.register(Slide::beforeTick);
		ClientTickEvents.END_CLIENT_TICK.register(Slide::afterTick);
		// Players (client-side movement and the integrated server's re-check of it) use the smooth
		// triangle collider, never Satisfactory's voxels; otherwise the server sees the smooth position
		// dip into a voxel and teleports the player back every few ticks (as SkyCraft).
		dev.satiscraftory.world.SatisCollision.setSmoothCollider(e -> e instanceof net.minecraft.world.entity.player.Player && SatisClient.linked());
	}
}
