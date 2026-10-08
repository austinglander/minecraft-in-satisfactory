package dev.satiscraftory.skate;

import net.minecraft.world.InteractionHand;
import net.minecraft.world.InteractionResult;
import net.minecraft.world.entity.player.Player;
import net.minecraft.world.item.Item;
import net.minecraft.world.level.Level;

/** The skateboard: use it to step on and skate (Skate 3 mode, DESIGN.md §16). F steps off. */
public final class SkateboardItem extends Item {
	public SkateboardItem(Properties properties) {
		super(properties);
	}

	@Override
	public InteractionResult use(Level level, Player player, InteractionHand hand) {
		if (level.isClientSide()) {
			SkateState.clientUse.run();
		}
		return InteractionResult.SUCCESS;
	}
}
