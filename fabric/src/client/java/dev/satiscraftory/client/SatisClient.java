package dev.satiscraftory.client;

import dev.satiscraftory.SatisCraftory;
import dev.satiscraftory.link.Proto;
import dev.satiscraftory.link.SatisLink;
import dev.satiscraftory.world.SatisCollision;
import net.minecraft.client.Camera;
import net.minecraft.client.Minecraft;
import net.minecraft.client.player.LocalPlayer;
import net.minecraft.server.level.ServerPlayer;
import net.minecraft.world.phys.Vec3;
import org.lwjgl.sdl.SDLVideo;

/**
 * Per-frame glue between the Minecraft client and Satisfactory (ported from SkyCraft's SkyClient).
 * Everything here runs on the render thread, called from MinecraftMixin.
 *
 * Minecraft runs hidden: Satisfactory forwards its keyboard and mouse (InputBridge) and the look
 * angles; Minecraft reports its player every frame and tick, and goes where the pioneer is when
 * Satisfactory asks. -Dsatiscraftory.showWindow=true keeps the window visible (debugging).
 */
public final class SatisClient {
	private static final boolean SHOW_WINDOW = Boolean.getBoolean("satiscraftory.showWindow");
	private static final boolean QUIT_WITH_HOST = Boolean.parseBoolean(System.getProperty("satiscraftory.quitWithHost", "true"));

	private static final SatisLink.HostState host = new SatisLink.HostState();
	private static final SatisLink.McState mc = new SatisLink.McState();
	private static volatile boolean linked;
	private static boolean tookOver;
	private static boolean windowHidden;

	// Teleport state: Satisfactory decides where the player is after loads and respawns.
	private static int lastTeleportSeq = -1;
	private static int teleportAck;
	private static boolean teleportPending;
	private static LocalPlayer lastPlayer;
	private static Vec3 holdPos;
	private static long holdSince;
	private static long qpcFreq;
	private static LocalPlayer eyePlayer;
	private static float eyeSmoothed;
	private static long frameCounter;
	private static long hostGoneSince;
	private static long nextHostCheck;
	private static int appliedViewportW, appliedViewportH;
	private static int lastPacedSeq;
	private static boolean hostStalled;
	// Where the player waits while Satisfactory is in plain Pioneer mode (or gone).
	private static Vec3 parkedPos;
	private static int renderErrors;

	private SatisClient() {
	}

	public static boolean linked() {
		return linked;
	}

	/** Minecraft's own window is hidden (Satisfactory shows everything). */
	public static boolean windowHidden() {
		return windowHidden;
	}

	/** Satisfactory is in game and in Minecraft mode: this player is the one being played. */
	public static boolean driving() {
		return linked && host.inGame() && host.mcMode();
	}

	/** True once Satisfactory has connected in this session. */
	public static boolean tookOver() {
		return tookOver;
	}

	public static SatisLink.HostState host() {
		return host;
	}

	/** Start of Minecraft.runTick: pull state from Satisfactory before anything else runs. */
	public static void beginFrame() {
		SatisLink.poll();
		quitWithHost(Minecraft.getInstance());
		boolean nowLinked = SatisLink.active();
		if (nowLinked) {
			SatisLink.readHostState(host); // on a torn read we simply keep last frame's state
		}
		if (nowLinked != linked) {
			linked = nowLinked;
			SatisCraftory.LOG.info("SatisCraftory: Satisfactory link {}", linked ? "up" : "down");
			if (linked) {
				tookOver = true;
				SatisCollision.startConsumer();
				applyLinkedOptions();
			} else {
				InputBridge.releaseAll();
			}
		}
		if (!linked) {
			return;
		}

		Minecraft minecraft = Minecraft.getInstance();
		hideWindowOnce(minecraft);
		applyViewportSize(minecraft);
		MirrorWorld.openWhenReady(minecraft);
		InputBridge.drain(minecraft);

		LocalPlayer player = minecraft.player;
		if (player == null) {
			lastPlayer = null;
			return;
		}
		// A new player object means we just joined or respawned: put it where the pioneer is.
		if (player != lastPlayer) {
			lastPlayer = player;
			teleportPending = true;
		}
		if (host.teleportSeq != lastTeleportSeq) {
			lastTeleportSeq = host.teleportSeq;
			teleportPending = true;
		}
		if (teleportPending && host.inGame() && !host.loading()) {
			requestTeleport(minecraft, host.x, host.y, host.z, host.yaw, host.pitch);
			teleportAck = host.teleportSeq;
			teleportPending = false;
			holdPos = new Vec3(host.x, host.y, host.z);
		}

		// Look direction is driven by Satisfactory (zero-latency camera); MC uses it for everything else.
		if (dev.satiscraftory.client.skate.SkateMode.active()) {
			// Skating: the skater sets the facing; the look angles carry the mouse (Flick-It tricks).
			dev.satiscraftory.client.skate.SkateMode.hostLook(host.yaw, host.pitch);
		} else if (host.mcMode() && minecraft.gui.screen() == null) {
			player.setYRot(host.yaw);
			player.setXRot(host.pitch);
			player.yRotO = host.yaw;
			player.xRotO = host.pitch;
		}
	}

	/**
	 * Satisfactory is in plain Pioneer mode (or has gone quiet): the pioneer moves on its own, and
	 * Satisfactory's collision follows it, so keep this player exactly where it is instead of letting
	 * it fall. Satisfactory puts it where the pioneer is again when Minecraft mode comes back.
	 */
	private static void parkWhileNotDriving(Minecraft minecraft) {
		LocalPlayer player = minecraft.player;
		boolean driving = driving();
		if (driving || !tookOver || player == null || holdPos != null) {
			parkedPos = null;
			return;
		}
		if (parkedPos == null) {
			parkedPos = player.position();
		}
		player.setDeltaMovement(Vec3.ZERO);
		player.setPos(parkedPos.x, parkedPos.y, parkedPos.z);
		player.xo = parkedPos.x;
		player.yo = parkedPos.y;
		player.zo = parkedPos.z;
		player.resetFallDistance();
	}

	/** Freeze the player until Satisfactory's collision around them has arrived (as SkyCraft). */
	private static void holdUntilReady(Minecraft minecraft) {
		LocalPlayer player = minecraft.player;
		if (!linked || player == null) {
			return;
		}
		if (!host.inGame() || host.loading()) {
			// Satisfactory is on its main menu or a loading screen: park the player where they are.
			if (holdPos == null) {
				holdPos = player.position();
			}
			teleportPending = true;
		}
		if (holdPos == null) {
			holdSince = 0;
			return;
		}
		if (holdSince == 0) {
			holdSince = System.currentTimeMillis();
		}
		int bx = (int) Math.floor(holdPos.x), by = (int) Math.floor(holdPos.y), bz = (int) Math.floor(holdPos.z);
		boolean known = SatisCollision.isKnown(bx, by - 1, bz) && SatisCollision.isKnown(bx, by, bz)
			&& SatisCollision.isKnown(bx, by - SatisCollision.REGION_SIZE, bz);
		// Release once there is actual ground below (or after a timeout, e.g. when mid-air on purpose).
		boolean ready = known && (SatisCollision.hasSolidBelow(bx, by, bz, 12) || System.currentTimeMillis() - holdSince > 6000);
		if (ready && host.inGame() && !host.loading()) {
			// The pioneer's feet can sit a fraction of a voxel inside the ground. Minecraft's collision
			// never pushes you out of a shape, so you'd drop through: lift out first.
			double ground = dev.satiscraftory.world.SatisCollider.groundAt(holdPos.x, holdPos.y, holdPos.z, 2.5);
			if (!Double.isNaN(ground) && ground > holdPos.y) {
				player.setPos(holdPos.x, ground, holdPos.z);
				player.yo = ground;
				SatisCraftory.LOG.info("SatisCraftory: lifted player {} blocks out of the ground", String.format("%.3f", ground - holdPos.y));
			}
			SatisCraftory.LOG.info("SatisCraftory: Satisfactory's ground is here ({} regions, {} triangles); releasing the player",
				SatisCollision.regionCount(), SatisCollision.triangleCount());
			holdPos = null;
			return;
		}
		player.setDeltaMovement(Vec3.ZERO);
		player.setPos(holdPos.x, holdPos.y, holdPos.z);
		player.xo = holdPos.x;
		player.yo = holdPos.y;
		player.zo = holdPos.z;
		player.resetFallDistance();
	}

	// Minecraft goes when the Satisfactory it was linked to has closed for good (saved and shut down
	// the normal way). -Dsatiscraftory.quitWithHost=false keeps it running (development).
	private static void quitWithHost(Minecraft minecraft) {
		int pid = SatisLink.hostPid();
		long now = System.currentTimeMillis();
		if (!QUIT_WITH_HOST || pid == 0 || now < nextHostCheck) {
			return;
		}
		nextHostCheck = now + 1000;
		if (ProcessHandle.of(pid).map(ProcessHandle::isAlive).orElse(false)) {
			hostGoneSince = 0;
			return;
		}
		if (hostGoneSince == 0) {
			hostGoneSince = now;
		} else if (now - hostGoneSince > 5000) {
			SatisCraftory.LOG.info("SatisCraftory: Satisfactory (pid {}) has closed; saving and quitting", pid);
			minecraft.stop();
		}
	}

	/** Called at the end of every client tick. */
	public static void clientTick(Minecraft minecraft) {
		holdUntilReady(minecraft);
		parkWhileNotDriving(minecraft);
		publishTick(minecraft);
	}

	/**
	 * Hands Satisfactory the raw physics tick (previous + latest feet, smoothed eye height, walk bob)
	 * with a QueryPerformanceCounter timestamp, so it can interpolate on its own frame clock exactly
	 * like Minecraft's renderer does with partial ticks.
	 */
	private static void publishTick(Minecraft minecraft) {
		LocalPlayer player = minecraft.player;
		if (!linked || player == null) {
			return;
		}
		if (qpcFreq == 0) {
			qpcFreq = SatisLink.qpcFrequency();
		}
		float tickMs = minecraft.level != null ? minecraft.level.tickRateManager().millisecondsPerTick() : 50.0F;
		// The tick really "happened" partial ticks ago (DeltaTracker keeps the remainder).
		float remainder = minecraft.getDeltaTracker().getGameTimeDeltaPartialTick(false);
		mc.tickQpc = SatisLink.qpc() - (long) (remainder * tickMs * qpcFreq / 1000.0);
		mc.tickMs = tickMs;
		mc.prevX = player.xo;
		mc.prevY = player.yo;
		mc.prevZ = player.zo;
		mc.curX = player.getX();
		mc.curY = player.getY();
		mc.curZ = player.getZ();
		// Same smoothing as Camera.tick(): eye height eases halfway toward the target each tick.
		if (player != eyePlayer) {
			eyePlayer = player;
			eyeSmoothed = player.getEyeHeight();
		}
		mc.eyeHeightO = eyeSmoothed;
		eyeSmoothed += (player.getEyeHeight() - eyeSmoothed) * 0.5F;
		mc.eyeHeightT = eyeSmoothed;
		boolean bob = minecraft.options.bobView().get();
		var avatar = player.avatarState();
		mc.walkDistO = bob ? avatar.getInterpolatedWalkDistance(0.0F) : 0.0F;
		mc.walkDist = bob ? avatar.getInterpolatedWalkDistance(1.0F) : 0.0F;
		mc.bobO = bob ? avatar.getInterpolatedBob(0.0F) : 0.0F;
		mc.bob = bob ? avatar.getInterpolatedBob(1.0F) : 0.0F;
		SatisLink.writeMcState(mc);
	}

	private static void requestTeleport(Minecraft minecraft, double x, double y, double z, float yaw, float pitch) {
		LocalPlayer player = minecraft.player;
		player.setPos(x, y, z);
		player.setYRot(yaw);
		player.setXRot(pitch);
		player.setDeltaMovement(Vec3.ZERO);
		player.resetFallDistance();
		var server = minecraft.getSingleplayerServer();
		if (server != null) {
			var uuid = player.getUUID();
			server.execute(() -> {
				ServerPlayer sp = server.getPlayerList().getPlayer(uuid);
				if (sp != null) {
					sp.teleportTo(x, y, z);
					sp.setYRot(yaw);
					sp.setXRot(pitch);
					sp.resetFallDistance();
				}
			});
		}
		SatisCraftory.LOG.info("SatisCraftory: teleported to {} {} {}", x, y, z);
	}

	/** After GameRenderer.render(): report the player to Satisfactory. */
	public static void afterRender() {
		if (!linked) {
			return;
		}
		Minecraft minecraft = Minecraft.getInstance();
		LocalPlayer player = minecraft.player;
		int flags = 0;
		if (player != null && minecraft.level != null) {
			float partial = minecraft.getDeltaTracker().getGameTimeDeltaPartialTick(false);
			Vec3 feet = player.getPosition(partial);
			Camera camera = minecraft.gameRenderer.mainCamera();
			flags |= Proto.MC_IN_WORLD;
			if (player.onGround()) {
				flags |= Proto.MC_ON_GROUND;
			}
			if (player.isShiftKeyDown()) {
				flags |= Proto.MC_SNEAKING;
			}
			if (player.isSprinting()) {
				flags |= Proto.MC_SPRINTING;
			}
			if (player.isDeadOrDying()) {
				flags |= Proto.MC_DEAD;
			}
			if (player.isSwimming()) {
				flags |= Proto.MC_SWIMMING;
			}
			if (player.getAbilities().flying) {
				flags |= Proto.MC_FLYING;
			}
			mc.x = feet.x;
			mc.y = feet.y;
			mc.z = feet.z;
			mc.yaw = player.getViewYRot(partial);
			mc.pitch = player.getViewXRot(partial);
			// The eye, not the camera: in third person Minecraft's camera sits behind or in front.
			Vec3 eye = camera.isDetached() ? player.getEyePosition(partial) : camera.position();
			mc.eyeHeight = (float) (eye.y - feet.y);
			mc.eyeX = eye.x;
			mc.eyeY = eye.y;
			mc.eyeZ = eye.z;
			mc.fov = camera.getFov();
			mc.cameraMode = minecraft.options.getCameraType().ordinal();
			mc.cameraDistance = camera.isDetached() ? (float) camera.position().distanceTo(player.getEyePosition(partial)) : 0.0F;
			dev.satiscraftory.client.skate.SkateMode.Camera skate = dev.satiscraftory.client.skate.SkateMode.camera(partial);
			if (skate != null) {
				// Skate 3's camera: Satisfactory shows this view and sends us the raw mouse. Sent as an offset
				// from the feet (same partial tick), which Satisfactory adds to the feet it draws Steve at (v9).
				mc.cameraMode = Proto.CAMERA_SKATE;
				mc.camX = skate.x() - feet.x;
				mc.camY = skate.y() - feet.y;
				mc.camZ = skate.z() - feet.z;
				mc.camYaw = skate.yaw();
				mc.camPitch = skate.pitch();
				mc.fov = skate.fov();
			}
		}
		if (minecraft.gui.screen() != null) {
			flags |= Proto.MC_SCREEN_OPEN;
		}
		mc.flags = flags;
		mc.sensitivity = minecraft.options.sensitivity().get().floatValue();
		mc.teleportAck = holdPos == null ? teleportAck : teleportAck - 1; // not "arrived" until we are released
		mc.guiScale = minecraft.getWindow().getGuiScale();
		mc.frameCounter = ++frameCounter;
		SatisLink.writeMcState(mc);

		if ((flags & Proto.MC_IN_WORLD) != 0) {
			// Steve (third person) and the textures he needs, for Satisfactory to draw (Phase 2).
			try {
				dev.satiscraftory.client.render.RenderSync.frame(minecraft, minecraft.getDeltaTracker().getGameTimeDeltaPartialTick(false));
			} catch (RuntimeException e) {
				if (renderErrors++ < 5) {
					SatisCraftory.LOG.error("SatisCraftory: render export failed", e);
				}
			}
			// Hand + HUD + screens for Satisfactory to draw over its view (Phase 2).
			FrameExporter.capture(minecraft);
		}
	}

	/** End of the frame: render at most once per Satisfactory frame instead of spinning freely (as SkyCraft). */
	public static void paceFrame() {
		if (!linked) {
			return;
		}
		if (hostStalled && (SatisLink.hostStateSeq() >>> 1) == lastPacedSeq) {
			return; // Satisfactory is paused or minimised: don't block every frame waiting for it
		}
		hostStalled = false;
		long deadline = System.nanoTime() + 25_000_000L;
		// HostState.seq advances by 2 per Satisfactory frame (odd while writing).
		while ((SatisLink.hostStateSeq() >>> 1) == lastPacedSeq && System.nanoTime() < deadline) {
			Thread.onSpinWait();
			if (deadline - System.nanoTime() > 2_000_000L) {
				Thread.yield();
			}
		}
		int seqNow = SatisLink.hostStateSeq() >>> 1;
		hostStalled = seqNow == lastPacedSeq;
		lastPacedSeq = seqNow;
	}

	/** Minecraft's window (and so its overlay and FOV aspect) matches Satisfactory's viewport. */
	private static void applyViewportSize(Minecraft minecraft) {
		int w = Math.min(host.viewportW, Proto.MAX_OVERLAY_W);
		int h = Math.min(host.viewportH, Proto.MAX_OVERLAY_H);
		if (w <= 0 || h <= 0 || (w == appliedViewportW && h == appliedViewportH)) {
			return;
		}
		appliedViewportW = w;
		appliedViewportH = h;
		minecraft.getWindow().setWindowed(w, h);
		SatisCraftory.LOG.info("SatisCraftory: sizing the window to Satisfactory's viewport {}x{}", w, h);
	}

	private static void applyLinkedOptions() {
		Minecraft minecraft = Minecraft.getInstance();
		var options = minecraft.options;
		options.pauseOnLostFocus = false;
		options.vignette().set(false);
		options.enableVsync().set(false);
		options.framerateLimit().set(260);
		// Minecraft doesn't draw the world itself; these only decide how far out placed blocks and
		// entities stay loaded and simulated.
		options.renderDistance().set(8);
		options.simulationDistance().set(8);
		options.autoJump().set(false);
		options.onboardAccessibility = false;
		options.getSoundSourceOptionInstance(net.minecraft.sounds.SoundSource.MUSIC).set(0.0);
		options.save();
	}

	private static void hideWindowOnce(Minecraft minecraft) {
		if (windowHidden || SHOW_WINDOW) {
			return;
		}
		windowHidden = true;
		SDLVideo.SDL_HideWindow(minecraft.getWindow().handle());
		SatisCraftory.LOG.info("SatisCraftory: game window hidden (run with -Dsatiscraftory.showWindow=true to keep it)");
	}
}
