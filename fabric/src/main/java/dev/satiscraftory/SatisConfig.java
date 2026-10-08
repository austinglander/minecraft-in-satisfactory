package dev.satiscraftory;

import java.io.IOException;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.Properties;
import net.fabricmc.loader.api.FabricLoader;

/** config/satiscraftory.properties: tunables that shouldn't need a rebuild. Written with defaults the first time. */
public final class SatisConfig {
	private static final String DEFAULTS = """
		# SatisCraftory
		# Minecraft's jump strength attribute (vanilla 0.42 = 1.25 blocks). 0.60 jumps ~2.4 blocks, clearing
		# Satisfactory's 2 m foundations (DESIGN.md D11).
		jumpStrength=0.60
		# Extra speed while sprinting, on top of Minecraft's own +30% (0.5 = +50%: sprint ~1.95x walking),
		# closer to Satisfactory's sprint (DESIGN.md D12).
		sprintBoost=0.5
		# Your skin: any Minecraft username (looked up through Mojang's skin service). Changes apply within
		# a few seconds, no restart needed. Empty: Minecraft's default skin.
		skin=TreesOne
		# Slide (crouch while running, like Satisfactory's): starting speed in m/s (Minecraft's sprint is 5.6,
		# SatisCraftory's ~8.4); 0 turns sliding off. A slide that's already faster keeps its speed.
		slideSpeed=11
		# Fraction of its speed a slide keeps per second on flat ground (1 = never slows down).
		slideDecay=0.5
		# How strongly slopes speed slides up going down (and slow them going up); 0 = slopes don't matter.
		slideSlope=1.0
		# Skate 3 mode (DESIGN.md §16): the skate library and your converted Skate 3 data (its assets folder).
		skateLibrary=../../skate/target/release/satis_skate.dll
		skateData=C:/SatisDev/skate3/assets
		# How far a mouse movement pushes the virtual Flick-It stick (higher = smaller movements do tricks).
		skateMouseSensitivity=1.0
		""";

	public static double jumpStrength = 0.60;
	public static double sprintBoost = 0.5;
	public static String skin = "TreesOne";
	public static double slideSpeed = 11.0;
	public static double slideDecay = 0.5;
	public static double slideSlope = 1.0;
	public static String skateLibrary = "../../skate/target/release/satis_skate.dll";
	public static String skateData = "C:/SatisDev/skate3/assets";
	public static double skateMouseSensitivity = 1.0;
	private static long loadedModified;

	private SatisConfig() {
	}

	private static Path file() {
		return FabricLoader.getInstance().getConfigDir().resolve("satiscraftory.properties");
	}

	/** Reloads the file if it changed since the last load; true if it did. */
	public static boolean reloadIfChanged() {
		try {
			long modified = Files.getLastModifiedTime(file()).toMillis();
			if (modified != loadedModified) {
				load();
				return true;
			}
		} catch (IOException e) {
			// not there (yet): keep what we have
		}
		return false;
	}

	/** Appends settings to a file written before they existed, so they're there to change. */
	private static void addMissing(Path file, Properties props, String key, String comment, String lines) throws IOException {
		if (props.getProperty(key) == null) {
			Files.writeString(file, comment + "\n" + lines + "\n", java.nio.file.StandardOpenOption.APPEND);
		}
	}

	public static void load() {
		Path file = file();
		Properties props = new Properties();
		try {
			if (!Files.exists(file)) {
				Files.createDirectories(file.getParent());
				Files.writeString(file, DEFAULTS);
			}
			try (var in = Files.newBufferedReader(file)) {
				props.load(in);
			}
			jumpStrength = Double.parseDouble(props.getProperty("jumpStrength", "0.60").trim());
			sprintBoost = Double.parseDouble(props.getProperty("sprintBoost", "0.5").trim());
			if (props.getProperty("skin") == null) {
				// A file from before skins existed: add the setting so it's there to change.
				Files.writeString(file, "# Your skin: any Minecraft username (Mojang's skin service). Empty: Minecraft's default skin.\nskin=TreesOne\n",
					java.nio.file.StandardOpenOption.APPEND);
			}
			skin = props.getProperty("skin", "TreesOne").trim();
			if (props.getProperty("slideSpeed") == null) {
				Files.writeString(file, "# Slide (crouch while running): start speed m/s (0 = off), fraction kept per second, slope strength.\nslideSpeed=11\nslideDecay=0.5\nslideSlope=1.0\n",
					java.nio.file.StandardOpenOption.APPEND);
			}
			slideSpeed = Double.parseDouble(props.getProperty("slideSpeed", "11").trim());
			slideDecay = Double.parseDouble(props.getProperty("slideDecay", "0.5").trim());
			slideSlope = Double.parseDouble(props.getProperty("slideSlope", "1.0").trim());
			addMissing(file, props, "skateLibrary", "# Skate 3 mode: the skate library, your converted Skate 3 data, Flick-It mouse sensitivity.",
				"skateLibrary=../../skate/target/release/satis_skate.dll\nskateData=C:/SatisDev/skate3/assets\nskateMouseSensitivity=1.0");
			skateLibrary = props.getProperty("skateLibrary", skateLibrary).trim();
			skateData = props.getProperty("skateData", skateData).trim();
			skateMouseSensitivity = Double.parseDouble(props.getProperty("skateMouseSensitivity", "1.0").trim());
			loadedModified = Files.getLastModifiedTime(file).toMillis();
		} catch (IOException | NumberFormatException e) {
			SatisCraftory.LOG.warn("SatisCraftory: couldn't read {}; using defaults", file, e);
		}
		SatisCraftory.LOG.info("SatisCraftory: config loaded (jumpStrength {}, sprintBoost {}, skin '{}', slide {} m/s, {}/s, slope {})", jumpStrength, sprintBoost, skin, slideSpeed, slideDecay, slideSlope);
	}
}
