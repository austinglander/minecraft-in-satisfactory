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
		""";

	public static double jumpStrength = 0.60;
	public static double sprintBoost = 0.5;

	private SatisConfig() {
	}

	public static void load() {
		Path file = FabricLoader.getInstance().getConfigDir().resolve("satiscraftory.properties");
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
		} catch (IOException | NumberFormatException e) {
			SatisCraftory.LOG.warn("SatisCraftory: couldn't read {}; using defaults", file, e);
		}
		SatisCraftory.LOG.info("SatisCraftory: config loaded (jumpStrength {}, sprintBoost {})", jumpStrength, sprintBoost);
	}
}
