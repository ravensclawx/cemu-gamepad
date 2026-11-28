#include "WiiUGamePadAPI.h"
#include "input/api/WiiUGamePad/WiiUGamePadLink.h"

WiiUGamePadAPI::WiiUGamePadAPI(uint32 samplerate, uint32 channels, uint32 samples_per_block, uint32 bits_per_sample)
	: IAudioAPI(samplerate, channels, samples_per_block, bits_per_sample)
{
	m_stereo.resize(samples_per_block * 2);
}

double WiiUGamePadAPI::Queued() const
{
	if (!m_playing)
		return (double)m_fed;
	const double played = std::chrono::duration<double>(std::chrono::steady_clock::now() - m_start).count() * m_samplerate;
	return std::max(0.0, (double)m_fed - played);
}

bool WiiUGamePadAPI::NeedAdditionalBlocks() const
{
	std::scoped_lock lock(m_mutex);
	return Queued() < (double)GetAudioDelay() * m_samplesPerBlock;
}

bool WiiUGamePadAPI::FeedBlock(sint16* data)
{
	std::scoped_lock lock(m_mutex);
	// (behind: start counting again from now, as a sound card that ran dry)
	if (m_playing && Queued() <= 0.0)
	{
		m_start = std::chrono::steady_clock::now();
		m_fed = 0;
	}
	const float volume = (float)GetVolume() / 100.0f;
	for (uint32 i = 0; i < m_samplesPerBlock; i++)
	{
		const sint16* in = data + i * m_channels;
		const sint16 l = in[0], r = m_channels > 1 ? in[1] : in[0];
		m_stereo[i * 2 + 0] = (sint16)std::clamp(l * volume, -32768.0f, 32767.0f);
		m_stereo[i * 2 + 1] = (sint16)std::clamp(r * volume, -32768.0f, 32767.0f);
	}
	m_fed += m_samplesPerBlock;
	WiiUGamePadLink::instance().PushAudio(m_stereo.data(), m_samplesPerBlock);
	return true;
}

bool WiiUGamePadAPI::Play()
{
	std::scoped_lock lock(m_mutex);
	if (!m_playing)
	{
		m_playing = true;
		m_start = std::chrono::steady_clock::now();
		m_fed = 0;
	}
	return true;
}

bool WiiUGamePadAPI::Stop()
{
	std::scoped_lock lock(m_mutex);
	m_playing = false;
	m_fed = 0;
	return true;
}
