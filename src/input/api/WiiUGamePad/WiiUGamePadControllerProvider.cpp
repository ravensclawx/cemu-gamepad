#include "input/api/WiiUGamePad/WiiUGamePadControllerProvider.h"
#include "input/api/WiiUGamePad/WiiUGamePadController.h"
#include "input/api/WiiUGamePad/WiiUGamePadLink.h"
#include "input/InputManager.h"

WiiUGamePadControllerProvider::WiiUGamePadControllerProvider()
{
	WiiUGamePadLink::instance().Start();
	m_watchThread = std::thread(&WiiUGamePadControllerProvider::WatchThread, this);
}

WiiUGamePadControllerProvider::~WiiUGamePadControllerProvider()
{
	m_quit = true;
	if (m_watchThread.joinable())
		m_watchThread.join();
	WiiUGamePadLink::instance().Shutdown();
}

std::vector<std::shared_ptr<ControllerBase>> WiiUGamePadControllerProvider::get_controllers()
{
	return {std::make_shared<WiiUGamePadController>()};
}

// a GamePad has just connected: it is the emulated GamePad's, unless the input settings already have it
void WiiUGamePadControllerProvider::WatchThread()
{
	SetThreadName("WiiUGamePadWatch");
	uint32 handled = 0;
	while (!m_quit)
	{
		auto& link = WiiUGamePadLink::instance();
		if (link.IsConnected() && link.GetConnectionCount() != handled)
		{
			handled = link.GetConnectionCount();
			try
			{
				AttachToFirstGamePad();
			} catch (const std::exception& ex)
			{
				cemuLog_log(LogType::Force, "Wii U GamePad: can't set it up as the GamePad: {}", ex.what());
			}
		}
		std::this_thread::sleep_for(std::chrono::milliseconds(250));
	}
}

void WiiUGamePadControllerProvider::AttachToFirstGamePad()
{
	auto& manager = InputManager::instance();
	EmulatedControllerPtr gamepad = manager.get_vpad_controller(0);
	if (!gamepad)
	{
		// no emulated GamePad yet: one, at the first free player
		for (size_t i = 0; i < InputManager::kMaxController && !gamepad; ++i)
		{
			if (!manager.get_controller(i))
				gamepad = manager.set_controller(i, EmulatedController::Type::VPAD);
		}
		if (!gamepad)
			return;
	}
	for (const auto& c : gamepad->get_controllers())
	{
		if (c->api() == InputAPI::WiiUGamePad)
			return; // (set up already: the input settings decide)
	}
	auto controller = std::make_shared<WiiUGamePadController>();
	gamepad->add_controller(controller);
	gamepad->set_default_mapping(controller); // (the buttons another controller has already keep it)
	cemuLog_log(LogType::Force, "Wii U GamePad: is now player {}'s GamePad", gamepad->player_index() + 1);
}
