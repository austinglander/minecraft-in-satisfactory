//! Headless check of the skate library against the owner's converted Skate 3 data:
//!
//!     skate-probe <data folder (holding assets/)>
//!
//! Builds a flat test world (floor, a 15° ramp, a 0.5 m ledge with a rail along its top edge), puts the
//! skater on it, then pushes, ollies and steers while printing position, velocity and state, so the
//! data, the coordinate conventions and the controls can be checked without Minecraft.

use satis_skate::*;

const A: u16 = 0x1000; // push
const BONES: usize = 256;

fn quad(t: &mut Vec<f32>, a: [f32; 3], b: [f32; 3], c: [f32; 3], d: [f32; 3]) {
	for p in [a, b, c, a, c, d] {
		t.extend_from_slice(&p);
	}
}

fn state(p: &SkPose) -> String {
	let n = p.state.iter().position(|&b| b == 0).unwrap_or(p.state.len());
	String::from_utf8_lossy(&p.state[..n]).into_owned()
}

fn error() -> String {
	let mut buf = vec![0u8; 4096];
	let n = unsafe { sk_last_error(buf.as_mut_ptr(), buf.len() as u32) } as usize;
	String::from_utf8_lossy(&buf[..n.min(buf.len())]).into_owned()
}

fn print(label: &str, p: &SkPose) {
	let r = &p.root;
	let v = &p.velocity;
	println!(
		"{label:>10} tick {:5} pos ({:7.2} {:6.2} {:7.2}) vel ({:6.2} {:6.2} {:6.2}) |v| {:5.2} m/s  {}",
		p.tick, r[12], r[13], r[14], v[0], v[1], v[2], (v[0] * v[0] + v[2] * v[2]).sqrt(), state(p)
	);
}

fn main() {
	let root = std::env::args().nth(1).expect("usage: skate-probe <data folder>");
	let mut tris = Vec::new();
	// Floor 200 x 200 m in 4 m tiles at y = 0.
	for i in -25..25 {
		for k in -25..25 {
			let (x0, z0, x1, z1) = (i as f32 * 4.0, k as f32 * 4.0, i as f32 * 4.0 + 4.0, k as f32 * 4.0 + 4.0);
			quad(&mut tris, [x0, 0.0, z0], [x0, 0.0, z1], [x1, 0.0, z1], [x1, 0.0, z0]);
		}
	}
	// Ramp rising toward +X from x = 20 to 30 (15 degrees), z -5..5.
	let h = 10.0 * 15f32.to_radians().tan();
	quad(&mut tris, [20.0, 0.0, -5.0], [20.0, 0.0, 5.0], [30.0, h, 5.0], [30.0, h, -5.0]);
	// Ledge: 0.5 m box along +Z at x = -6..-5, z 10..30; its top inner edge is a rail.
	let (lx0, lx1, ly, lz0, lz1) = (-6.0, -5.0, 0.5, 10.0, 30.0);
	quad(&mut tris, [lx0, ly, lz0], [lx0, ly, lz1], [lx1, ly, lz1], [lx1, ly, lz0]);
	quad(&mut tris, [lx1, 0.0, lz0], [lx1, ly, lz0], [lx1, ly, lz1], [lx1, 0.0, lz1]);
	quad(&mut tris, [lx0, 0.0, lz1], [lx0, ly, lz1], [lx0, ly, lz0], [lx0, 0.0, lz0]);
	let rail = [lx1, ly, lz0, lx1, ly, lz1];
	let rail_len = [2u32];
	let spawn = [0.0f32, 0.0, 0.0];
	println!("world: {} triangles, 1 rail", tris.len() / 9);

	let t0 = std::time::Instant::now();
	let sim = unsafe {
		sk_create(root.as_ptr(), root.len(), tris.as_ptr(), (tris.len() / 9) as u32, rail.as_ptr(), rail_len.as_ptr(), 1, spawn.as_ptr(), 0.0)
	};
	if sim.is_null() {
		eprintln!("sk_create failed: {}", error());
		std::process::exit(1);
	}
	println!("created in {} ms, period {:.4} s", t0.elapsed().as_millis(), unsafe { sk_period(sim) });

	let mut pose: SkPose = unsafe { std::mem::zeroed() };
	let mut bones = vec![0f32; BONES * 16];
	if unsafe { sk_activate(sim, spawn.as_ptr(), 0.0, &mut pose, bones.as_mut_ptr(), BONES as u32) } < 0 {
		eprintln!("sk_activate failed: {}", error());
		std::process::exit(1);
	}
	print("activated", &pose);
	println!("bones: {}", pose.bone_count);
	let mut names = Vec::new();
	for i in 0..pose.bone_count {
		let mut buf = [0u8; 128];
		let n = unsafe { sk_bone_name(sim, i, buf.as_mut_ptr(), buf.len() as u32) };
		names.push(String::from_utf8_lossy(&buf[..n.max(0) as usize]).into_owned());
	}
	println!("  {}", names.join(", "));

	let mut run = |label: &str, ticks: u32, every: u32, c: &dyn Fn(u32) -> SkControls| {
		for i in 0..ticks {
			let controls = c(i);
			if unsafe { sk_tick(sim, &controls, &mut pose, bones.as_mut_ptr(), BONES as u32) } < 0 {
				println!("{label}: tick {i} failed: {}", error());
				return;
			}
			if every > 0 && (i % every == 0 || i + 1 == ticks) {
				print(label, &pose);
			}
		}
	};
	run("idle", 60, 30, &|_| SkControls::default());
	// Push: tap A for 8 ticks every 40.
	run("push", 240, 20, &|i| SkControls { buttons: if i % 40 < 8 { A } else { 0 }, ..Default::default() });
	// Ollie: right stick down for 6 ticks, then up for 4.
	run("ollie", 50, 2, &|i| SkControls {
		right_y: if i < 6 { -32767 } else if i < 10 { 32767 } else { 0 },
		..Default::default()
	});
	run("roll", 60, 30, &|_| SkControls::default());
	run("steer L", 60, 15, &|_| SkControls { left_x: -32767, ..Default::default() });
	run("steer R", 60, 15, &|_| SkControls { left_x: 32767, ..Default::default() });
	unsafe { sk_destroy(sim) };
}
