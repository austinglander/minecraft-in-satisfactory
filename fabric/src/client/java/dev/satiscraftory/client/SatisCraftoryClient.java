package dev.satiscraftory.client;

import dev.satiscraftory.link.SatisLink;
import net.fabricmc.api.ClientModInitializer;
import net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents;

public final class SatisCraftoryClient implements ClientModInitializer {
	@Override
	public void onInitializeClient() {
		SatisLink.announceRunning();
		// Skate mode moves the player first: SatisClient.clientTick then publishes this tick's position to
		// Satisfactory (its smoothing saw no movement within a tick otherwise, and the world jittered).
		ClientTickEvents.END_CLIENT_TICK.register(dev.satiscraftory.client.skate.SkateMode::tick);
		ClientTickEvents.END_CLIENT_TICK.register(SatisClient::clientTick);
		ClientTickEvents.END_CLIENT_TICK.register(SkinOverride::tick);
		ClientTickEvents.START_CLIENT_TICK.register(minecraft -> {
			if (minecraft.player != null) {
				dev.satiscraftory.SprintBoost.update(minecraft.player);
			}
		});
		dev.satiscraftory.client.skate.SkateMode.init();
		ClientTickEvents.START_CLIENT_TICK.register(minecraft -> dev.satiscraftory.client.skate.SkateMode.preloadIfRequested());
		ClientTickEvents.START_CLIENT_TICK.register(minecraft -> {
			// F steps off the board while skating; it mustn't also swap the off-hand item.
			if (dev.satiscraftory.client.skate.SkateMode.active()) {
				while (minecraft.options.keySwapOffhand.consumeClick()) {
				}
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
