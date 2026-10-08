package dev.satiscraftory.skate;

/**
 * Skate mode state shared with the server side (same JVM in singleplayer): whether the local player
 * is skating, and what using the skateboard does on the client (set by the client's SkateMode).
 */
public final class SkateState {
	public static volatile boolean skating;
	public static volatile Runnable clientUse = () -> {
	};

	private SkateState() {
	}
}
