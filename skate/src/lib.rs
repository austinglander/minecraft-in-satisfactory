//! The Skate 3 simulation behind a C interface, for the Minecraft mod (Java's foreign function API).
//!
//! One `Sim` is one skater on one collision world (triangles + grind rails, skate space: metres,
//! Y up, as Minecraft). Every call catches panics; failures return a negative value or null, with
//! the message in `sk_last_error`. Not thread-safe per `Sim`: call one at a time.

use skate_host::bridge::{Controls, Session};
use std::cell::RefCell;
use std::panic::{AssertUnwindSafe, catch_unwind};
use std::path::PathBuf;

thread_local! {
	static LAST_ERROR: RefCell<String> = const { RefCell::new(String::new()) };
}

fn set_error(message: impl Into<String>) {
	LAST_ERROR.with(|e| *e.borrow_mut() = message.into());
}

/// Runs `f`, turning an `Err` or a panic into `fallback` and the last error.
fn guarded<T>(fallback: T, f: impl FnOnce() -> Result<T, String>) -> T {
	match catch_unwind(AssertUnwindSafe(f)) {
		Ok(Ok(value)) => value,
		Ok(Err(message)) => {
			set_error(message);
			fallback
		}
		Err(panic) => {
			let message = panic
				.downcast_ref::<String>()
				.cloned()
				.or_else(|| panic.downcast_ref::<&str>().map(|s| (*s).to_owned()))
				.unwrap_or_else(|| "panic".to_owned());
			set_error(format!("panic: {message}"));
			fallback
		}
	}
}

/// Pad state for one tick, as an Xbox 360 pad: XInput button bits, triggers 0-255, sticks -32768..32767.
#[repr(C)]
#[derive(Clone, Copy, Default)]
pub struct SkControls {
	pub buttons: u16,
	pub left_trigger: u8,
	pub right_trigger: u8,
	pub left_x: i16,
	pub left_y: i16,
	pub right_x: i16,
	pub right_y: i16,
}

/// The skater after the latest tick. Matrices are column-major 4x4.
#[repr(C)]
pub struct SkPose {
	pub root: [f32; 16],
	pub velocity: [f32; 3],
	pub camera_position: [f32; 3],
	/// Camera axes as columns (x, y, z).
	pub camera_basis: [f32; 9],
	pub camera_fov_degrees: f32,
	pub has_camera: u32,
	pub bone_count: u32,
	pub tick: u64,
	/// The player state's name (NUL-terminated, cut to fit).
	pub state: [u8; 64],
}

/// The scoring HUD's view: the trick just done, the line in progress, the session total.
#[repr(C)]
pub struct SkScore {
	pub sequence: f32,
	pub line: f32,
	pub total: f32,
	pub multiplier: f32,
	pub line_time: f32,
	/// bit 0 clean, bit 1 sketchy
	pub flags: u32,
	/// The trick's display name (NUL-terminated, cut to fit).
	pub trick: [u8; 64],
}

pub struct Sim {
	session: Session,
	accumulated: f32,
	bone_names: Vec<String>,
}

unsafe fn utf8_path(ptr: *const u8, len: usize) -> Result<PathBuf, String> {
	if ptr.is_null() {
		return Err("null path".into());
	}
	let bytes = unsafe { std::slice::from_raw_parts(ptr, len) };
	std::str::from_utf8(bytes).map(PathBuf::from).map_err(|e| e.to_string())
}

/// Triangles, minus degenerate ones: a zero-area or non-finite triangle has no normal, and one in the
/// world turns the board's contact solve into NaN (owner test R03.9).
unsafe fn triangles(ptr: *const f32, count: u32) -> Vec<[[f32; 3]; 3]> {
	if ptr.is_null() || count == 0 {
		return Vec::new();
	}
	let v = unsafe { std::slice::from_raw_parts(ptr, count as usize * 9) };
	v.chunks_exact(9)
		.filter(|t| {
			if !t.iter().all(|c| c.is_finite()) {
				return false;
			}
			let (ux, uy, uz) = (t[3] - t[0], t[4] - t[1], t[5] - t[2]);
			let (vx, vy, vz) = (t[6] - t[0], t[7] - t[1], t[8] - t[2]);
			let (nx, ny, nz) = (uy * vz - uz * vy, uz * vx - ux * vz, ux * vy - uy * vx);
			// Twice the area, against the longest edge: drops slivers as well as points and lines.
			let area2 = (nx * nx + ny * ny + nz * nz).sqrt();
			let longest = (ux * ux + uy * uy + uz * uz).max(vx * vx + vy * vy + vz * vz).max((t[6] - t[3]).powi(2) + (t[7] - t[4]).powi(2) + (t[8] - t[5]).powi(2)).sqrt();
			area2 > 1.0e-6 && area2 > 1.0e-4 * longest
		})
		.map(|t| [[t[0], t[1], t[2]], [t[3], t[4], t[5]], [t[6], t[7], t[8]]])
		.collect()
}

/// Rails as polylines: `points` holds every rail's points (xyz) back to back, `lengths` each rail's point count.
unsafe fn rails(points: *const f32, lengths: *const u32, count: u32) -> Vec<Vec<[f32; 3]>> {
	if points.is_null() || lengths.is_null() || count == 0 {
		return Vec::new();
	}
	let lengths = unsafe { std::slice::from_raw_parts(lengths, count as usize) };
	let total: usize = lengths.iter().map(|&n| n as usize).sum();
	let v = unsafe { std::slice::from_raw_parts(points, total * 3) };
	let mut out = Vec::with_capacity(lengths.len());
	let mut at = 0;
	for &n in lengths {
		out.push(v[at * 3..(at + n as usize) * 3].chunks_exact(3).map(|p| [p[0], p[1], p[2]]).collect());
		at += n as usize;
	}
	out
}

fn write_pose(sim: &Sim, out: *mut SkPose, bones: *mut f32, bone_capacity: u32) {
	let pose = sim.session.pose();
	if let Some(out) = unsafe { out.as_mut() } {
		out.root = pose.root.to_cols_array();
		out.velocity = pose.velocity.to_array();
		match pose.camera {
			Some((position, basis, fov)) => {
				out.camera_position = position.to_array();
				out.camera_basis = basis.to_cols_array();
				out.camera_fov_degrees = fov;
				out.has_camera = 1;
			}
			None => out.has_camera = 0,
		}
		out.bone_count = pose.bones.len() as u32;
		out.tick = pose.tick;
		out.state = [0; 64];
		let name = pose.state.as_bytes();
		let n = name.len().min(63);
		out.state[..n].copy_from_slice(&name[..n]);
	}
	if !bones.is_null() {
		let n = pose.bones.len().min(bone_capacity as usize);
		let dst = unsafe { std::slice::from_raw_parts_mut(bones, n * 16) };
		for (i, m) in pose.bones.iter().take(n).enumerate() {
			dst[i * 16..i * 16 + 16].copy_from_slice(&m.to_cols_array());
		}
	}
}

/// Copies the last error into `buffer` (UTF-8, not terminated); returns its full length.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn sk_last_error(buffer: *mut u8, capacity: u32) -> u32 {
	LAST_ERROR.with(|e| {
		let e = e.borrow();
		if !buffer.is_null() {
			let n = e.len().min(capacity as usize);
			unsafe { std::ptr::copy_nonoverlapping(e.as_ptr(), buffer, n) };
		}
		e.len() as u32
	})
}

/// Loads the animation banks ahead of `sk_create` (slow; any thread). 0 or -1.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn sk_preload(root: *const u8, root_len: usize) -> i32 {
	guarded(-1, || {
		let root = unsafe { utf8_path(root, root_len)? };
		Session::preload(&root).map(|_| 0)
	})
}

/// A skater on the given world, from the converted data folder `root` (its `assets`). Null on failure.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn sk_create(
	root: *const u8,
	root_len: usize,
	tris: *const f32,
	tri_count: u32,
	rail_points: *const f32,
	rail_lengths: *const u32,
	rail_count: u32,
	spawn: *const f32,
	heading: f32,
) -> *mut Sim {
	guarded(std::ptr::null_mut(), || {
		let root = unsafe { utf8_path(root, root_len)? };
		let spawn = unsafe { spawn.as_ref().map(|_| *(spawn as *const [f32; 3])) }.unwrap_or([0.0; 3]);
		let session = Session::new(&root, unsafe { triangles(tris, tri_count) }, unsafe { rails(rail_points, rail_lengths, rail_count) }, spawn, heading)?;
		let bone_names = session.pose().names;
		Ok(Box::into_raw(Box::new(Sim { session, accumulated: 0.0, bone_names })))
	})
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn sk_destroy(sim: *mut Sim) {
	if !sim.is_null() {
		let _ = catch_unwind(AssertUnwindSafe(|| drop(unsafe { Box::from_raw(sim) })));
	}
}

/// Seconds per simulation tick (Skate 3 runs at 60 Hz).
#[unsafe(no_mangle)]
pub unsafe extern "C" fn sk_period(sim: *mut Sim) -> f32 {
	unsafe { sim.as_ref() }.map(|s| s.session.period()).unwrap_or(0.0)
}

/// Puts the skater on the board at `spawn` facing `heading` (radians about Y). 0 or -1.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn sk_activate(sim: *mut Sim, spawn: *const f32, heading: f32, out: *mut SkPose, bones: *mut f32, bone_capacity: u32) -> i32 {
	guarded(-1, || {
		let sim = unsafe { sim.as_mut() }.ok_or("null sim")?;
		let spawn = unsafe { (spawn as *const [f32; 3]).as_ref() }.copied().ok_or("null spawn")?;
		sim.accumulated = 0.0;
		sim.session.activate(spawn, heading)?;
		write_pose(sim, out, bones, bone_capacity);
		Ok(0)
	})
}

/// Runs as many ticks as `dt` seconds of real time allow (at most 150 ms worth), all with `controls`.
/// Returns the number of ticks run (the pose is written only if > 0), or -1.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn sk_step(sim: *mut Sim, dt: f32, controls: *const SkControls, out: *mut SkPose, bones: *mut f32, bone_capacity: u32) -> i32 {
	guarded(-1, || {
		let sim = unsafe { sim.as_mut() }.ok_or("null sim")?;
		let c = unsafe { controls.as_ref() }.copied().unwrap_or_default();
		let controls = Controls { buttons: c.buttons, triggers: [c.left_trigger, c.right_trigger], left: [c.left_x, c.left_y], right: [c.right_x, c.right_y] };
		sim.accumulated = (sim.accumulated + dt.max(0.0)).min(0.15);
		let period = sim.session.period();
		let mut ticks = 0;
		while sim.accumulated >= period {
			sim.accumulated -= period;
			if let Err(e) = sim.session.tick(controls) {
				sim.session.recover_after_error();
				sim.accumulated = 0.0;
				return Err(e);
			}
			ticks += 1;
		}
		if ticks > 0 {
			write_pose(sim, out, bones, bone_capacity);
		}
		Ok(ticks)
	})
}

/// Exactly one tick with `controls` (tests). 1 or -1.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn sk_tick(sim: *mut Sim, controls: *const SkControls, out: *mut SkPose, bones: *mut f32, bone_capacity: u32) -> i32 {
	let period = unsafe { sk_period(sim) };
	unsafe {
		if let Some(s) = sim.as_mut() {
			s.accumulated = 0.0;
		}
		sk_step(sim, period, controls, out, bones, bone_capacity)
	}
}

/// Replaces the collision world (built on this thread for now). 0 or -1.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn sk_set_world(sim: *mut Sim, tris: *const f32, tri_count: u32, rail_points: *const f32, rail_lengths: *const u32, rail_count: u32) -> i32 {
	guarded(-1, || {
		let sim = unsafe { sim.as_mut() }.ok_or("null sim")?;
		let prepared = sim.session.collision_builder().build(unsafe { triangles(tris, tri_count) }, unsafe { rails(rail_points, rail_lengths, rail_count) })?;
		sim.session.install_collision(prepared)?;
		Ok(0)
	})
}

/// A collision builder for this skater's world (Copy, usable from any thread). Free with sk_builder_free.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn sk_builder(sim: *mut Sim) -> *mut skate_host::bridge::CollisionBuilder {
	guarded(std::ptr::null_mut(), || {
		let sim = unsafe { sim.as_ref() }.ok_or("null sim")?;
		Ok(Box::into_raw(Box::new(sim.session.collision_builder())))
	})
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn sk_builder_free(builder: *mut skate_host::bridge::CollisionBuilder) {
	if !builder.is_null() {
		drop(unsafe { Box::from_raw(builder) });
	}
}

/// Builds a world off the simulation's thread (the slow part of a world change). Null on failure.
/// Install it with sk_world_install (on the simulation's thread) or free it with sk_world_free.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn sk_world_build(
	builder: *const skate_host::bridge::CollisionBuilder,
	tris: *const f32,
	tri_count: u32,
	rail_points: *const f32,
	rail_lengths: *const u32,
	rail_count: u32,
) -> *mut skate_host::bridge::PreparedCollision {
	guarded(std::ptr::null_mut(), || {
		let builder = unsafe { builder.as_ref() }.ok_or("null builder")?;
		let prepared = builder.build(unsafe { triangles(tris, tri_count) }, unsafe { rails(rail_points, rail_lengths, rail_count) })?;
		Ok(Box::into_raw(Box::new(prepared)))
	})
}

/// Swaps a built world in (consumes it). 0 or -1.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn sk_world_install(sim: *mut Sim, prepared: *mut skate_host::bridge::PreparedCollision) -> i32 {
	guarded(-1, || {
		let sim = unsafe { sim.as_mut() }.ok_or("null sim")?;
		if prepared.is_null() {
			return Err("null world".into());
		}
		let prepared = unsafe { Box::from_raw(prepared) };
		sim.session.install_collision(*prepared)?;
		Ok(0)
	})
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn sk_world_free(prepared: *mut skate_host::bridge::PreparedCollision) {
	if !prepared.is_null() {
		let _ = catch_unwind(AssertUnwindSafe(|| drop(unsafe { Box::from_raw(prepared) })));
	}
}

/// Bone `index`'s name into `buffer` (UTF-8, not terminated); returns its full length, or -1.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn sk_bone_name(sim: *mut Sim, index: u32, buffer: *mut u8, capacity: u32) -> i32 {
	let Some(sim) = (unsafe { sim.as_ref() }) else { return -1 };
	let Some(name) = sim.bone_names.get(index as usize) else { return -1 };
	if !buffer.is_null() {
		let n = name.len().min(capacity as usize);
		unsafe { std::ptr::copy_nonoverlapping(name.as_ptr(), buffer, n) };
	}
	name.len() as i32
}

/// The scoring view after the latest tick. 0 or -1.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn sk_score(sim: *mut Sim, out: *mut SkScore) -> i32 {
	guarded(-1, || {
		let sim = unsafe { sim.as_ref() }.ok_or("null sim")?;
		let out = unsafe { out.as_mut() }.ok_or("null out")?;
		let v = sim.session.scoring();
		out.sequence = v.sequence_score;
		out.line = v.line_score;
		out.total = v.total_score;
		out.multiplier = v.multiplier;
		out.line_time = v.line_time;
		out.flags = u32::from(v.clean) | (u32::from(v.sketchy) << 1);
		out.trick = [0; 64];
		let n = v.trick_name.len().min(63);
		out.trick[..n].copy_from_slice(&v.trick_name.as_bytes()[..n]);
		Ok(0)
	})
}
