#include "input/api/WiiUGamePad/WiiUGamePadLink.h"
#include "input/api/WiiUGamePad/WiiUGamePadSplash.h"
#include "Cafe/CafeSystem.h"
#include "config/CemuConfig.h"
#include "Cafe/OS/libs/nfc/nfc.h"

#include <wupstream.h>
#include <png.h>

namespace
{
	constexpr const char* kTag = "CEMU";		 // Cemu's GamePad app (gamepad/app.h)
	constexpr uint32 kMicKeep = 48000;			 // samples of the microphone kept for a reader (a second)
	constexpr uint32 kAudioKeep = 48000 / 4 * 2; // more than a quarter of a second behind: dropped
	constexpr float kStickRange = 1100.0f;		 // the sticks at full tilt (measured)

	// WIIU_GAMEPAD_CAMERA_FILE=video.h264 (Annex B): played as the GamePad's camera, ~30 frames a second, again and
	// again: for trying the camera without a GamePad's (the decoder and the games' surfaces are the same)
	std::vector<std::vector<uint8>> LoadTestCamera()
	{
		std::vector<std::vector<uint8>> frames;
		const char* path = getenv("WIIU_GAMEPAD_CAMERA_FILE");
		if (!path || !*path)
			return frames;
		std::ifstream file(path, std::ios::binary);
		std::vector<uint8> data((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
		// split into frames: a new one at a parameter set or a picture's first slice, once the last has a slice
		std::vector<size_t> starts;
		for (size_t i = 0; i + 4 < data.size(); i++)
			if (data[i] == 0 && data[i + 1] == 0 && data[i + 2] == 1)
				starts.push_back(i > 0 && data[i - 1] == 0 ? i - 1 : i);
		size_t frameStart = 0;
		bool haveSlice = false;
		for (size_t k = 0; k < starts.size(); k++)
		{
			const size_t h = data[starts[k]] == 0 && data[starts[k] + 1] == 0 && data[starts[k] + 2] == 0 ? starts[k] + 4 : starts[k] + 3;
			const uint8 type = data[h] & 0x1F;
			const bool slice = type == 1 || type == 5;
			const bool begins = type == 7 || type == 9 || (slice && (data[h + 1] & 0x80));
			if (begins && haveSlice)
			{
				frames.emplace_back(data.begin() + frameStart, data.begin() + starts[k]);
				frameStart = starts[k];
				haveSlice = false;
			}
			haveSlice |= slice;
		}
		if (haveSlice)
			frames.emplace_back(data.begin() + frameStart, data.end());
		cemuLog_log(LogType::Force, "Wii U GamePad: camera from {}: {} frames", path, frames.size());
		return frames;
	}

	inline uint32 Rgb10a2ToRgba8(uint32 p)
	{
		const uint32 r = (p >> 2) & 0xFF, g = (p >> 12) & 0xFF, b = (p >> 22) & 0xFF;
		return r | g << 8 | b << 16 | 0xFF000000u;
	}

	// the sRGB transfer function (IEC 61966-2-1), as Cemu's output shader applies it, as tables: 8-bit and 10-bit
	// components in, 8-bit out
	struct TransferTables
	{
		uint8 from8[256];
		uint8 from10[1024];
	};
	const TransferTables& GetTransferTables(WiiUGamePadLink::Transfer t)
	{
		static TransferTables tables[3];
		static std::once_flag once;
		std::call_once(once, [] {
			auto encode = [](double v) { return v <= 0.0031308 ? v * 12.92 : 1.055 * std::pow(v, 1.0 / 2.4) - 0.055; };
			auto decode = [](double v) { return v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4); };
			for (int k = 0; k < 3; k++)
			{
				auto f = [&](double v) { return k == 1 ? encode(v) : k == 2 ? decode(v) : v; };
				for (int i = 0; i < 256; i++)
					tables[k].from8[i] = (uint8)std::clamp((int)std::lround(f(i / 255.0) * 255.0), 0, 255);
				for (int i = 0; i < 1024; i++)
					tables[k].from10[i] = (uint8)std::clamp((int)std::lround(f(i / 1023.0) * 255.0), 0, 255);
			}
		});
		return tables[(int)t];
	}
} // namespace

void WiiUGamePadLink::Start()
{
	if (m_streamThread.joinable())
		return;
	// the gyroscope's calibration from a GamePad seen before
	const std::string saved = GetConfig().wiiu_gamepad.gyro_calibration.GetValue();
	WiiUGamePadMotion::GyroCalibration c;
	std::istringstream in(saved);
	in.imbue(std::locale::classic()); // (as fmt wrote it: a point, whatever the system's locale)
	int n = 0;
	while (n < 9 && in >> c.m[n])
		n++;
	if (n == 9)
	{
		c.valid = true;
		m_motion.SetCalibration(c);
	}
	m_quit = false;
	m_streamThread = std::thread(&WiiUGamePadLink::StreamThread, this);
}

void WiiUGamePadLink::Shutdown()
{
	m_quit = true;
	m_frameReady.notify_all();
	if (m_streamThread.joinable())
		m_streamThread.join();
}

WiiUGamePadLink::State WiiUGamePadLink::GetState() const
{
	std::scoped_lock lock(m_stateMutex);
	return m_state;
}

bool WiiUGamePadLink::IsGyroCalibrated() const
{
	std::scoped_lock lock(m_stateMutex);
	return m_motion.IsCalibrated();
}

void WiiUGamePadLink::ResetGyroCalibration()
{
	{
		std::scoped_lock lock(m_stateMutex);
		m_motion.ResetCalibration();
	}
	GetConfig().wiiu_gamepad.gyro_calibration = "";
	GetConfigHandle().Save();
}

void WiiUGamePadLink::SaveCalibration()
{
	WiiUGamePadMotion::GyroCalibration c;
	{
		std::scoped_lock lock(m_stateMutex);
		c = m_motion.GetCalibration();
	}
	if (!c.valid)
		return;
	GetConfig().wiiu_gamepad.gyro_calibration = fmt::format("{} {} {} {} {} {} {} {} {}", c.m[0], c.m[1], c.m[2], c.m[3], c.m[4], c.m[5], c.m[6], c.m[7], c.m[8]);
	GetConfigHandle().Save();
}

void WiiUGamePadLink::PushFrame(const uint8* pixels, uint32 width, uint32 height, uint32 pitch, PixelFormat format, Transfer transfer)
{
	if (!m_connected || !pixels || width == 0 || height == 0)
		return;
	{
		std::scoped_lock lock(m_frameMutex);
		m_frame.resize((size_t)pitch * height);
		memcpy(m_frame.data(), pixels, m_frame.size());
		m_frameWidth = width;
		m_frameHeight = height;
		m_framePitch = pitch;
		m_frameFormat = format;
		m_frameTransfer = transfer;
		m_frameFresh = true;
	}
	m_frameReady.notify_one();
}

void WiiUGamePadLink::PushAudio(const sint16* samples, uint32 frames)
{
	if (!m_connected || frames == 0)
		return;
	std::scoped_lock lock(m_audioMutex);
	if (m_audio.size() > kAudioKeep)
		m_audio.clear();
	m_audio.insert(m_audio.end(), samples, samples + frames * 2);
}

uint32 WiiUGamePadLink::ReadMic(sint16* samples, uint32 max)
{
	std::scoped_lock lock(m_micMutex);
	const uint32 n = std::min<uint32>(max, (uint32)m_mic.size());
	for (uint32 i = 0; i < n; i++)
	{
		samples[i] = m_mic.front();
		m_mic.pop_front();
	}
	return n;
}

bool WiiUGamePadLink::GetCameraPicture(std::vector<uint8>& nv12, uint32& width, uint32& height, uint64& serial) const
{
	std::scoped_lock lock(m_cameraMutex);
	if (m_cameraSerial == 0)
		return false;
	nv12 = m_cameraPicture;
	width = m_cameraWidth;
	height = m_cameraHeight;
	serial = m_cameraSerial;
	return true;
}

// Cemu's picture while no game runs (WiiUGamePadSplash.h: the logo and what to do, as the GamePad app's own)
void WiiUGamePadLink::DrawSplash(std::vector<uint32>& canvas)
{
	static std::vector<uint32> s_splash;
	if (s_splash.empty())
	{
		png_image image{};
		image.version = PNG_IMAGE_VERSION;
		if (png_image_begin_read_from_memory(&image, g_wiiUGamePadSplashPng, sizeof(g_wiiUGamePadSplashPng)) && image.width == kWidth && image.height == kHeight)
		{
			image.format = PNG_FORMAT_RGBA;
			s_splash.resize(kWidth * kHeight);
			if (!png_image_finish_read(&image, nullptr, s_splash.data(), 0, nullptr))
				s_splash.clear();
		}
		png_image_free(&image);
		if (s_splash.empty())
			s_splash.assign(kWidth * kHeight, 0xFF000000u);
	}
	canvas = s_splash;
}

// the emulated GamePad's picture on the GamePad: as large as fits, its shape kept (a GamePad screen is 854x480 already)
void WiiUGamePadLink::Compose(std::vector<uint32>& canvas, const std::vector<uint8>& frame, uint32 w, uint32 h, uint32 pitch, PixelFormat format, Transfer transfer)
{
	const bool tenBit = format == PixelFormat::RGB10A2;
	const bool plain = transfer == Transfer::None;
	const TransferTables& t = GetTransferTables(transfer);
	auto pixel = [&](uint32 x, uint32 y) -> uint32 {
		const uint32 p = *(const uint32*)(frame.data() + (size_t)y * pitch + x * 4);
		if (plain)
			return tenBit ? Rgb10a2ToRgba8(p) : (p | 0xFF000000u);
		if (tenBit)
			return t.from10[p & 0x3FF] | (uint32)t.from10[(p >> 10) & 0x3FF] << 8 | (uint32)t.from10[(p >> 20) & 0x3FF] << 16 | 0xFF000000u;
		return t.from8[p & 0xFF] | (uint32)t.from8[(p >> 8) & 0xFF] << 8 | (uint32)t.from8[(p >> 16) & 0xFF] << 16 | 0xFF000000u;
	};
	if (w == kWidth && h == kHeight)
	{
		for (uint32 y = 0; y < kHeight; y++)
		{
			uint32* out = &canvas[y * kWidth];
			if (!tenBit && plain)
			{
				memcpy(out, frame.data() + (size_t)y * pitch, kWidth * 4);
				continue;
			}
			for (uint32 x = 0; x < kWidth; x++)
				out[x] = pixel(x, y);
		}
		return;
	}
	const float s = std::min((float)kWidth / w, (float)kHeight / h);
	const uint32 dw = std::max(1u, (uint32)(w * s)), dh = std::max(1u, (uint32)(h * s));
	const uint32 ox = (kWidth - dw) / 2, oy = (kHeight - dh) / 2;
	std::fill(canvas.begin(), canvas.end(), 0xFF000000u);
	for (uint32 y = 0; y < dh; y++)
	{
		const uint32 sy = std::min(h - 1, (uint32)((y + 0.5f) / s));
		uint32* out = &canvas[(oy + y) * kWidth + ox];
		for (uint32 x = 0; x < dw; x++)
			out[x] = pixel(std::min(w - 1, (uint32)((x + 0.5f) / s)), sy);
	}
}

// the GamePad's controls, as they come (about 180 reports a second)
void WiiUGamePadLink::InputThread(wupstream* pad)
{
	SetThreadName("WiiUGamePadInput");
	uint16 lastSeq = 0;
	uint32 lastNfc = 0;
	bool first = true;
	auto lastReport = std::chrono::steady_clock::now();
	while (m_connected && !m_quit)
	{
		wupstream_input_t in;
		if (wupstream_input(pad, &in) != 0)
		{
			m_connected = false; // the GamePad has gone (or left the app)
			m_frameReady.notify_all();
			break;
		}
		const uint16 seq = (uint16)(in.report[0] | in.report[1] << 8);
		{
			std::scoped_lock lock(m_stateMutex);
			m_state.buttons = in.buttons;
			m_state.lx = std::clamp(in.lx / kStickRange, -1.0f, 1.0f);
			m_state.ly = std::clamp(in.ly / kStickRange, -1.0f, 1.0f);
			m_state.rx = std::clamp(in.rx / kStickRange, -1.0f, 1.0f);
			m_state.ry = std::clamp(in.ry / kStickRange, -1.0f, 1.0f);
			m_state.touched = in.touched != 0;
			m_state.tx = in.tx / (float)(kWidth - 1);
			m_state.ty = in.ty / (float)(kHeight - 1);
			m_state.battery = in.battery;
			m_state.charging = in.charging != 0;
			if (first || seq != lastSeq)
			{
				const auto now = std::chrono::steady_clock::now();
				const float dt = first ? 1.0f / 180.0f : std::chrono::duration<float>(now - lastReport).count();
				lastReport = now;
				lastSeq = seq;
				first = false;
				m_motion.Feed(in.accel, in.gyro, dt);
				m_state.motion = m_motion.GetSample();
			}
		}
		// NFC: the GamePad's own reader, while a game runs. A tag put down is touched to the game as Cemu's "Scan NFC
		// tag from file" does it: an amiibo's whole memory (540 bytes, read by the GamePad) through a file
		if (CafeSystem::IsTitleRunning())
		{
			wupstream_nfc_t tag;
			if (wupstream_nfc(pad, &tag) == 1 && tag.change != lastNfc)
			{
				lastNfc = tag.change;
				if (tag.whole && tag.len >= 540)
				{
					const fs::path file = fs::temp_directory_path() / "cemu_gamepad_nfc.bin";
					std::ofstream(file, std::ios::binary | std::ios::trunc).write((const char*)tag.data, tag.len);
					uint32 nfcError = 0;
					const bool ok = nfc::TouchTagFromFile(file, &nfcError);
					cemuLog_log(LogType::Force, "Wii U GamePad: NFC tag put down ({} bytes): {}", tag.len, ok ? "touched" : fmt::format("not taken (error {})", nfcError));
				}
				else
					cemuLog_log(LogType::Force, "Wii U GamePad: NFC tag put down, not an amiibo (type {}, {} bytes)", tag.protocol, tag.len);
			}
		}
		bool save;
		{
			std::scoped_lock lock(m_stateMutex);
			save = m_motion.TakeCalibrationChanged();
		}
		if (save)
			SaveCalibration();
		std::this_thread::sleep_for(std::chrono::milliseconds(2));
	}
}

void WiiUGamePadLink::StreamThread()
{
	SetThreadName("WiiUGamePad");
	std::vector<uint32> canvas(kWidth * kHeight, 0xFF000000u);
	std::vector<sint16> audio, mic(4096);
	std::vector<uint8> camera(200 * 1024);
	std::vector<uint8> frame;
	uint32 frameWidth = 0, frameHeight = 0, framePitch = 0;
	PixelFormat frameFormat = PixelFormat::RGBA8;
	Transfer frameTransfer = Transfer::None;
	// WIIU_GAMEPAD_DEBUG=1: what went to the GamePad and came from it, every five seconds
	const bool debug = getenv("WIIU_GAMEPAD_DEBUG") != nullptr;
	const std::vector<std::vector<uint8>> testCamera = LoadTestCamera();
	size_t testCameraNext = 0;
	auto testCameraTime = std::chrono::steady_clock::now();
	uint64 statPictures = 0, statSound = 0, statMic = 0, statCamera = 0;
	auto statTime = std::chrono::steady_clock::now();

	while (!m_quit)
	{
		// Cemu's GamePad app on a GamePad on this network, announcing itself (once a second): up to a second for that,
		// then about a third of a second to find its screen's refresh (64 of its reports)
		wupstream* pad = wupstream_open_app(nullptr, 2500, kTag);
		if (!pad)
			continue;
		cemuLog_log(LogType::Force, "Wii U GamePad: connected");
		{
			std::scoped_lock lock(m_audioMutex);
			m_audio.clear();
		}
		{
			std::scoped_lock lock(m_micMutex);
			m_mic.clear();
		}
		{
			std::scoped_lock lock(m_frameMutex);
			m_frameFresh = false;
		}
		m_connected = true;
		m_connectionCount++;
		std::thread input(&WiiUGamePadLink::InputThread, this, pad);

		// a first picture at once: the GamePad leaves its waiting screen as soon as it is paired
		bool splashShown = !CafeSystem::IsTitleRunning();
		if (splashShown)
			DrawSplash(canvas);
		if (wupstream_frame(pad, canvas.data(), kWidth * 4, WUPSTREAM_RGBA) != 0)
			m_connected = false;

		bool rumbling = false, listening = false;
		while (m_connected && !m_quit)
		{
			if (debug && std::chrono::steady_clock::now() - statTime > std::chrono::seconds(5))
			{
				statTime = std::chrono::steady_clock::now();
				const State st = GetState();
				cemuLog_log(LogType::Force, "Wii U GamePad: {} pictures, {} sound frames, {} microphone samples, {} camera pictures; buttons {:05x}, touch {} {:.2f},{:.2f}, motion calibrated {}",
							statPictures, statSound, statMic, statCamera, st.buttons, st.touched, st.tx, st.ty, IsGyroCalibrated());
			}
			if (m_rumble != rumbling)
			{
				rumbling = m_rumble;
				wupstream_rumble(pad, rumbling);
			}

			// the microphone, while it is listened to (the GamePad starts sending it at the first call)
			if (m_micWanted)
			{
				listening = true;
				const int n = wupstream_mic(pad, mic.data(), (int)mic.size());
				if (n > 0)
				{
					statMic += n;
					std::scoped_lock lock(m_micMutex);
					m_mic.insert(m_mic.end(), mic.begin(), mic.begin() + n);
					while (m_mic.size() > kMicKeep)
						m_mic.pop_front();
				}
			}
			else if (listening)
			{
				listening = false;
				while (wupstream_mic(pad, mic.data(), (int)mic.size()) > 0)
				{}
				std::scoped_lock lock(m_micMutex);
				m_mic.clear();
			}

			// the camera, while a game looks through it (switched on by the first call)
			if (m_cameraWanted)
			{
				int n;
				auto nextCameraFrame = [&]() -> int {
					if (testCamera.empty())
						return wupstream_camera(pad, camera.data(), (int)camera.size());
					if (std::chrono::steady_clock::now() - testCameraTime < std::chrono::milliseconds(33))
						return 0;
					testCameraTime = std::chrono::steady_clock::now();
					const auto& f = testCamera[testCameraNext++ % testCamera.size()];
					const size_t len = std::min(f.size(), camera.size());
					memcpy(camera.data(), f.data(), len);
					return (int)len;
				};
				while ((n = nextCameraFrame()) > 0)
				{
					if (!m_cameraDecoder.Decode(camera.data(), (uint32)n))
						continue;
					std::scoped_lock lock(m_cameraMutex);
					m_cameraPicture = m_cameraDecoder.GetNV12();
					m_cameraWidth = m_cameraDecoder.GetWidth();
					m_cameraHeight = m_cameraDecoder.GetHeight();
					m_cameraSerial++;
					statCamera++;
				}
			}

			// the sound waiting, to the GamePad's speakers
			{
				std::scoped_lock lock(m_audioMutex);
				audio.swap(m_audio);
				m_audio.clear();
			}
			if (!audio.empty())
			{
				wupstream_audio(pad, audio.data(), (int)audio.size() / 2);
				statSound += audio.size() / 2;
			}

			// no game: Cemu's picture, drawn once (the GamePad keeps it)
			if (!CafeSystem::IsTitleRunning())
			{
				if (!splashShown)
				{
					DrawSplash(canvas);
					splashShown = true;
					if (wupstream_frame(pad, canvas.data(), kWidth * 4, WUPSTREAM_RGBA) != 0)
						break;
				}
				std::this_thread::sleep_for(std::chrono::milliseconds(8));
				continue;
			}
			splashShown = false;

			// the next picture; while there is none (paused, loading) the GamePad keeps the last one
			{
				std::unique_lock lock(m_frameMutex);
				m_frameReady.wait_for(lock, std::chrono::milliseconds(8), [this] { return m_frameFresh || m_quit.load() || !m_connected.load(); });
				if (!m_frameFresh)
					continue;
				frame.swap(m_frame);
				frameWidth = m_frameWidth;
				frameHeight = m_frameHeight;
				framePitch = m_framePitch;
				frameFormat = m_frameFormat;
				frameTransfer = m_frameTransfer;
				m_frameFresh = false;
			}
			Compose(canvas, frame, frameWidth, frameHeight, framePitch, frameFormat, frameTransfer);
			statPictures++;
			if (wupstream_frame(pad, canvas.data(), kWidth * 4, WUPSTREAM_RGBA) != 0)
				break;
		}

		if (rumbling)
			wupstream_rumble(pad, 0);
		m_connected = false;
		input.join();
		{
			std::scoped_lock lock(m_stateMutex);
			m_state = State{};
		}
		wupstream_close(pad);
		cemuLog_log(LogType::Force, "Wii U GamePad: disconnected");
	}
}
