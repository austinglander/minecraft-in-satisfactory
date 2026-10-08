#include "HostConfig.h"

#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "SatisCraftory.h"

namespace satiscraftory
{
	namespace
	{
		const TCHAR* kDefaults =
			TEXT("; SatisCraftory (Satisfactory side). Read when Minecraft mode turns on (F8).\r\n")
			TEXT("; How Satisfactory's light lands on Minecraft things:\r\n")
			TEXT(";   Albedo  - scales their colours; lower = less washed out in sunlight (1 = Minecraft's own).\r\n")
			TEXT(";   Ambient - share of their own colour added as light; higher = shadowed sides less dark\r\n")
			TEXT(";             (it glows at night too, so keep it 0 for blocks).\r\n")
			TEXT("; Albedo/Ambient: Steve and other entities. BlockAlbedo/BlockAmbient: Minecraft blocks.\r\n")
			TEXT("Albedo=0.7\r\n")
			TEXT("Ambient=0.35\r\n")
			TEXT("BlockAlbedo=0.45\r\n")
			TEXT("BlockAmbient=0.3\r\n")
			TEXT("; Light-emitting blocks: how much they glow on their own faces, and how bright the light\r\n")
			TEXT("; they cast around them is (fades to zero at their range, like Minecraft light).\r\n")
			TEXT("BlockGlow=0.5\r\n")
			TEXT("BlockLightBrightness=1.2\r\n");
	}

	FHostConfig FHostConfig::Load()
	{
		FHostConfig Config;
		const FString Path = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("SatisCraftory.ini"));
		if (!IFileManager::Get().FileExists(*Path)) {
			FFileHelper::SaveStringToFile(kDefaults, *Path);
			UE_LOG(LogSatisCraftory, Log, TEXT("config: wrote defaults to %s"), *Path);
		}
		TArray<FString> Lines;
		bool bHasBlockKeys = false;
		bool bHasLightKey = false;
		if (FFileHelper::LoadFileToStringArray(Lines, *Path)) {
			for (const FString& Raw : Lines) {
				FString Line = Raw.TrimStartAndEnd();
				if (Line.IsEmpty() || Line.StartsWith(TEXT(";")) || Line.StartsWith(TEXT("#"))) {
					continue;
				}
				FString Key, Value;
				if (!Line.Split(TEXT("="), &Key, &Value)) {
					continue;
				}
				Key.TrimStartAndEndInline();
				Value.TrimStartAndEndInline();
				if (Key.Equals(TEXT("Albedo"), ESearchCase::IgnoreCase)) {
					Config.Albedo = FMath::Clamp(FCString::Atof(*Value), 0.0f, 2.0f);
				} else if (Key.Equals(TEXT("Ambient"), ESearchCase::IgnoreCase)) {
					Config.Ambient = FMath::Clamp(FCString::Atof(*Value), 0.0f, 2.0f);
				} else if (Key.Equals(TEXT("BlockAlbedo"), ESearchCase::IgnoreCase)) {
					Config.BlockAlbedo = FMath::Clamp(FCString::Atof(*Value), 0.0f, 2.0f);
					bHasBlockKeys = true;
				} else if (Key.Equals(TEXT("BlockAmbient"), ESearchCase::IgnoreCase)) {
					Config.BlockAmbient = FMath::Clamp(FCString::Atof(*Value), 0.0f, 2.0f);
				} else if (Key.Equals(TEXT("BlockGlow"), ESearchCase::IgnoreCase)) {
					Config.BlockGlow = FMath::Clamp(FCString::Atof(*Value), 0.0f, 50.0f);
				} else if (Key.Equals(TEXT("BlockLightBrightness"), ESearchCase::IgnoreCase)) {
					Config.BlockLightBrightness = FMath::Clamp(FCString::Atof(*Value), 0.0f, 1000.0f);
					bHasLightKey = true;
				}
			}
		}
		// An ini from before block lighting existed: add its keys so they're there to tune.
		if (!bHasBlockKeys && IFileManager::Get().FileExists(*Path)) {
			FFileHelper::SaveStringToFile(TEXT("; Minecraft blocks (lit by Satisfactory; too much BlockAmbient and they glow at night)\r\nBlockAlbedo=0.45\r\nBlockAmbient=0.3\r\n"),
				*Path, FFileHelper::EEncodingOptions::AutoDetect, &IFileManager::Get(), FILEWRITE_Append);
		}
		if (!bHasLightKey && IFileManager::Get().FileExists(*Path)) {
			FFileHelper::SaveStringToFile(TEXT("; Light-emitting blocks: glow on their own faces, and brightness of the light they cast\r\n; (BlockLightCandelas above is no longer used)\r\nBlockGlow=0.5\r\nBlockLightBrightness=1.2\r\n"),
				*Path, FFileHelper::EEncodingOptions::AutoDetect, &IFileManager::Get(), FILEWRITE_Append);
		}
		return Config;
	}
}
