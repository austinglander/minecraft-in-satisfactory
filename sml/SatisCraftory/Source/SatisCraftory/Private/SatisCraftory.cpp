#include "SatisCraftory.h"

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "Collision.h"
#include "FGCharacterPlayer.h"
#include "InputBridge.h"
#include "Link.h"
#include "Overlay.h"
#include "PioneerPuppet.h"

DEFINE_LOG_CATEGORY(LogSatisCraftory);

#define LOCTEXT_NAMESPACE "FSatisCraftoryModule"

namespace
{
	UWorld* FindGameWorld()
	{
		if (!GEngine) {
			return nullptr;
		}
		for (const FWorldContext& Context : GEngine->GetWorldContexts()) {
			if ((Context.WorldType == EWorldType::Game || Context.WorldType == EWorldType::PIE) && Context.World()) {
				return Context.World();
			}
		}
		return nullptr;
	}
}

void FSatisCraftoryModule::StartupModule()
{
	if (IsRunningDedicatedServer() || GIsEditor) {
		return;  // the passthrough only makes sense in the game client
	}
	satiscraftory::FLink::Get().Create();
	satiscraftory::FCollision::Get().Start();
	TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this, &FSatisCraftoryModule::Tick));
	UE_LOG(LogSatisCraftory, Log, TEXT("SatisCraftory loaded (protocol v%u)"), satiscraftory::proto::kVersion);
}

void FSatisCraftoryModule::ShutdownModule()
{
	if (TickHandle.IsValid()) {
		FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
	}
	if (InputProcessor.IsValid() && FSlateApplication::IsInitialized()) {
		FSlateApplication::Get().UnregisterInputPreProcessor(InputProcessor);
	}
	satiscraftory::FOverlay::Get().Shutdown();
	satiscraftory::FCollision::Get().Stop();
	satiscraftory::FLink::Get().Destroy();
}

bool FSatisCraftoryModule::Tick(float DeltaSeconds)
{
	// Slate may come up after this module loads; register as soon as it exists.
	if (!InputProcessor.IsValid() && FSlateApplication::IsInitialized()) {
		InputProcessor = MakeShared<satiscraftory::FInputBridge>();
		FSlateApplication::Get().RegisterInputPreProcessor(InputProcessor, 0);
		UE_LOG(LogSatisCraftory, Log, TEXT("input bridge registered (F8 toggles Minecraft mode)"));
	}
	satiscraftory::FLink::Get().Heartbeat();
	UWorld* World = FindGameWorld();
	auto& Puppet = satiscraftory::FPioneerPuppet::Get();
	Puppet.Tick(World);
	// Satisfactory's shape around the player, for Minecraft's physics (only while someone listens).
	if (Puppet.Pioneer() && satiscraftory::FLink::Get().McAlive()) {
		satiscraftory::FCollision::Get().Update(World, Puppet.Pioneer(), Puppet.PlayerMc());
	}
	return true;
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FSatisCraftoryModule, SatisCraftory)
