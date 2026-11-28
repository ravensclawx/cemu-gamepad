#include "input/api/WiiUGamePad/WiiUGamePadController.h"
#include "input/api/WiiUGamePad/WiiUGamePadLink.h"

#include <wupstream.h>

namespace
{
	struct ButtonMap
	{
		uint32 pad;
		uint64 button;
	};
	constexpr ButtonMap kButtons[] = {
		{WUPSTREAM_A, kButton0},
		{WUPSTREAM_B, kButton1},
		{WUPSTREAM_X, kButton2},
		{WUPSTREAM_Y, kButton3},
		{WUPSTREAM_L, kButton4},
		{WUPSTREAM_R, kButton5},
		{WUPSTREAM_PLUS, kButton6},
		{WUPSTREAM_MINUS, kButton7},
		{WUPSTREAM_HOME, kButton8},
		{WUPSTREAM_L3, kButton9},
		{WUPSTREAM_R3, kButton10},
		{WUPSTREAM_TV, kButton11},
		{WUPSTREAM_ZL, kButtonZL},
		{WUPSTREAM_ZR, kButtonZR},
		{WUPSTREAM_UP, kButtonUp},
		{WUPSTREAM_DOWN, kButtonDown},
		{WUPSTREAM_LEFT, kButtonLeft},
		{WUPSTREAM_RIGHT, kButtonRight},
	};
} // namespace

WiiUGamePadController::WiiUGamePadController()
	: base_type("0", "Wii U GamePad")
{
	// its own motion sensors and motor: on unless the input settings turn them off
	m_settings.motion = true;
	m_settings.rumble = 1.0f;
	m_settings.axis.deadzone = 0.1f;
	m_settings.rotation.deadzone = 0.1f;
}

bool WiiUGamePadController::is_connected()
{
	return WiiUGamePadLink::instance().IsConnected();
}

bool WiiUGamePadController::has_low_battery()
{
	const auto state = WiiUGamePadLink::instance().GetState();
	return state.battery >= 0 && state.battery < 15 && !state.charging;
}

MotionSample WiiUGamePadController::get_motion_sample()
{
	return WiiUGamePadLink::instance().GetState().motion;
}

bool WiiUGamePadController::has_position()
{
	return WiiUGamePadLink::instance().GetState().touched;
}

glm::vec2 WiiUGamePadController::get_position()
{
	const auto state = WiiUGamePadLink::instance().GetState();
	if (state.touched)
	{
		const glm::vec2 position{state.tx, state.ty};
		if (position != m_lastPosition)
		{
			m_prevPosition = m_lastPosition;
			m_lastPosition = position;
		}
	}
	return m_lastPosition;
}

glm::vec2 WiiUGamePadController::get_prev_position()
{
	return m_prevPosition;
}

PositionVisibility WiiUGamePadController::GetPositionVisibility()
{
	return WiiUGamePadLink::instance().GetState().touched ? PositionVisibility::FULL : PositionVisibility::NONE;
}

void WiiUGamePadController::start_rumble()
{
	if (m_settings.rumble <= 0)
		return;
	WiiUGamePadLink::instance().SetRumble(true);
}

void WiiUGamePadController::stop_rumble()
{
	WiiUGamePadLink::instance().SetRumble(false);
}

std::string WiiUGamePadController::get_button_name(uint64 button) const
{
	switch (button)
	{
	case kButton0:
		return "A";
	case kButton1:
		return "B";
	case kButton2:
		return "X";
	case kButton3:
		return "Y";
	case kButton4:
		return "L";
	case kButton5:
		return "R";
	case kButton6:
		return "+";
	case kButton7:
		return "-";
	case kButton8:
		return "HOME";
	case kButton9:
		return "L stick";
	case kButton10:
		return "R stick";
	case kButton11:
		return "TV";
	case kButtonZL:
		return "ZL";
	case kButtonZR:
		return "ZR";
	}
	return base_type::get_button_name(button);
}

ControllerState WiiUGamePadController::raw_state()
{
	ControllerState result{};
	auto& link = WiiUGamePadLink::instance();
	if (!link.IsConnected())
		return result;
	const auto state = link.GetState();
	for (const auto& b : kButtons)
	{
		if (state.buttons & b.pad)
			result.buttons.SetButtonState((uint32)b.button, true);
	}
	result.axis = {state.lx, state.ly};
	result.rotation = {state.rx, state.ry};
	return result;
}
