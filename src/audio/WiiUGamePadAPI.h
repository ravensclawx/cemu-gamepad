#pragma once

#include "IAudioAPI.h"

// The real Wii U GamePad's speakers (input/api/WiiUGamePad): a device of the Gamepad output, whatever the audio API.
// The GamePad plays 48 kHz stereo at its own pace; Cemu is told it needs more as a sound card would, by the time
// that has passed.
class WiiUGamePadAPI : public IAudioAPI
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

	WiiUGamePadAPI(uint32 samplerate, uint32 channels, uint32 samples_per_block, uint32 bits_per_sample);

	AudioAPI GetType() const override
	{
		return WiiUGamePad;
	}
	bool NeedAdditionalBlocks() const override;
	bool FeedBlock(sint16* data) override;
	bool Play() override;
	bool Stop() override;

  private:
	double Queued() const; // samples the GamePad has not played yet (as far as time tells)

	mutable std::mutex m_mutex;
	bool m_playing = false;
	std::chrono::steady_clock::time_point m_start;
	uint64 m_fed = 0; // samples (per channel) handed over since m_start
	std::vector<sint16> m_stereo;
};
