#pragma once

#include "input/api/Controller.h"
#include "input/api/WiiUGamePad/WiiUGamePadControllerProvider.h"

class WiiUGamePadController : public Controller<WiiUGamePadControllerProvider>
{
  public:
	WiiUGamePadController();

	std::string_view api_name() const override
	{
		static_assert(to_string(InputAPI::WiiUGamePad) == "WiiUGamePad");
		return to_string(InputAPI::WiiUGamePad);
	}
	InputAPI::Type api() const override
	{
		return InputAPI::WiiUGamePad;
	}

	bool is_connected() override;

	bool has_battery() override
	{
		return true;
	}
	bool has_low_battery() override;

	bool has_motion() override
	{
		return true;
	}
	MotionSample get_motion_sample() override;

	bool has_position() override;
	glm::vec2 get_position() override;
	glm::vec2 get_prev_position() override;
	PositionVisibility GetPositionVisibility() override;

	bool has_rumble() override
	{
		return true;
	}
	void start_rumble() override;
	void stop_rumble() override;

	std::string get_button_name(uint64 button) const override;

  protected:
	ControllerState raw_state() override;

  private:
	glm::vec2 m_lastPosition{};
	glm::vec2 m_prevPosition{};
};
