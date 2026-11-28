#pragma once

#include "input/api/ControllerProvider.h"

#ifndef HAS_WIIU_GAMEPAD
#define HAS_WIIU_GAMEPAD 1
#endif

// The real Wii U GamePad (WiiUGamePadLink): one controller, there whether or not a GamePad is connected yet, so it can
// be chosen in the input settings before one is. When a GamePad connects and the first GamePad (player 1) has no
// Wii U GamePad among its controllers, it is added there with its default mapping: it works without any setting up.
class WiiUGamePadControllerProvider : public ControllerProviderBase
{
	friend class WiiUGamePadController;

  public:
	inline static InputAPI::Type kAPIType = InputAPI::WiiUGamePad;

	WiiUGamePadControllerProvider();
	~WiiUGamePadControllerProvider() override;

	InputAPI::Type api() const override
	{
		return kAPIType;
	}
	std::vector<std::shared_ptr<ControllerBase>> get_controllers() override;

  private:
	void WatchThread();
	void AttachToFirstGamePad();

	std::thread m_watchThread;
	std::atomic<bool> m_quit{false};
};
