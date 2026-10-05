package dev.satiscraftory.client;

import dev.satiscraftory.SatisCraftory;
import net.minecraft.client.Minecraft;
import net.minecraft.client.gui.screens.TitleScreen;
import net.minecraft.core.registries.Registries;
import net.minecraft.resources.Identifier;
import net.minecraft.resources.ResourceKey;
import net.minecraft.world.Difficulty;
import net.minecraft.world.level.GameType;
import net.minecraft.world.level.LevelSettings;
import net.minecraft.world.level.WorldDataConfiguration;
import net.minecraft.world.level.levelgen.WorldOptions;
import net.minecraft.world.level.levelgen.presets.WorldPreset;

/** Opens (or creates) the void "mirror" world automatically once Satisfactory is connected (as SkyCraft). */
public final class MirrorWorld {
	private static final ResourceKey<WorldPreset> PRESET =
		ResourceKey.create(Registries.WORLD_PRESET, Identifier.fromNamespaceAndPath(SatisCraftory.MOD_ID, "mirror"));
	private static boolean attempted;
	private static long lastLog;

	private MirrorWorld() {
	}

	public static void openWhenReady(Minecraft minecraft) {
		if (attempted && minecraft.level == null && minecraft.gui.screen() != null && System.currentTimeMillis() - lastLog > 5000) {
			lastLog = System.currentTimeMillis();
			SatisCraftory.LOG.info("SatisCraftory: still not in the mirror world; current screen {}", minecraft.gui.screen().getClass().getName());
		}
		if (attempted || minecraft.level != null || minecraft.gui.overlay() != null) {
			return;
		}
		// Wait for the menu to settle on the title screen; skip any first-launch prompts in front of it.
		if (!(minecraft.gui.screen() instanceof TitleScreen title)) {
			if (minecraft.gui.screen() != null && System.currentTimeMillis() - lastLog > 5000) {
				lastLog = System.currentTimeMillis();
				SatisCraftory.LOG.info("SatisCraftory: waiting on screen {} before opening the mirror world", minecraft.gui.screen().getClass().getName());
			}
			if (minecraft.gui.screen() == null || minecraft.gui.screen().getClass().getName().contains("Onboarding")) {
				minecraft.gui.setScreen(new TitleScreen());
			}
			return;
		}
		attempted = true;
		if (minecraft.getLevelSource().levelExists(SatisCraftory.WORLD_NAME)) {
			SatisCraftory.LOG.info("SatisCraftory: opening mirror world");
			minecraft.createWorldOpenFlows().openWorld(SatisCraftory.WORLD_NAME, () -> minecraft.gui.setScreen(title));
			return;
		}
		SatisCraftory.LOG.info("SatisCraftory: creating mirror world");
		// Creative first (DESIGN.md D6): there's no survival block source yet.
		LevelSettings settings = new LevelSettings(
			SatisCraftory.WORLD_NAME,
			GameType.CREATIVE,
			new LevelSettings.DifficultySettings(Difficulty.NORMAL, false, false),
			true,
			WorldDataConfiguration.DEFAULT
		);
		minecraft.createWorldOpenFlows().createFreshLevel(
			SatisCraftory.WORLD_NAME,
			settings,
			new WorldOptions(0L, false, false),
			registries -> registries.lookupOrThrow(Registries.WORLD_PRESET).getOrThrow(PRESET).value().createWorldDimensions(),
			title
		);
	}
}
