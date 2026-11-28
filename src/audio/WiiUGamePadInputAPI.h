#pragma once

#include "IAudioInputAPI.h"

// The real Wii U GamePad's microphone (input/api/WiiUGamePad): a microphone device, whatever the input API. The
// GamePad sends 48 kHz; the Wii U's microphone library runs at 32 kHz.
class WiiUGamePadInputAPI : public IAudioInputAPI
{
  public:
	static constexpr const wchar_t* kIdentifier = L"WiiUGamePad";

	class WiiUGamePadDeviceDescription : public DeviceDescription
	{
	  public:
		WiiUGamePadDeviceDescription() : DeviceDescription(L"Wii U GamePad") {}
		std::wstring GetIdentifier() const override
		{
			return kIdentifier;
		}
	};
	static DeviceDescriptionPtr GetDeviceDescription()
	{
		return std::make_shared<WiiUGamePadDeviceDescription>();
	}

	WiiUGamePadInputAPI(uint32 samplerate, uint32 channels, uint32 samples_per_block, uint32 bits_per_sample);
	~WiiUGamePadInputAPI() override;

	AudioInputAPI GetType() const override
	{
		return WiiUGamePad;
	}
	bool ConsumeBlock(sint16* data) override;
	bool Play() override;
	bool Stop() override;
	bool IsPlaying() const override
	{
		return m_playing;
	}

  private:
	std::atomic<bool> m_playing{false};
	std::vector<sint16> m_in; // 48 kHz, waiting to be resampled
	double m_position = 0.0;  // where the next output sample falls in m_in
};
