package dev.satiscraftory.client.mixin;

import dev.satiscraftory.client.render.SectionExporter;
import net.minecraft.client.renderer.extract.LevelExtractor;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;

/** Every block change (and chunk load) marks its 16^3 section for re-meshing into Satisfactory (as SkyCraft). */
@Mixin(LevelExtractor.class)
public abstract class LevelExtractorMixin {
	@Inject(method = "setSectionDirty(IIIZ)V", at = @At("HEAD"))
	private void satiscraftory$sectionDirty(int sectionX, int sectionY, int sectionZ, boolean playerChanged, CallbackInfo ci) {
		if (playerChanged) {
			SectionExporter.markDirtyNow(sectionX, sectionY, sectionZ);
		} else {
			SectionExporter.markDirty(sectionX, sectionY, sectionZ);
		}
	}
}
