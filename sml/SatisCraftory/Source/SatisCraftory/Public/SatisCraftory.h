#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Modules/ModuleManager.h"

DECLARE_LOG_CATEGORY_EXTERN(LogSatisCraftory, Log, All);

class FSatisCraftoryModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;

private:
	bool Tick(float DeltaSeconds);

	FTSTicker::FDelegateHandle TickHandle;
	TSharedPtr<class IInputProcessor> InputProcessor;
};
