#include "WiiUGamePadInputAPI.h"
#include "input/api/WiiUGamePad/WiiUGamePadLink.h"

WiiUGamePadInputAPI::WiiUGamePadInputAPI(uint32 samplerate, uint32 channels, uint32 samples_per_block, uint32 bits_per_sample)
	: IAudioInputAPI(samplerate, channels, samples_per_block, bits_per_sample)
{
}

WiiUGamePadInputAPI::~WiiUGamePadInputAPI()
{
	WiiUGamePadLink::instance().SetMicWanted(false);
}

bool WiiUGamePadInputAPI::ConsumeBlock(sint16* data)
{
	// what the GamePad has sent, resampled (linearly) from 48 kHz; silence where it has not kept up
	const double step = 48000.0 / (double)m_samplerate;
	const uint32 need = (uint32)ceil(m_position + step * m_samplesPerBlock) + 2;
	if (m_in.size() < need)
	{
		const size_t have = m_in.size();
		m_in.resize(need);
		const uint32 got = WiiUGamePadLink::instance().ReadMic(m_in.data() + have, need - (uint32)have);
		m_in.resize(have + got);
	}
	const float volume = (float)GetVolume() / 100.0f;
	for (uint32 i = 0; i < m_samplesPerBlock; i++)
	{
		const uint32 at = (uint32)m_position;
		const double f = m_position - at;
		float v = 0.0f;
		if (at + 1 < m_in.size())
			v = (float)(m_in[at] * (1.0 - f) + m_in[at + 1] * f);
		for (uint32 c = 0; c < m_channels; c++)
			data[i * m_channels + c] = (sint16)std::clamp(v * volume, -32768.0f, 32767.0f);
		m_position += step;
	}
	// (what was used: dropped; a gap in what came does not build up)
	const uint32 used = std::min<uint32>((uint32)m_position, (uint32)m_in.size());
	m_in.erase(m_in.begin(), m_in.begin() + used);
	m_position = m_in.empty() ? 0.0 : m_position - used;
	return true;
}

bool WiiUGamePadInputAPI::Play()
{
	m_playing = true;
	WiiUGamePadLink::instance().SetMicWanted(true);
	return true;
}

bool WiiUGamePadInputAPI::Stop()
{
	m_playing = false;
	WiiUGamePadLink::instance().SetMicWanted(false);
	return true;
}
