package dev.satiscraftory.client;

import com.mojang.authlib.GameProfile;
import dev.satiscraftory.SatisConfig;
import dev.satiscraftory.SatisCraftory;
import java.util.Optional;
import java.util.concurrent.CompletableFuture;
import net.minecraft.client.Minecraft;
import net.minecraft.world.entity.player.PlayerSkin;
import org.jspecify.annotations.Nullable;

/**
 * The skin of the Minecraft username in config/satiscraftory.properties ({@code skin=}), for the local
 * player (the dev client plays as an offline account with a default skin). Looked up with Minecraft's
 * own profile resolver and skin manager (Mojang's skin service, cached like any skin); the config is
 * re-checked every two seconds, so a new name applies without a restart.
 */
public final class SkinOverride {
	private static volatile @Nullable PlayerSkin skin;
	private static String resolvedName = null;
	private static int ticks;

	private SkinOverride() {
	}

	/** The configured skin for the local player, or null (Minecraft's own). */
	public static @Nullable PlayerSkin skin() {
		return skin;
	}

	/** Every client tick. */
	public static void tick(Minecraft minecraft) {
		if (ticks++ % 40 != 0) {
			return;
		}
		SatisConfig.reloadIfChanged();
		String name = SatisConfig.skin;
		if (name.equals(resolvedName)) {
			return;
		}
		resolvedName = name;
		if (name.isEmpty()) {
			skin = null;
			SatisCraftory.LOG.info("SatisCraftory: skin: Minecraft's default");
			return;
		}
		CompletableFuture.supplyAsync(() -> minecraft.services().profileResolver().fetchByName(name))
			.thenCompose(profile -> profile.isPresent() ? minecraft.getSkinManager().get(profile.get()) : CompletableFuture.completedFuture(Optional.<PlayerSkin>empty()))
			.whenComplete((result, error) -> {
				if (!name.equals(resolvedName)) {
					return; // the setting changed again meanwhile
				}
				if (error != null || result == null || result.isEmpty()) {
					SatisCraftory.LOG.warn("SatisCraftory: couldn't get the skin of '{}'{}", name, error != null ? ": " + error.getMessage() : " (no such player?)");
					return;
				}
				skin = result.get();
				SatisCraftory.LOG.info("SatisCraftory: skin of '{}' ({})", name, skin.body().texturePath());
			});
	}
}
