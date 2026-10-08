package dev.satiscraftory.client.mixin;

import com.mojang.renderpearl.backend.opengl.GlSurface;
import dev.satiscraftory.client.SatisClient;
import org.lwjgl.opengl.GL11;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;

/**
 * No buffer swap for the hidden window. Profiling a real session (2026-10-07) found Minecraft's render
 * thread 75% blocked in SDL_GL_SwapWindow, presenting frames to a window nobody sees (vsync, and Windows
 * throttling hidden windows): ~33 fps, which is how often Satisfactory got new overlay and Steve frames.
 * The frame's work still goes to the GPU (glFlush), so the overlay readback and its fences proceed;
 * frames are paced by Satisfactory's instead (SatisClient.paceFrame).
 */
@Mixin(GlSurface.class)
public abstract class GlSurfacePresentMixin {
	/** For A/B comparisons: SATISCRAFTORY_PRESENT=1 swaps as before. */
	private static final boolean PRESENT_ANYWAY = System.getenv("SATISCRAFTORY_PRESENT") != null;

	@Inject(method = "present", at = @At("HEAD"), cancellable = true)
	private void satiscraftory$noSwapWhileHidden(CallbackInfo ci) {
		if (SatisClient.linked() && SatisClient.windowHidden() && !PRESENT_ANYWAY) {
			GL11.glFlush();
			ci.cancel();
		}
	}
}
