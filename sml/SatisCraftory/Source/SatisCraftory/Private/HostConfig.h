#pragma once

#include "CoreMinimal.h"

namespace satiscraftory
{
	// %LOCALAPPDATA%\FactoryGame\Saved\SatisCraftory.ini: tunables that shouldn't need a rebuild
	// (written with defaults the first time; read at startup and whenever Minecraft mode turns on).
	struct FHostConfig
	{
		// Steve (and other Minecraft entities): flatter, Minecraft-like shading.
		float Albedo = 0.7f;    // scales colours (1 = as Minecraft has them)
		float Ambient = 0.35f;  // share of their own colour added as light (0 = Satisfactory's light only)
		// Minecraft blocks: world objects, lit by Satisfactory (its global illumination is the ambient).
		float BlockAlbedo = 0.6f;
		float BlockAmbient = 0.0f;
		// How strongly light-emitting blocks glow on their own faces (0 = not at all).
		float BlockGlow = 1.0f;
		// Brightness of the light a level-15 Minecraft emitter casts around it (unitless; fades to zero
		// at its range like Minecraft light).
		float BlockLightBrightness = 2.0f;

		static FHostConfig Load();
	};
}
