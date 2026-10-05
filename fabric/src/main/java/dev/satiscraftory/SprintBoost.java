package dev.satiscraftory;

import net.minecraft.resources.Identifier;
import net.minecraft.world.entity.ai.attributes.AttributeModifier;
import net.minecraft.world.entity.ai.attributes.Attributes;
import net.minecraft.world.entity.player.Player;

/**
 * Satisfactory's sprint is much faster than its walk; Minecraft's is only +30%. While a player
 * sprints, a second movement-speed modifier adds SatisConfig.sprintBoost on top (D12). Kept in step on
 * both the client (which moves the local player) and the integrated server, the same way vanilla's
 * own sprint modifier is.
 */
public final class SprintBoost {
	private static final Identifier ID = Identifier.fromNamespaceAndPath(SatisCraftory.MOD_ID, "sprint_boost");

	private SprintBoost() {
	}

	public static void update(Player player) {
		var speed = player.getAttribute(Attributes.MOVEMENT_SPEED);
		if (speed == null) {
			return;
		}
		boolean want = player.isSprinting() && SatisConfig.sprintBoost > 0.0;
		boolean has = speed.hasModifier(ID);
		if (want && !has) {
			speed.addTransientModifier(new AttributeModifier(ID, SatisConfig.sprintBoost, AttributeModifier.Operation.ADD_MULTIPLIED_TOTAL));
		} else if (!want && has) {
			speed.removeModifier(ID);
		}
	}
}
