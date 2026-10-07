package dev.satiscraftory;

/** Whether the local player is sliding (set by the client's Slide; read by PlayerEdgeMixin). */
public final class SlideState {
	public static volatile boolean sliding;

	private SlideState() {
	}
}
