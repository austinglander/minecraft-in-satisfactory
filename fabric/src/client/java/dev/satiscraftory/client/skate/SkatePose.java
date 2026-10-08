package dev.satiscraftory.client.skate;

import java.util.HashMap;
import java.util.Map;
import net.minecraft.client.model.geom.ModelPart;
import net.minecraft.client.model.player.PlayerModel;
import net.minecraft.util.Mth;
import org.joml.Matrix3f;
import org.joml.Quaternionf;
import org.joml.Vector3f;

/**
 * Steve posed as the skater (DESIGN.md §16.3, S3). Retargeted by joint positions, not bone rotations
 * (Skate 3's bone axes don't matter): each of Steve's six parts is pivoted at the matching skater joint
 * and turned to point at the next joint down the limb; the body takes its facing from the shoulders,
 * which gives the sideways stance. The skeleton is scaled so the skater's legs are Steve's length.
 *
 * Joints are kept per tick in the player's own frame (metres from the feet, facing +Z), at the previous
 * and the latest tick, and blended with the frame's partial tick. The board's placement comes from the
 * same skeleton (trucks and wheels).
 */
public final class SkatePose {
	private static final String[] JOINTS = { "HIPS", "NECK", "HEAD", "RIGHTARM", "RIGHTHAND", "LEFTARM", "LEFTHAND", "RIGHTUPLEG",
		"RIGHTLEG", "RIGHTFOOT", "LEFTUPLEG", "LEFTLEG", "LEFTFOOT", "TRUCK_FRONT", "TRUCK_BACK", "RIGHT_WHEELFRONT", "LEFT_WHEELFRONT",
		"RIGHT_WHEELBACK", "LEFT_WHEELBACK" };
	private static final int HIPS = 0, NECK = 1, HEAD = 2, R_ARM = 3, R_HAND = 4, L_ARM = 5, L_HAND = 6, R_UPLEG = 7, R_LEG = 8, R_FOOT = 9,
		L_UPLEG = 10, L_LEG = 11, L_FOOT = 12, TRUCK_F = 13, TRUCK_B = 14, WHEEL_RF = 15, WHEEL_LF = 16, WHEEL_RB = 17, WHEEL_LB = 18;
	/** Model pixels per metre: 16 per block, and players are drawn at 15/16 scale. */
	private static final float PX = 16F / 0.9375F;
	/** Steve's leg, in metres. */
	private static final float STEVE_LEG = 12F / PX;
	private static final float WHEEL_RADIUS = 0.028F;
	/** The ankle joint sits this far (m) above the sole. */
	private static final float ANKLE_HEIGHT = 0.08F;
	/** Steve's part lengths (model pixels) from the pivot to where they should reach. */
	private static final float BODY_PX = 12F, ARM_PX = 10F, LEG_PX = 12F;

	private static final boolean DEBUG = System.getenv("SATISCRAFTORY_SKATE_DEBUG") != null;
	private static int debugCount;
	private static int[] boneOf;
	private static final float[] prev = new float[JOINTS.length * 3], cur = new float[JOINTS.length * 3];
	private static boolean have, havePrev;
	/** Whether the skeleton comes out relative to the root (true) or in world space; decided once. */
	private static Boolean rootRelative;

	private SkatePose() {
	}

	static void reset() {
		have = havePrev = false;
	}

	public static boolean ready() {
		return have && SkateMode.active();
	}

	/** After a skate tick: the skeleton into the player's frame (feet at {@code rootWorld}, facing {@code yawDeg}). */
	static void capture(SkateNative.Sim s, float yawDeg) {
		if (boneOf == null) {
			Map<String, Integer> names = new HashMap<>();
			for (int i = 0; i < SkateNative.MAX_BONES; i++) {
				String name = s.boneName(i);
				if (name.isEmpty()) {
					break;
				}
				names.put(name, i);
			}
			boneOf = new int[JOINTS.length];
			for (int j = 0; j < JOINTS.length; j++) {
				boneOf[j] = names.getOrDefault(JOINTS[j], -1);
			}
		}
		int bones = s.boneCount();
		if (bones == 0 || boneOf[HIPS] < 0 || boneOf[HIPS] >= bones) {
			return;
		}
		float rx = s.rootX(), ry = s.rootY(), rz = s.rootZ();
		if (rootRelative == null) {
			// As SkateGM: whichever reading puts the hips near the root is the skeleton's space.
			float[] raw = bonePos(s, boneOf[HIPS], false);
			float[] composed = bonePos(s, boneOf[HIPS], true);
			rootRelative = dist(composed, rx, ry, rz) + 0.01F < dist(raw, rx, ry, rz);
		}
		double yaw = Math.toRadians(yawDeg);
		float c = (float) Math.cos(yaw), sn = (float) Math.sin(yaw);
		System.arraycopy(cur, 0, prev, 0, cur.length);
		havePrev = have;
		for (int j = 0; j < JOINTS.length; j++) {
			int b = boneOf[j];
			float[] p = b >= 0 && b < bones ? bonePos(s, b, rootRelative) : new float[] { rx, ry, rz };
			float dx = p[0] - rx, dy = p[1] - ry, dz = p[2] - rz;
			// Into the player's frame: rotate by the yaw so the player faces +Z.
			cur[j * 3] = dx * c + dz * sn;
			cur[j * 3 + 1] = dy;
			cur[j * 3 + 2] = -dx * sn + dz * c;
		}
		if (!havePrev) {
			System.arraycopy(cur, 0, prev, 0, cur.length);
		}
		have = true;
		if (DEBUG && debugCount++ % 20 == 0) {
			StringBuilder line = new StringBuilder("SatisCraftory: skate joints (player frame, m)");
			for (int j = 0; j < JOINTS.length; j++) {
				line.append(String.format(" %s=(%.3f,%.3f,%.3f)", JOINTS[j], cur[j * 3], cur[j * 3 + 1], cur[j * 3 + 2]));
			}
			dev.satiscraftory.SatisCraftory.LOG.info("{} rootRelative={} legScale={}", line, rootRelative, legScale(1F));
		}
	}

	private static float[] bonePos(SkateNative.Sim s, int bone, boolean relative) {
		float x = s.bone(bone, 12), y = s.bone(bone, 13), z = s.bone(bone, 14);
		if (!relative) {
			return new float[] { x, y, z };
		}
		// root * bone, translation part (column-major).
		return new float[] { s.root(0) * x + s.root(4) * y + s.root(8) * z + s.root(12), s.root(1) * x + s.root(5) * y + s.root(9) * z + s.root(13),
			s.root(2) * x + s.root(6) * y + s.root(10) * z + s.root(14) };
	}

	private static float dist(float[] p, float x, float y, float z) {
		return (float) Math.sqrt((p[0] - x) * (p[0] - x) + (p[1] - y) * (p[1] - y) + (p[2] - z) * (p[2] - z));
	}

	/** Joint {@code j} in the player's frame (metres), blended. */
	private static Vector3f joint(int j, float t) {
		return new Vector3f(Mth.lerp(t, prev[j * 3], cur[j * 3]), Mth.lerp(t, prev[j * 3 + 1], cur[j * 3 + 1]), Mth.lerp(t, prev[j * 3 + 2], cur[j * 3 + 2]));
	}

	private static float legScale(float t) {
		float thigh = joint(R_UPLEG, t).distance(joint(R_LEG, t)) + joint(L_UPLEG, t).distance(joint(L_LEG, t));
		float shin = joint(R_LEG, t).distance(joint(R_FOOT, t)) + joint(L_LEG, t).distance(joint(L_FOOT, t));
		float leg = (thigh + shin) * 0.5F;
		return leg > 0.2F ? STEVE_LEG / leg : 1F;
	}

	/** A point in the player's frame (metres) to model pixels (Y down, facing -Z, feet at y 24). */
	private static Vector3f model(Vector3f p, float k) {
		return new Vector3f(p.x * k * PX, 24.016F - p.y * k * PX, -p.z * k * PX);
	}

	/** A direction in the player's frame to model space. */
	private static Vector3f modelDir(Vector3f d) {
		return new Vector3f(d.x, -d.y, -d.z).normalize();
	}

	/** Poses Steve's parts (call after the model's own setupAnim). */
	public static void apply(PlayerModel model, float t) {
		if (!ready()) {
			return;
		}
		float k = legScale(t);
		Vector3f hips = model(joint(HIPS, t), k), neck = model(joint(NECK, t), k), head = model(joint(HEAD, t), k);
		Vector3f rArm = model(joint(R_ARM, t), k), rHand = model(joint(R_HAND, t), k), lArm = model(joint(L_ARM, t), k), lHand = model(joint(L_HAND, t), k);
		Vector3f rHip = model(joint(R_UPLEG, t), k), rFoot = model(joint(R_FOOT, t), k), lHip = model(joint(L_UPLEG, t), k), lFoot = model(joint(L_FOOT, t), k);
		// Legs reach the soles, not the ankles (model Y points down).
		rFoot.y += ANKLE_HEIGHT * k * PX;
		lFoot.y += ANKLE_HEIGHT * k * PX;
		// Model +X is the player's left (right parts sit at -X), so the side axis runs right -> left.
		Vector3f side = new Vector3f(lArm).sub(rArm);
		if (side.lengthSquared() < 1.0E-6F) {
			side.set(1, 0, 0);
		}
		side.normalize();

		pose(model.body, neck, new Vector3f(hips).sub(neck), side, BODY_PX);
		Vector3f up = new Vector3f(head).sub(neck);
		poseHead(model.head, neck, up.lengthSquared() > 1.0E-6F ? up.negate() : new Vector3f(0, 1, 0));
		pose(model.rightArm, rArm, new Vector3f(rHand).sub(rArm), side, ARM_PX);
		pose(model.leftArm, lArm, new Vector3f(lHand).sub(lArm), side, ARM_PX);
		pose(model.rightLeg, rHip, new Vector3f(rFoot).sub(rHip), side, LEG_PX);
		pose(model.leftLeg, lHip, new Vector3f(lFoot).sub(lHip), side, LEG_PX);
	}

	/**
	 * Pivot at {@code at}, the part's down (+Y) axis along {@code down}, its X axis toward {@code side},
	 * stretched or shortened along its length to reach the end of {@code down} (Steve's limbs don't bend,
	 * the skater's do: a bent leg is shorter hip to sole).
	 */
	private static void pose(ModelPart part, Vector3f at, Vector3f down, Vector3f side, float lengthPx) {
		Vector3f y = down.lengthSquared() > 1.0E-6F ? new Vector3f(down).normalize() : new Vector3f(0, 1, 0);
		Vector3f x = new Vector3f(side).sub(new Vector3f(y).mul(side.dot(y)));
		if (x.lengthSquared() < 1.0E-6F) {
			x.set(1, 0, 0).sub(new Vector3f(y).mul(y.x));
		}
		x.normalize();
		set(part, at, x, y, new Vector3f(x).cross(y));
		part.yScale = Mth.clamp(down.length() / lengthPx, 0.55F, 1.3F);
	}

	/** The head: its down axis along {@code down}, facing where the player goes (model -Z). */
	private static void poseHead(ModelPart part, Vector3f at, Vector3f down) {
		Vector3f y = new Vector3f(down).normalize();
		Vector3f z = new Vector3f(0, 0, 1).sub(new Vector3f(y).mul(y.z));
		if (z.lengthSquared() < 1.0E-6F) {
			z.set(0, -1, 0);
		}
		z.normalize();
		set(part, at, new Vector3f(y).cross(z), y, z);
	}

	private static void set(ModelPart part, Vector3f at, Vector3f x, Vector3f y, Vector3f z) {
		Vector3f euler = new Matrix3f(x.x, x.y, x.z, y.x, y.y, y.z, z.x, z.y, z.z).getEulerAnglesZYX(new Vector3f());
		part.x = at.x;
		part.y = at.y;
		part.z = at.z;
		part.xRot = euler.x;
		part.yRot = euler.y;
		part.zRot = euler.z;
	}

	/** The board in the player's frame: contact point (metres, at the wheels' bottom) and orientation. */
	public record Board(Vector3f position, Quaternionf rotation, float scale) {
	}

	public static Board board(float t) {
		if (!ready()) {
			return null;
		}
		Vector3f front = joint(TRUCK_F, t), back = joint(TRUCK_B, t);
		Vector3f right = new Vector3f(joint(WHEEL_RF, t)).add(joint(WHEEL_RB, t)).mul(0.5F);
		Vector3f left = new Vector3f(joint(WHEEL_LF, t)).add(joint(WHEEL_LB, t)).mul(0.5F);
		Vector3f x = new Vector3f(front).sub(back);
		Vector3f z = new Vector3f(right).sub(left);
		if (x.lengthSquared() < 1.0E-6F || z.lengthSquared() < 1.0E-6F) {
			return null;
		}
		x.normalize();
		z.sub(new Vector3f(x).mul(z.dot(x))).normalize();
		Vector3f y = new Vector3f(z).cross(x);
		Vector3f wheels = new Vector3f(right).add(left).mul(0.5F);
		Vector3f contact = wheels.sub(new Vector3f(y).mul(WHEEL_RADIUS));
		Quaternionf rotation = new Quaternionf().setFromNormalized(new Matrix3f(x.x, x.y, x.z, y.x, y.y, y.z, z.x, z.y, z.z));
		return new Board(contact, rotation, legScale(t));
	}
}
