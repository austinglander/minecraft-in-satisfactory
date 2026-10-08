package dev.satiscraftory.client.skate;

import java.lang.foreign.Arena;
import java.lang.foreign.FunctionDescriptor;
import java.lang.foreign.Linker;
import java.lang.foreign.MemoryLayout;
import java.lang.foreign.MemorySegment;
import java.lang.foreign.SymbolLookup;
import java.lang.foreign.ValueLayout;
import java.lang.invoke.MethodHandle;
import java.nio.charset.StandardCharsets;
import java.nio.file.Path;
import java.util.List;

/**
 * The skate library ({@code skate/}, satis_skate.dll) through Java's foreign function API: Skate 3's
 * simulation (skate-host) for one skater on a world of triangles and grind rails. Skate space is
 * Minecraft's: metres, Y up, heading 0 faces +Z.
 *
 * One {@link Sim} is used from one thread at a time. Failures throw {@link SkateException} with the
 * library's message.
 */
public final class SkateNative {
	/** XInput button bits, as Skate 3 reads them. */
	public static final int BUTTON_A = 0x1000, BUTTON_B = 0x2000, BUTTON_X = 0x4000, BUTTON_Y = 0x8000;
	public static final int MAX_BONES = 64;

	// SkControls (12 bytes) and SkPose (208 bytes), as in skate/src/lib.rs.
	private static final MemoryLayout CONTROLS = MemoryLayout.structLayout(
		ValueLayout.JAVA_SHORT.withName("buttons"), ValueLayout.JAVA_BYTE.withName("lt"), ValueLayout.JAVA_BYTE.withName("rt"),
		ValueLayout.JAVA_SHORT.withName("lx"), ValueLayout.JAVA_SHORT.withName("ly"),
		ValueLayout.JAVA_SHORT.withName("rx"), ValueLayout.JAVA_SHORT.withName("ry"));
	static final long POSE_ROOT = 0, POSE_VELOCITY = 64, POSE_CAMERA_POSITION = 76, POSE_CAMERA_BASIS = 88,
		POSE_CAMERA_FOV = 124, POSE_HAS_CAMERA = 128, POSE_BONE_COUNT = 132, POSE_TICK = 136, POSE_STATE = 144, POSE_SIZE = 208;

	static final long SCORE_SEQUENCE = 0, SCORE_LINE = 4, SCORE_TOTAL = 8, SCORE_MULTIPLIER = 12, SCORE_LINE_TIME = 16, SCORE_FLAGS = 20,
		SCORE_TRICK = 24, SCORE_SIZE = 88;

	private static MethodHandle lastError, preload, create, destroy, period, activate, step, setWorld, boneName, score;
	private static MethodHandle builder, builderFree, worldBuild, worldInstall, worldFree;

	private SkateNative() {
	}

	public static final class SkateException extends Exception {
		SkateException(String message) {
			super(message);
		}
	}

	/** Loads the library once. */
	public static synchronized void load(Path library) {
		if (lastError != null) {
			return;
		}
		Linker linker = Linker.nativeLinker();
		SymbolLookup lib = SymbolLookup.libraryLookup(library, Arena.global());
		var A = ValueLayout.ADDRESS;
		var I = ValueLayout.JAVA_INT;
		var F = ValueLayout.JAVA_FLOAT;
		var J = ValueLayout.JAVA_LONG;
		lastError = linker.downcallHandle(lib.findOrThrow("sk_last_error"), FunctionDescriptor.of(I, A, I));
		preload = linker.downcallHandle(lib.findOrThrow("sk_preload"), FunctionDescriptor.of(I, A, J));
		create = linker.downcallHandle(lib.findOrThrow("sk_create"), FunctionDescriptor.of(A, A, J, A, I, A, A, I, A, F));
		destroy = linker.downcallHandle(lib.findOrThrow("sk_destroy"), FunctionDescriptor.ofVoid(A));
		period = linker.downcallHandle(lib.findOrThrow("sk_period"), FunctionDescriptor.of(F, A));
		activate = linker.downcallHandle(lib.findOrThrow("sk_activate"), FunctionDescriptor.of(I, A, A, F, A, A, I));
		step = linker.downcallHandle(lib.findOrThrow("sk_step"), FunctionDescriptor.of(I, A, F, A, A, A, I));
		setWorld = linker.downcallHandle(lib.findOrThrow("sk_set_world"), FunctionDescriptor.of(I, A, A, I, A, A, I));
		boneName = linker.downcallHandle(lib.findOrThrow("sk_bone_name"), FunctionDescriptor.of(I, A, I, A, I));
		score = linker.downcallHandle(lib.findOrThrow("sk_score"), FunctionDescriptor.of(I, A, A));
		builder = linker.downcallHandle(lib.findOrThrow("sk_builder"), FunctionDescriptor.of(A, A));
		builderFree = linker.downcallHandle(lib.findOrThrow("sk_builder_free"), FunctionDescriptor.ofVoid(A));
		worldBuild = linker.downcallHandle(lib.findOrThrow("sk_world_build"), FunctionDescriptor.of(A, A, A, I, A, A, I));
		worldInstall = linker.downcallHandle(lib.findOrThrow("sk_world_install"), FunctionDescriptor.of(I, A, A));
		worldFree = linker.downcallHandle(lib.findOrThrow("sk_world_free"), FunctionDescriptor.ofVoid(A));
	}

	private static String error() {
		try (Arena arena = Arena.ofConfined()) {
			MemorySegment buf = arena.allocate(4096);
			int n = (int) lastError.invokeExact(buf, 4096);
			return new String(buf.asSlice(0, Math.min(n, 4096)).toArray(ValueLayout.JAVA_BYTE), StandardCharsets.UTF_8);
		} catch (Throwable t) {
			return t.toString();
		}
	}

	private static RuntimeException rethrow(Throwable t) {
		return t instanceof RuntimeException r ? r : new IllegalStateException(t);
	}

	/** Loads Skate 3's animation banks ahead of {@link #create} (slow; any thread). */
	public static void preload(Path data) throws SkateException {
		try (Arena arena = Arena.ofConfined()) {
			byte[] root = data.toString().getBytes(StandardCharsets.UTF_8);
			if ((int) preload.invokeExact(arena.allocateFrom(ValueLayout.JAVA_BYTE, root), (long) root.length) < 0) {
				throw new SkateException(error());
			}
		} catch (SkateException e) {
			throw e;
		} catch (Throwable t) {
			throw rethrow(t);
		}
	}

	/** A world: triangles (9 floats each) and rails (polylines of xyz points). */
	public record World(float[] triangles, List<float[]> rails) {
		public int triangleCount() {
			return this.triangles.length / 9;
		}
	}

	private record Segments(MemorySegment tris, int triCount, MemorySegment points, MemorySegment lengths, int railCount) {
	}

	private static Segments segments(Arena arena, World world) {
		MemorySegment tris = world.triangles().length == 0 ? MemorySegment.NULL : arena.allocateFrom(ValueLayout.JAVA_FLOAT, world.triangles());
		int total = 0;
		for (float[] rail : world.rails()) {
			total += rail.length;
		}
		if (world.rails().isEmpty() || total == 0) {
			return new Segments(tris, world.triangleCount(), MemorySegment.NULL, MemorySegment.NULL, 0);
		}
		float[] points = new float[total];
		int[] lengths = new int[world.rails().size()];
		int at = 0;
		for (int i = 0; i < lengths.length; i++) {
			float[] rail = world.rails().get(i);
			System.arraycopy(rail, 0, points, at, rail.length);
			at += rail.length;
			lengths[i] = rail.length / 3;
		}
		return new Segments(tris, world.triangleCount(), arena.allocateFrom(ValueLayout.JAVA_FLOAT, points), arena.allocateFrom(ValueLayout.JAVA_INT, lengths), lengths.length);
	}

	/** A skater on {@code world} (slow the first time: loads the skater). */
	public static Sim create(Path data, World world, float x, float y, float z, float heading) throws SkateException {
		try (Arena arena = Arena.ofConfined()) {
			byte[] root = data.toString().getBytes(StandardCharsets.UTF_8);
			Segments s = segments(arena, world);
			MemorySegment spawn = arena.allocateFrom(ValueLayout.JAVA_FLOAT, x, y, z);
			MemorySegment handle = (MemorySegment) create.invokeExact(arena.allocateFrom(ValueLayout.JAVA_BYTE, root), (long) root.length,
				s.tris(), s.triCount(), s.points(), s.lengths(), s.railCount(), spawn, heading);
			if (handle.equals(MemorySegment.NULL)) {
				throw new SkateException(error());
			}
			return new Sim(handle);
		} catch (SkateException e) {
			throw e;
		} catch (Throwable t) {
			throw rethrow(t);
		}
	}

	/** A world built off the simulation's thread (Sim.builder + buildWorld); install it or free it. */
	public static final class BuiltWorld {
		private MemorySegment handle;
		public final int triangles;

		private BuiltWorld(MemorySegment handle, int triangles) {
			this.handle = handle;
			this.triangles = triangles;
		}

		public synchronized void free() {
			if (this.handle != null) {
				try {
					worldFree.invokeExact(this.handle);
				} catch (Throwable t) {
					throw rethrow(t);
				} finally {
					this.handle = null;
				}
			}
		}

		synchronized MemorySegment take() {
			MemorySegment h = this.handle;
			this.handle = null;
			return h;
		}
	}

	/** Builds {@code world} with a builder from Sim.builder(); any thread. */
	public static BuiltWorld buildWorld(MemorySegment builder, World world) throws SkateException {
		try (Arena arena = Arena.ofConfined()) {
			Segments s = segments(arena, world);
			MemorySegment built = (MemorySegment) worldBuild.invokeExact(builder, s.tris(), s.triCount(), s.points(), s.lengths(), s.railCount());
			if (built.equals(MemorySegment.NULL)) {
				throw new SkateException(error());
			}
			return new BuiltWorld(built, world.triangleCount());
		} catch (SkateException e) {
			throw e;
		} catch (Throwable t) {
			throw rethrow(t);
		}
	}

	/** One pad state. Sticks -1..1 (x right, y up/forward), triggers 0..1. */
	public record Controls(int buttons, float leftTrigger, float rightTrigger, float leftX, float leftY, float rightX, float rightY) {
		public static final Controls NEUTRAL = new Controls(0, 0, 0, 0, 0, 0, 0);
	}

	/** A skater: the simulation, its last pose and bone matrices. */
	public static final class Sim implements AutoCloseable {
		private final MemorySegment handle;
		private final Arena arena = Arena.ofShared();
		private final MemorySegment pose = this.arena.allocate(POSE_SIZE, 8);
		private final MemorySegment bones = this.arena.allocate(MAX_BONES * 16 * 4L, 4);
		private final MemorySegment controls = this.arena.allocate(CONTROLS);
		private final MemorySegment scoreView = this.arena.allocate(SCORE_SIZE, 4);
		private boolean closed;
		private MemorySegment builderHandle;

		private Sim(MemorySegment handle) {
			this.handle = handle;
		}

		/** This skater's collision builder, for buildWorld on another thread. */
		public synchronized MemorySegment builder() {
			if (this.builderHandle == null) {
				try {
					this.builderHandle = (MemorySegment) builder.invokeExact(this.handle);
				} catch (Throwable t) {
					throw rethrow(t);
				}
			}
			return this.builderHandle;
		}

		/** Swaps in a world from buildWorld (which it consumes). */
		public void install(BuiltWorld world) throws SkateException {
			MemorySegment h = world.take();
			if (h == null) {
				throw new SkateException("world already used");
			}
			try {
				if ((int) worldInstall.invokeExact(this.handle, h) < 0) {
					throw new SkateException(error());
				}
			} catch (SkateException e) {
				throw e;
			} catch (Throwable t) {
				throw rethrow(t);
			}
		}

		/** Seconds per tick (1/60). */
		public float period() {
			try {
				return (float) period.invokeExact(this.handle);
			} catch (Throwable t) {
				throw rethrow(t);
			}
		}

		/** Puts the skater on the board at (x, y, z), facing {@code heading} (radians about Y; 0 = +Z). */
		public void activate(float x, float y, float z, float heading) throws SkateException {
			try (Arena call = Arena.ofConfined()) {
				MemorySegment spawn = call.allocateFrom(ValueLayout.JAVA_FLOAT, x, y, z);
				if ((int) activate.invokeExact(this.handle, spawn, heading, this.pose, this.bones, MAX_BONES) < 0) {
					throw new SkateException(error());
				}
			} catch (SkateException e) {
				throw e;
			} catch (Throwable t) {
				throw rethrow(t);
			}
		}

		/** Advances by {@code dt} seconds of real time with {@code c}; returns the ticks run (pose updated if > 0). */
		public int step(float dt, Controls c) throws SkateException {
			this.controls.set(ValueLayout.JAVA_SHORT, 0, (short) c.buttons());
			this.controls.set(ValueLayout.JAVA_BYTE, 2, (byte) Math.round(Math.clamp(c.leftTrigger(), 0F, 1F) * 255F));
			this.controls.set(ValueLayout.JAVA_BYTE, 3, (byte) Math.round(Math.clamp(c.rightTrigger(), 0F, 1F) * 255F));
			this.controls.set(ValueLayout.JAVA_SHORT, 4, axis(c.leftX()));
			this.controls.set(ValueLayout.JAVA_SHORT, 6, axis(c.leftY()));
			this.controls.set(ValueLayout.JAVA_SHORT, 8, axis(c.rightX()));
			this.controls.set(ValueLayout.JAVA_SHORT, 10, axis(c.rightY()));
			try {
				int ticks = (int) step.invokeExact(this.handle, dt, this.controls, this.pose, this.bones, MAX_BONES);
				if (ticks < 0) {
					throw new SkateException(error());
				}
				return ticks;
			} catch (SkateException e) {
				throw e;
			} catch (Throwable t) {
				throw rethrow(t);
			}
		}

		private static short axis(float v) {
			return (short) Math.round(Math.clamp(v, -1F, 1F) * 32767F);
		}

		/** Swaps in a new world; the skater rides it from the next tick. */
		public void setWorld(World world) throws SkateException {
			try (Arena call = Arena.ofConfined()) {
				Segments s = segments(call, world);
				if ((int) setWorld.invokeExact(this.handle, s.tris(), s.triCount(), s.points(), s.lengths(), s.railCount()) < 0) {
					throw new SkateException(error());
				}
			} catch (SkateException e) {
				throw e;
			} catch (Throwable t) {
				throw rethrow(t);
			}
		}

		/** The skater's root position (feet), x y z. */
		public float rootX() {
			return this.pose.get(ValueLayout.JAVA_FLOAT, POSE_ROOT + 12 * 4);
		}

		public float rootY() {
			return this.pose.get(ValueLayout.JAVA_FLOAT, POSE_ROOT + 13 * 4);
		}

		public float rootZ() {
			return this.pose.get(ValueLayout.JAVA_FLOAT, POSE_ROOT + 14 * 4);
		}

		/** Root matrix element (column-major index 0..15). */
		public float root(int i) {
			return this.pose.get(ValueLayout.JAVA_FLOAT, POSE_ROOT + i * 4L);
		}

		public float velocity(int axis) {
			return this.pose.get(ValueLayout.JAVA_FLOAT, POSE_VELOCITY + axis * 4L);
		}

		public boolean hasCamera() {
			return this.pose.get(ValueLayout.JAVA_INT, POSE_HAS_CAMERA) != 0;
		}

		public float cameraPosition(int axis) {
			return this.pose.get(ValueLayout.JAVA_FLOAT, POSE_CAMERA_POSITION + axis * 4L);
		}

		/** Camera basis, column-major 3x3 (columns x, y, z). */
		public float cameraBasis(int i) {
			return this.pose.get(ValueLayout.JAVA_FLOAT, POSE_CAMERA_BASIS + i * 4L);
		}

		public float cameraFov() {
			return this.pose.get(ValueLayout.JAVA_FLOAT, POSE_CAMERA_FOV);
		}

		public int boneCount() {
			return Math.min(this.pose.get(ValueLayout.JAVA_INT, POSE_BONE_COUNT), MAX_BONES);
		}

		/** Bone {@code bone}'s matrix element (column-major index 0..15). */
		public float bone(int bone, int i) {
			return this.bones.get(ValueLayout.JAVA_FLOAT, (bone * 16L + i) * 4);
		}

		public long tick() {
			return this.pose.get(ValueLayout.JAVA_LONG, POSE_TICK);
		}

		/** The skater's state, e.g. PhysicsGround, KnownAir, GroundAnimation. */
		public String state() {
			byte[] raw = this.pose.asSlice(POSE_STATE, 64).toArray(ValueLayout.JAVA_BYTE);
			int n = 0;
			while (n < raw.length && raw[n] != 0) {
				n++;
			}
			return new String(raw, 0, n, StandardCharsets.UTF_8);
		}

		/** The scoring view after the latest tick: the trick just done, the line in progress, the total. */
		public record Score(String trick, float sequence, float line, float total, float multiplier, boolean clean, boolean sketchy) {
		}

		public Score score() {
			try {
				if ((int) score.invokeExact(this.handle, this.scoreView) < 0) {
					return new Score("", 0, 0, 0, 1, false, false);
				}
			} catch (Throwable t) {
				throw rethrow(t);
			}
			byte[] raw = this.scoreView.asSlice(SCORE_TRICK, 64).toArray(ValueLayout.JAVA_BYTE);
			int n = 0;
			while (n < raw.length && raw[n] != 0) {
				n++;
			}
			int flags = this.scoreView.get(ValueLayout.JAVA_INT, SCORE_FLAGS);
			return new Score(new String(raw, 0, n, StandardCharsets.UTF_8), this.scoreView.get(ValueLayout.JAVA_FLOAT, SCORE_SEQUENCE),
				this.scoreView.get(ValueLayout.JAVA_FLOAT, SCORE_LINE), this.scoreView.get(ValueLayout.JAVA_FLOAT, SCORE_TOTAL),
				this.scoreView.get(ValueLayout.JAVA_FLOAT, SCORE_MULTIPLIER), (flags & 1) != 0, (flags & 2) != 0);
		}

		/** Bone names, in bone order. */
		public String boneName(int index) {
			try (Arena call = Arena.ofConfined()) {
				MemorySegment buf = call.allocate(128);
				int n = (int) boneName.invokeExact(this.handle, index, buf, 128);
				return n < 0 ? "" : new String(buf.asSlice(0, Math.min(n, 128)).toArray(ValueLayout.JAVA_BYTE), StandardCharsets.UTF_8);
			} catch (Throwable t) {
				throw rethrow(t);
			}
		}

		@Override
		public synchronized void close() {
			if (this.closed) {
				return;
			}
			this.closed = true;
			try {
				if (this.builderHandle != null) {
					builderFree.invokeExact(this.builderHandle);
					this.builderHandle = null;
				}
				destroy.invokeExact(this.handle);
			} catch (Throwable t) {
				throw rethrow(t);
			} finally {
				this.arena.close();
			}
		}
	}
}
