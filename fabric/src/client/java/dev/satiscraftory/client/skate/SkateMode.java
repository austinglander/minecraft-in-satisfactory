package dev.satiscraftory.client.skate;

import com.mojang.blaze3d.platform.InputConstants;
import dev.satiscraftory.SatisConfig;
import dev.satiscraftory.SatisCraftory;
import dev.satiscraftory.client.InputBridge;
import dev.satiscraftory.client.SatisClient;
import dev.satiscraftory.skate.SkateState;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.List;
import net.minecraft.client.Minecraft;
import net.minecraft.client.player.LocalPlayer;
import net.minecraft.network.chat.Component;
import net.minecraft.util.Mth;
import net.minecraft.world.phys.Vec3;
import org.jspecify.annotations.Nullable;

/**
 * Skate 3 mode (DESIGN.md §16). Using the skateboard puts the player on Skate 3's simulation
 * (SkateNative): every client tick it runs three 60 Hz skate ticks with the keyboard and mouse read as
 * an Xbox pad (D15), and the player goes where the skater is. Minecraft's own movement is off meanwhile
 * (SkateTravelMixin), as are attacking and using items (the mouse buttons are grabs). F steps off.
 *
 * The simulation loads in the background the first time the skateboard is used (~15 s: Skate 3's
 * animation banks), then stays loaded. Its world is Satisfactory's triangles and Minecraft's blocks
 * around the player (SkateWorld), rebuilt as the player moves, relative to a block-aligned origin
 * picked on stepping on, so the floats stay small.
 */
public final class SkateMode {
	private enum Load { IDLE, LOADING, READY, FAILED }

	private static final float TICK_SECONDS = 0.05F;
	/** Rebuild the world when the skater gets this far (m) from where it was last built. */
	private static final double REBUILD_DISTANCE = 20.0;
	/** Raw mouse counts per tick that fully deflect the virtual Flick-It stick, at sensitivity 1. */
	private static final float FULL_FLICK_COUNTS = 90.0F;
	/** Share of the virtual stick's deflection kept each tick: it springs back to centre. */
	private static final float FLICK_KEEP = 0.35F;

	private static volatile Load load = Load.IDLE;
	private static volatile @Nullable String failure;
	private static volatile SkateNative.@Nullable Sim sim;

	private static boolean active;
	private static Vec3 origin = Vec3.ZERO;
	private static Vec3 builtAround = Vec3.ZERO;
	/** A world being built in the background, and where around. */
	private static java.util.concurrent.@Nullable CompletableFuture<SkateNative.BuiltWorld> building;
	private static Vec3 buildingAround = Vec3.ZERO;
	private static long buildingSince;
	private static final java.util.concurrent.ExecutorService BUILDER = java.util.concurrent.Executors.newSingleThreadExecutor(r -> {
		Thread t = new Thread(r, "SatisCraftory skate world");
		t.setDaemon(true);
		return t;
	});
	/** Where skate mode last put the player (to tell a real teleport from our own moves). */
	private static @Nullable Vec3 placed;
	/** A move this large between ticks that skate mode didn't make is a teleport: the skater follows. */
	private static final double TELEPORT_DISTANCE = 8.0;
	private static int mouseX, mouseY;
	private static float flickX, flickY;
	private static net.minecraft.client.CameraType cameraBefore;
	/** The skate camera at the previous and latest tick (MC coords and degrees), for per-frame interpolation. */
	private static final double[] camPrev = new double[5], camCur = new double[5];
	private static boolean haveCamera;
	private static float camFov;
	private static int ollieTicks;
	private static boolean lastJump, lastStepOff;
	private static String lastTrick = "";
	private static float lastLine;

	private SkateMode() {
	}

	public static void init() {
		SkateState.clientUse = SkateMode::onUse;
	}

	/** Tests (SATISCRAFTORY_SKATE_PRELOAD): load Skate 3 at startup instead of on first use. */
	public static void preloadIfRequested() {
		if (System.getenv("SATISCRAFTORY_SKATE_PRELOAD") != null && load == Load.IDLE) {
			startLoading();
		}
	}

	public static boolean active() {
		return active;
	}

	/** Satisfactory's look angles this frame; while skating they follow the skate camera (v8). */
	public static void hostLook(float yaw, float pitch) {
	}

	/** Raw mouse movement from Satisfactory while skating (counts; +x right, +y down). */
	public static void mouse(int dx, int dy) {
		if (active) {
			mouseX += dx;
			mouseY += dy;
		}
	}

	/** The skate camera for this frame, or null when not skating. */
	public record Camera(double x, double y, double z, float yaw, float pitch, float fov) {
	}

	public static @Nullable Camera camera(float partial) {
		if (!active || !haveCamera) {
			return null;
		}
		double t = Mth.clamp(partial, 0F, 1F);
		return new Camera(Mth.lerp(t, camPrev[0], camCur[0]), Mth.lerp(t, camPrev[1], camCur[1]), Mth.lerp(t, camPrev[2], camCur[2]),
			(float) (camPrev[3] + Mth.wrapDegrees(camCur[3] - camPrev[3]) * t), (float) Mth.lerp(t, camPrev[4], camCur[4]), camFov);
	}

	/** Reads the simulation's camera after a tick: position, and yaw/pitch from its forward (basis z) axis. */
	private static void trackCamera(SkateNative.Sim s) {
		if (!s.hasCamera()) {
			return;
		}
		float fx = s.cameraBasis(6), fy = s.cameraBasis(7), fz = s.cameraBasis(8);
		double len = Math.sqrt(fx * fx + fy * fy + fz * fz);
		if (!(len > 1.0E-6) || !Float.isFinite(s.cameraPosition(0))) {
			return;
		}
		double[] next = { origin.x + s.cameraPosition(0), origin.y + s.cameraPosition(1), origin.z + s.cameraPosition(2),
			Math.toDegrees(Math.atan2(-fx, fz)), Math.toDegrees(-Math.asin(Mth.clamp(fy / len, -1.0, 1.0))) };
		System.arraycopy(haveCamera ? camCur : next, 0, camPrev, 0, 5);
		System.arraycopy(next, 0, camCur, 0, 5);
		float fov = s.cameraFov();
		camFov = fov > 20F && fov < 130F ? fov : 70F;
		haveCamera = true;
	}

	private static void say(String message) {
		LocalPlayer player = Minecraft.getInstance().player;
		if (player != null) {
			player.sendOverlayMessage(Component.literal(message));
		}
	}

	private static Path resolve(String path) {
		Path p = Path.of(path);
		return p.isAbsolute() ? p : Minecraft.getInstance().gameDirectory.toPath().resolve(p).normalize();
	}

	private static void onUse() {
		switch (load) {
			case IDLE -> {
				startLoading();
				say("Loading Skate 3... (about 15 s the first time)");
			}
			case LOADING -> say("Skate 3 is still loading...");
			case FAILED -> say("Skate 3 mode isn't available: " + failure);
			case READY -> {
				if (!active) {
					enter();
				}
			}
		}
	}

	private static synchronized void startLoading() {
		if (load != Load.IDLE) {
			return;
		}
		load = Load.LOADING;
		Path library = resolve(SatisConfig.skateLibrary);
		Path data = resolve(SatisConfig.skateData);
		Thread loader = new Thread(() -> {
			long t0 = System.nanoTime();
			try {
				if (!Files.isRegularFile(library)) {
					throw new IllegalStateException("no skate library at " + library + " (build skate/ with skate/build.sh)");
				}
				if (!Files.isDirectory(data)) {
					throw new IllegalStateException("no Skate 3 data at " + data + " (convert your ISO, DESIGN.md §16.1)");
				}
				SkateNative.load(library);
				SkateNative.preload(data);
				// A placeholder world far below; the real one goes in when the player steps on.
				float[] floor = { -4, -1000, -4, -4, -1000, 4, 4, -1000, 4, -4, -1000, -4, 4, -1000, 4, 4, -1000, -4 };
				sim = SkateNative.create(data, new SkateNative.World(floor, List.of()), 0, -999.9F, 0, 0);
				load = Load.READY;
				SatisCraftory.LOG.info("SatisCraftory: Skate 3 loaded in {} ms", (System.nanoTime() - t0) / 1_000_000);
				Minecraft.getInstance().execute(() -> say("Skate 3 is ready: use the skateboard again"));
			} catch (Throwable t) {
				failure = t.getMessage() != null ? t.getMessage() : t.toString();
				load = Load.FAILED;
				SatisCraftory.LOG.error("SatisCraftory: Skate 3 failed to load", t);
				Minecraft.getInstance().execute(() -> say("Skate 3 mode isn't available: " + failure));
			}
		}, "SatisCraftory skate loader");
		loader.setDaemon(true);
		loader.start();
	}

	private static void enter() {
		Minecraft minecraft = Minecraft.getInstance();
		LocalPlayer player = minecraft.player;
		SkateNative.Sim s = sim;
		if (player == null || s == null || !SatisClient.linked()) {
			return;
		}
		Vec3 pos = player.position();
		origin = new Vec3(Math.floor(pos.x), Math.floor(pos.y), Math.floor(pos.z));
		try {
			rebuild(s, minecraft, pos);
			// Skate heading 0 faces +Z like Minecraft's yaw 0, but turns the other way.
			s.activate((float) (pos.x - origin.x), (float) (pos.y - origin.y), (float) (pos.z - origin.z), -player.getYRot() * Mth.DEG_TO_RAD);
		} catch (SkateNative.SkateException e) {
			SatisCraftory.LOG.warn("SatisCraftory: skate activate failed: {}", brief(e.getMessage()));
			say("Skate 3 needs a restart; reloading (a few seconds)...");
			restart("activate failed");
			return;
		}
		active = true;
		SkateState.skating = true;
		placed = null;
		mouseX = mouseY = 0;
		haveCamera = false;
		trackCamera(s);
		SkatePose.reset();
		SkatePose.capture(s, player.getYRot());
		// Third person: Steve (and his board) is drawn in Satisfactory, no first-person hand.
		cameraBefore = minecraft.options.getCameraType();
		minecraft.options.setCameraType(net.minecraft.client.CameraType.THIRD_PERSON_BACK);
		flickX = flickY = 0;
		ollieTicks = 0;
		lastJump = true; // a jump held while stepping on isn't an ollie
		lastStepOff = true;
		lastTrick = "";
		lastLine = 0;
		say("Skating: W push, S brake, A/D steer, mouse/arrows tricks, Space ollie, mouse buttons grab, F step off");
		SatisCraftory.LOG.info("SatisCraftory: skating from {} (origin {})", pos, origin);
	}

	public static void leave(String why) {
		if (!active) {
			return;
		}
		active = false;
		SkateState.skating = false;
		dropBuild();
		haveCamera = false;
		SkatePose.reset();
		if (cameraBefore != null) {
			Minecraft.getInstance().options.setCameraType(cameraBefore);
			cameraBefore = null;
		}
		LocalPlayer player = Minecraft.getInstance().player;
		SkateNative.Sim s = sim;
		if (player != null && s != null) {
			// Keep some of the skater's speed when stepping off.
			player.setDeltaMovement(s.velocity(0) * TICK_SECONDS * 0.5, 0, s.velocity(2) * TICK_SECONDS * 0.5);
		}
		SatisCraftory.LOG.info("SatisCraftory: stopped skating ({})", why);
	}

	/** Error messages from the simulation can be pages long (body dumps); logs and the screen get the start. */
	private static String brief(String message) {
		return message == null ? "?" : message.length() > 160 ? message.substring(0, 160) + "..." : message;
	}

	/**
	 * After a failed tick the simulation can stay broken (every later step or activate fails, R03.9), so
	 * it's thrown away and loaded again (quicker the second time: the animations stay cached).
	 */
	private static synchronized void restart(String why) {
		SatisCraftory.LOG.warn("SatisCraftory: restarting Skate 3 ({})", why);
		SkateNative.Sim s = sim;
		sim = null;
		dropBuild();
		if (s != null) {
			// On the world builder's thread, after any build still using this skater's builder.
			BUILDER.execute(() -> {
				try {
					s.close();
				} catch (RuntimeException e) {
					SatisCraftory.LOG.warn("SatisCraftory: closing the broken skate simulation failed", e);
				}
			});
		}
		load = Load.IDLE;
		startLoading();
	}

	/** Gathers the world around {@code around} here (the level is read on this thread only) and builds it on BUILDER. */
	private static void startBuild(SkateNative.Sim s, Minecraft minecraft, Vec3 around) {
		long t0 = System.nanoTime();
		SkateNative.World world = SkateWorld.build(minecraft.level, around, origin);
		var builder = s.builder();
		buildingAround = around;
		buildingSince = t0;
		gatherMs = (System.nanoTime() - t0) / 1_000_000;
		building = java.util.concurrent.CompletableFuture.supplyAsync(() -> {
			try {
				return SkateNative.buildWorld(builder, world);
			} catch (SkateNative.SkateException e) {
				throw new java.util.concurrent.CompletionException(e);
			}
		}, BUILDER);
	}

	private static long gatherMs;

	/** Swaps in a world that finished building (on this, the simulation's thread). */
	private static void installBuiltWorld(SkateNative.Sim s) throws SkateNative.SkateException {
		var b = building;
		if (b == null || !b.isDone()) {
			return;
		}
		building = null;
		SkateNative.BuiltWorld world;
		try {
			world = b.join();
		} catch (java.util.concurrent.CompletionException e) {
			SatisCraftory.LOG.warn("SatisCraftory: skate world build failed: {}", brief(String.valueOf(e.getCause())));
			return;
		}
		long t0 = System.nanoTime();
		s.install(world);
		builtAround = buildingAround;
		SatisCraftory.LOG.info("SatisCraftory: skate world {} triangles around {} (render thread: gather {} ms + install {} ms; ready after {} ms)",
			world.triangles, buildingAround, gatherMs, (System.nanoTime() - t0) / 1_000_000, (System.nanoTime() - buildingSince) / 1_000_000);
	}

	/** Drops a background build (its world is freed when it finishes). */
	private static void dropBuild() {
		var b = building;
		building = null;
		if (b != null) {
			b.thenAccept(SkateNative.BuiltWorld::free);
		}
	}

	private static void rebuild(SkateNative.Sim s, Minecraft minecraft, Vec3 around) throws SkateNative.SkateException {
		long t0 = System.nanoTime();
		SkateNative.World world = SkateWorld.build(minecraft.level, around, origin);
		s.setWorld(world);
		builtAround = around;
		SatisCraftory.LOG.info("SatisCraftory: skate world {} triangles, {} rails around {} ({} ms)", world.triangleCount(), world.rails().size(),
			around, (System.nanoTime() - t0) / 1_000_000);
	}

	/** Every client tick, after the player's own tick. */
	public static void tick(Minecraft minecraft) {
		if (!active) {
			return;
		}
		LocalPlayer player = minecraft.player;
		SkateNative.Sim s = sim;
		if (player == null || s == null || !player.isAlive() || player.isSpectator() || !SatisClient.driving()) {
			leave("not playing");
			return;
		}
		boolean stepOff = InputBridge.isKeyDown(InputConstants.KEY_F);
		if (stepOff && !lastStepOff) {
			leave("F");
			say("Stepped off");
			return;
		}
		lastStepOff = stepOff;
		try {
			Vec3 pos = player.position();
			if (placed != null && pos.distanceTo(placed) > TELEPORT_DISTANCE) {
				// Moved by something else (a /tp, Satisfactory putting the pioneer somewhere): skate on from there.
				SatisCraftory.LOG.info("SatisCraftory: skater teleported {} -> {}", placed, pos);
				origin = new Vec3(Math.floor(pos.x), Math.floor(pos.y), Math.floor(pos.z));
				dropBuild(); // built relative to the old origin
				rebuild(s, minecraft, pos);
				s.activate((float) (pos.x - origin.x), (float) (pos.y - origin.y), (float) (pos.z - origin.z), -player.getYRot() * Mth.DEG_TO_RAD);
				SkatePose.reset();
			}
			// The world follows the skater (not the player's position, which the server could set back),
			// built in the background: the skater rides the current one (48 m around) meanwhile.
			Vec3 skater = new Vec3(origin.x + s.rootX(), origin.y + s.rootY(), origin.z + s.rootZ());
			installBuiltWorld(s);
			if (building == null && skater.distanceTo(builtAround) > REBUILD_DISTANCE) {
				startBuild(s, minecraft, skater);
			}
			s.step(TICK_SECONDS, controls(minecraft));
		} catch (SkateNative.SkateException e) {
			fail(brief(e.getMessage()));
			return;
		}
		if (!Float.isFinite(s.rootX()) || !Float.isFinite(s.rootY()) || !Float.isFinite(s.rootZ())) {
			fail("the skater's position became NaN");
			return;
		}
		player.setPos(origin.x + s.rootX(), origin.y + s.rootY(), origin.z + s.rootZ());
		placed = player.position();
		player.setDeltaMovement(s.velocity(0) * TICK_SECONDS, s.velocity(1) * TICK_SECONDS, s.velocity(2) * TICK_SECONDS);
		// Face where the skater faces: the root's forward (z) axis.
		float fx = s.root(8), fz = s.root(10);
		if (fx * fx + fz * fz > 1.0E-6F) {
			float yaw = (float) Math.toDegrees(Math.atan2(-fx, fz));
			player.setYRot(yaw);
			player.setYBodyRot(yaw);
			player.setYHeadRot(yaw);
		}
		player.setOnGround(!s.state().contains("Air"));
		player.resetFallDistance();
		trackCamera(s);
		SkatePose.capture(s, player.getYRot());
		showScore(s);
	}

	private static void fail(String why) {
		leave("simulation error: " + why);
		say("Fell off (skate error); Skate 3 is reloading...");
		restart(why);
	}

	/**
	 * A trick's text ID as words ("ID_TRICK_FLIP_OLLIE" -> "Flip Ollie"). Skate 3's own names live in its
	 * language table, which the converter doesn't extract yet.
	 */
	static String trickName(String id) {
		String s = id.trim();
		for (String prefix : new String[] { "ID_TRICK_", "ID_" }) {
			if (s.startsWith(prefix)) {
				s = s.substring(prefix.length());
				break;
			}
		}
		StringBuilder out = new StringBuilder();
		for (String word : s.split("_")) {
			if (!word.isEmpty()) {
				out.append(out.isEmpty() ? "" : " ").append(word.charAt(0)).append(word.substring(1).toLowerCase(java.util.Locale.ROOT));
			}
		}
		return out.toString();
	}

	/** The trick just done and the line's points, on the action bar (until the skater is drawn, S3). */
	private static void showScore(SkateNative.Sim s) {
		SkateNative.Sim.Score score = s.score();
		boolean newTrick = !score.trick().isEmpty() && !score.trick().equals(lastTrick);
		boolean lineDone = score.line() == 0 && lastLine > 0;
		if (newTrick) {
			SatisCraftory.LOG.info("SatisCraftory: trick {} +{} (line {})", score.trick(), Math.round(score.sequence()), Math.round(score.line()));
			say(String.format("%s  +%d   (line %d x%.1f)%s", trickName(score.trick()), Math.round(score.sequence()), Math.round(score.line()), score.multiplier(),
				score.sketchy() ? "  sketchy" : score.clean() ? "  clean" : ""));
		} else if (lineDone) {
			say(String.format("Line over. Total %d", Math.round(score.total())));
		}
		lastTrick = score.trick();
		lastLine = score.line();
	}

	/** The keyboard and mouse as an Xbox pad (D15). */
	private static SkateNative.Controls controls(Minecraft minecraft) {
		var options = minecraft.options;
		int buttons = 0;
		if (options.keyUp.isDown()) {
			buttons |= SkateNative.BUTTON_A; // push
		}
		if (options.keyDown.isDown()) {
			buttons |= SkateNative.BUTTON_B; // brake / powerslide
		}
		float leftX = (options.keyRight.isDown() ? 1F : 0F) - (options.keyLeft.isDown() ? 1F : 0F);

		// Mouse: the raw movement since the last tick, as a stick that springs back to centre.
		float k = (float) SatisConfig.skateMouseSensitivity / FULL_FLICK_COUNTS;
		flickX = Mth.clamp(flickX * FLICK_KEEP + mouseX * k, -1F, 1F);
		flickY = Mth.clamp(flickY * FLICK_KEEP - mouseY * k, -1F, 1F); // mouse forward (up the screen) = stick up
		mouseX = mouseY = 0;

		float rightX = flickX + (InputBridge.isKeyDown(InputConstants.KEY_RIGHT) ? 1F : 0F) - (InputBridge.isKeyDown(InputConstants.KEY_LEFT) ? 1F : 0F);
		float rightY = flickY + (InputBridge.isKeyDown(InputConstants.KEY_UP) ? 1F : 0F) - (InputBridge.isKeyDown(InputConstants.KEY_DOWN) ? 1F : 0F);

		// Space: an ollie, the stick back for two ticks then forward for two.
		boolean jump = options.keyJump.isDown();
		if (jump && !lastJump && ollieTicks == 0) {
			ollieTicks = 4;
		}
		lastJump = jump;
		if (ollieTicks > 0) {
			rightY = ollieTicks > 2 ? -1F : 1F;
			ollieTicks--;
		}

		float leftTrigger = options.keyAttack.isDown() ? 1F : 0F; // left hand grab
		float rightTrigger = options.keyUse.isDown() ? 1F : 0F; // right hand grab
		return new SkateNative.Controls(buttons, leftTrigger, rightTrigger, leftX, 0F, Mth.clamp(rightX, -1F, 1F), Mth.clamp(rightY, -1F, 1F));
	}
}
