package dev.satiscraftory;

import net.fabricmc.api.ModInitializer;
import net.fabricmc.fabric.api.entity.event.v1.ServerPlayerEvents;
import net.fabricmc.fabric.api.event.lifecycle.v1.ServerLifecycleEvents;
import net.fabricmc.fabric.api.event.lifecycle.v1.ServerTickEvents;
import net.fabricmc.fabric.api.networking.v1.ServerPlayConnectionEvents;
import net.minecraft.server.MinecraftServer;
import net.minecraft.server.level.ServerPlayer;
import net.minecraft.world.entity.ai.attributes.Attributes;
import net.minecraft.world.level.gamerules.GameRules;
import org.slf4j.Logger;
import org.slf4j.LoggerFactory;

public final class SatisCraftory implements ModInitializer {
	public static final String MOD_ID = "satiscraftory";
	public static final String WORLD_NAME = "SatisCraftory";
	public static final Logger LOG = LoggerFactory.getLogger(MOD_ID);

	@Override
	public void onInitialize() {
		SatisConfig.load();
		dev.satiscraftory.skate.SkateItems.register();
		ServerLifecycleEvents.SERVER_STARTED.register(SatisCraftory::configureServer);
		ServerPlayConnectionEvents.JOIN.register((handler, sender, server) -> applyPlayerTuning(handler.getPlayer()));
		ServerPlayerEvents.AFTER_RESPAWN.register((oldPlayer, newPlayer, alive) -> applyPlayerTuning(newPlayer));
		ServerTickEvents.START_SERVER_TICK.register(server -> server.getPlayerList().getPlayers().forEach(SprintBoost::update));
		ServerTickEvents.END_SERVER_TICK.register(SatisCraftory::holdNoon);
	}

	/**
	 * Satisfactory owns day, night and weather; Minecraft's world stays at a clear noon so its own light
	 * (on the hand and held item it draws) never darkens on its own, even after /time or /weather.
	 */
	private static void holdNoon(MinecraftServer server) {
		if (server.getTickCount() % 20 != 0) {
			return;
		}
		var level = server.overworld();
		var quiet = server.createCommandSourceStack().withSuppressedOutput();
		if (Math.floorMod(level.getDefaultClockTime(), 24000L) != 6000L) {
			server.getCommands().performPrefixedCommand(quiet, "time set noon");
		}
		if (level.isRaining() || level.isThundering()) {
			server.getCommands().performPrefixedCommand(quiet, "weather clear");
		}
	}

	/** Satisfactory's world is taller than Minecraft's: 2 m foundations need a higher jump (D11). */
	private static void applyPlayerTuning(ServerPlayer player) {
		var jump = player.getAttribute(Attributes.JUMP_STRENGTH);
		if (jump != null && jump.getBaseValue() != SatisConfig.jumpStrength) {
			jump.setBaseValue(SatisConfig.jumpStrength);
			LOG.info("SatisCraftory: jump strength set to {}", SatisConfig.jumpStrength);
		}
	}

	/** The mirror world is a void that only exists to host the player; Satisfactory drives time and spawning. */
	private static void configureServer(MinecraftServer server) {
		GameRules rules = server.getGameRules();
		rules.set(GameRules.ADVANCE_TIME, false, server);
		rules.set(GameRules.ADVANCE_WEATHER, false, server);
		rules.set(GameRules.SPAWN_MOBS, false, server);
		rules.set(GameRules.SPAWN_MONSTERS, false, server);
		rules.set(GameRules.SPAWN_PHANTOMS, false, server);
		rules.set(GameRules.SPAWN_PATROLS, false, server);
		rules.set(GameRules.SPAWN_WANDERING_TRADERS, false, server);
		rules.set(GameRules.PLAYER_MOVEMENT_CHECK, false, server);
		rules.set(GameRules.KEEP_INVENTORY, true, server);
		rules.set(GameRules.IMMEDIATE_RESPAWN, true, server);
		rules.set(GameRules.SHOW_ADVANCEMENT_MESSAGES, false, server);
		server.getCommands().performPrefixedCommand(server.createCommandSourceStack().withSuppressedOutput(), "time set noon");
		LOG.info("SatisCraftory: mirror world configured");
	}
}
