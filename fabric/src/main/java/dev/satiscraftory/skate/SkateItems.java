package dev.satiscraftory.skate;

import dev.satiscraftory.SatisCraftory;
import net.fabricmc.fabric.api.creativetab.v1.CreativeModeTabEvents;
import net.minecraft.core.Registry;
import net.minecraft.core.registries.BuiltInRegistries;
import net.minecraft.core.registries.Registries;
import net.minecraft.resources.Identifier;
import net.minecraft.resources.ResourceKey;
import net.minecraft.world.item.CreativeModeTab;
import net.minecraft.world.item.Item;

/** SatisCraftory's items: the skateboard (in Tools & Utilities). */
public final class SkateItems {
	public static final ResourceKey<Item> SKATEBOARD_KEY =
		ResourceKey.create(Registries.ITEM, Identifier.fromNamespaceAndPath(SatisCraftory.MOD_ID, "skateboard"));
	public static final Item SKATEBOARD =
		Registry.register(BuiltInRegistries.ITEM, SKATEBOARD_KEY, new SkateboardItem(new Item.Properties().setId(SKATEBOARD_KEY).stacksTo(1)));

	private static final ResourceKey<CreativeModeTab> TOOLS_AND_UTILITIES =
		ResourceKey.create(Registries.CREATIVE_MODE_TAB, Identifier.withDefaultNamespace("tools_and_utilities"));

	private SkateItems() {
	}

	public static void register() {
		CreativeModeTabEvents.modifyOutputEvent(TOOLS_AND_UTILITIES).register(output -> output.accept(SKATEBOARD));
	}
}
