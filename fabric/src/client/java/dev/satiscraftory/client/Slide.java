package dev.satiscraftory.client;

import dev.satiscraftory.SatisConfig;
import dev.satiscraftory.SlideState;
import net.minecraft.client.Minecraft;
import net.minecraft.client.player.LocalPlayer;
import net.minecraft.util.Mth;
import net.minecraft.world.phys.Vec2;
import net.minecraft.world.phys.Vec3;
import org.jspecify.annotations.Nullable;

/**
 * Satisfactory's slide, on Minecraft's crouch. Crouching while running fast on the ground starts a slide
 * at least slideSpeed fast that then loses speed slowly on the flat (slideDecay: fraction kept per
 * second), gains it downhill and loses it uphill. Jumping out of a slide carries its speed through the
 * air (barely any drag), and landing with crouch still held slides on at that speed, so slide-jumps
 * chain momentum. The slide ends when crouch is let go, it gets too slow, or the player swims or flies.
 *
 * Minecraft's own movement runs as usual underneath (gravity, steps, collision, the crouch pose); each
 * tick the slide only sets the horizontal velocity before the player moves, then measures how far the
 * player really went (walls and slopes) to carry on from.
 */
public final class Slide {
	private static final double TICKS_PER_SECOND = 20.0;
	/** Slower than this (blocks/tick) a slide ends. */
	private static final double MIN_SPEED = 0.17;
	/** Crouching starts a slide only when moving at least this fast (blocks/tick): running, not walking. */
	private static final double START_SPEED = 0.25;
	private static final double MAX_SPEED = 1.6;
	/** Air ticks a slide survives (bumps, going over a crest) before it counts as a jump. */
	private static final int COYOTE_TICKS = 3;
	/** How much of the way the slide turns toward the input direction each tick. */
	private static final double STEER = 0.06;
	private static final double AIR_STEER = 0.03;
	private static final double AIR_KEEP = 0.995;

	private enum Mode { NONE, SLIDE, CARRY }

	private static Mode mode = Mode.NONE;
	private static Vec3 velocity = Vec3.ZERO; // horizontal, blocks/tick
	private static @Nullable Vec3 lastPos;
	private static boolean lastCrouch;
	private static double lastSpeed;
	private static int airTicks;

	private Slide() {
	}

	/** Before the player moves (START_CLIENT_TICK). */
	public static void beforeTick(Minecraft minecraft) {
		LocalPlayer player = minecraft.player;
		if (player == null || !SatisClient.linked() || SatisConfig.slideSpeed <= 0.0 || player.isSpectator()) {
			stop();
			return;
		}
		boolean crouch = player.input.keyPresses.shift();
		boolean blocked = player.getAbilities().flying || player.isInWater() || player.isInLava() || player.isPassenger()
			|| player.onClimbable() || player.isFallFlying();
		if (blocked) {
			stop();
		} else if (mode == Mode.NONE) {
			if (crouch && !lastCrouch && player.onGround() && lastSpeed >= START_SPEED) {
				// Start: at least slideSpeed, or faster if already going faster.
				Vec3 dir = horizontal(player.getDeltaMovement());
				if (dir.lengthSqr() < 1.0E-6) {
					dir = facing(player);
				}
				velocity = dir.normalize().scale(Math.max(lastSpeed, SatisConfig.slideSpeed / TICKS_PER_SECOND));
				mode = Mode.SLIDE;
				airTicks = 0;
			}
		} else if (mode == Mode.CARRY && player.onGround()) {
			// Landed from a slide-jump: crouching slides on, otherwise back to walking.
			mode = crouch ? Mode.SLIDE : Mode.NONE;
			airTicks = 0;
		} else if (mode == Mode.SLIDE && !crouch) {
			mode = player.onGround() ? Mode.NONE : Mode.CARRY;
		}
		if (mode == Mode.SLIDE) {
			if (player.onGround()) {
				airTicks = 0;
			} else if (++airTicks > COYOTE_TICKS) {
				mode = Mode.CARRY; // jumped, or went off something
			}
		}
		lastCrouch = crouch;
		SlideState.sliding = mode == Mode.SLIDE;
		if (mode == Mode.NONE) {
			lastPos = null;
			return;
		}
		Vec3 wish = wishDirection(player);
		double speed = velocity.length();
		if (wish != null && speed > 1.0E-6) {
			Vec3 dir = velocity.scale(1.0 / speed).lerp(wish, mode == Mode.SLIDE ? STEER : AIR_STEER);
			if (dir.lengthSqr() > 1.0E-6) {
				velocity = dir.normalize().scale(speed);
			}
		}
		Vec3 d = player.getDeltaMovement();
		player.setDeltaMovement(velocity.x, d.y, velocity.z);
		lastPos = player.position();
	}

	/** After the player moved (END_CLIENT_TICK). */
	public static void afterTick(Minecraft minecraft) {
		LocalPlayer player = minecraft.player;
		if (player == null) {
			return;
		}
		// How far the player really went this tick (xo..: where the tick started).
		Vec3 moved = new Vec3(player.getX() - player.xo, player.getY() - player.yo, player.getZ() - player.zo);
		Vec3 flat = horizontal(moved);
		double run = flat.length();
		lastSpeed = run;
		if (mode == Mode.NONE || lastPos == null) {
			return;
		}
		// Walls and corners: carry on with what the player really moved.
		double speed = Math.min(velocity.length(), run + 0.02);
		if (mode == Mode.SLIDE) {
			speed *= Math.pow(Mth.clamp(SatisConfig.slideDecay, 0.0, 1.0), 1.0 / TICKS_PER_SECOND);
			if (player.onGround() && run > 1.0E-4) {
				// Along the slope: gravity (0.08 blocks/tick²) times its sine, downhill positive.
				double sine = -moved.y / Math.sqrt(moved.y * moved.y + run * run);
				speed += 0.08 * SatisConfig.slideSlope * sine;
			}
			if (speed < MIN_SPEED) {
				stop();
				return;
			}
		} else {
			speed *= AIR_KEEP;
		}
		speed = Math.min(speed, MAX_SPEED);
		Vec3 dir = run > 1.0E-4 ? flat.scale(1.0 / run) : horizontal(velocity).normalize();
		velocity = dir.scale(speed);
	}

	private static void stop() {
		mode = Mode.NONE;
		SlideState.sliding = false;
		lastPos = null;
	}

	private static Vec3 horizontal(Vec3 v) {
		return new Vec3(v.x, 0.0, v.z);
	}

	private static Vec3 facing(LocalPlayer player) {
		float yaw = player.getYRot() * Mth.DEG_TO_RAD;
		return new Vec3(-Mth.sin(yaw), 0.0, Mth.cos(yaw));
	}

	/** The direction the movement keys point (world space), or null if none are held. */
	private static @Nullable Vec3 wishDirection(LocalPlayer player) {
		Vec2 move = player.input.getMoveVector();
		if (move.lengthSquared() < 1.0E-4) {
			return null;
		}
		// As Entity.moveRelative: x strafes (left positive), y forward.
		float yaw = player.getYRot() * Mth.DEG_TO_RAD;
		double sin = Mth.sin(yaw), cos = Mth.cos(yaw);
		return new Vec3(move.x * cos - move.y * sin, 0.0, move.y * cos + move.x * sin).normalize();
	}
}
