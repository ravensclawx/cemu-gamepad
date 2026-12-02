#pragma once

#include "input/api/WiiUGamePad/WiiUGamePadMotion.h"
#include "input/api/WiiUGamePad/WiiUGamePadCamera.h"
#include "util/helpers/Singleton.h"

// The real Wii U GamePad, over Wi-Fi: a GamePad running wup-homebrew (github.com/ravensclawx/wup-homebrew) and WUP
// Stream (github.com/ravensclawx/wup-stream) is Cemu's GamePad. Its screen shows the emulated GamePad's (Latte: DRC
// capture), its speakers play the GamePad's sound (audio: WiiUGamePadAPI), and its buttons, sticks, touch screen,
// motion sensors (WiiUGamePadController), microphone (WiiUGamePadInputAPI) and camera (camera library) are the
// emulated GamePad's (dependencies/wupstream: WUP Stream's library, copied by its tools/vendor.py).
//
// A thread of its own looks for the GamePad on the local network, a second at a time, and once found streams to it;
// another reads its controls. Everyone else hands over what they make and reads what came, without waiting.
//
// For trying things without a GamePad's sensors: WIIU_GAMEPAD_DEBUG=1 logs what went each way every five seconds;
// WIIU_GAMEPAD_CAMERA_FILE=video.h264 plays a file as the camera; WIIU_GAMEPAD_ACCEL_AXES picks the accelerometer's
// axes (WiiUGamePadMotion.cpp). WUPSTREAM_* (dependencies/wupstream/wupstream.h) are the stream's own.
class WiiUGamePadLink : public Singleton<WiiUGamePadLink>
{
	friend class Singleton<WiiUGamePadLink>;
	WiiUGamePadLink() = default;

  public:
	static constexpr uint32 kWidth = 854;
	static constexpr uint32 kHeight = 480;

	void Start();
	void Shutdown();

	bool IsConnected() const
	{
		return m_connected.load();
	}
	uint32 GetConnectionCount() const
	{
		return m_connectionCount.load();
	} // (changes on every new connection)

	// the controls, as the GamePad last sent them
	struct State
	{
		uint32 buttons = 0;					  // WUPSTREAM_* (wupstream.h)
		float lx = 0, ly = 0, rx = 0, ry = 0; // -1..1, up positive
		bool touched = false;
		float tx = 0, ty = 0; // 0..1 across the screen
		int battery = -1;	  // 0..100, -1: not known
		bool charging = false;
		MotionSample motion;
	};
	State GetState() const;

	// the screen: the emulated GamePad's picture, any size (scaled to the GamePad's 854x480)
	enum class PixelFormat
	{
		RGBA8,
		RGB10A2,
	};
	// what Cemu's own output does to the picture between its buffer and the screen (RendererOuputShader): a game whose
	// scan buffer is sRGB has its linear picture encoded; an sRGB picture in a plain scan buffer is decoded
	enum class Transfer
	{
		None,
		EncodeSRGB,
		DecodeSRGB,
	};
	bool WantsFrames() const
	{
		return m_connected.load();
	}
	void PushFrame(const uint8* pixels, uint32 width, uint32 height, uint32 pitch, PixelFormat format, Transfer transfer = Transfer::None);

	// sound: 48 kHz, 16-bit stereo
	void PushAudio(const sint16* samples, uint32 frames);

	void SetRumble(bool on)
	{
		m_rumble = on;
	}

	// the microphone (48 kHz, 16-bit mono), while someone listens
	void SetMicWanted(bool want)
	{
		m_micWanted = want;
	}
	uint32 ReadMic(sint16* samples, uint32 max);

	// the camera (NV12, rows of width bytes), while someone looks; serial changes with every new picture
	void SetCameraWanted(bool want)
	{
		m_cameraWanted = want;
	}
	bool GetCameraPicture(std::vector<uint8>& nv12, uint32& width, uint32& height, uint64& serial) const;

	// the gyroscope's calibration (WiiUGamePadMotion), kept in Cemu's settings
	bool IsGyroCalibrated() const;
	void ResetGyroCalibration();

  private:
	void StreamThread();
	void InputThread(struct wupstream* pad);
	void DrawSplash(std::vector<uint32>& canvas);
	void Compose(std::vector<uint32>& canvas, const std::vector<uint8>& frame, uint32 width, uint32 height, uint32 pitch, PixelFormat format, Transfer transfer);
	void SaveCalibration();

	std::thread m_streamThread;
	std::atomic<bool> m_quit{false};
	std::atomic<bool> m_connected{false};
	std::atomic<uint32> m_connectionCount{0};
	std::atomic<bool> m_rumble{false}, m_micWanted{false}, m_cameraWanted{false};

	mutable std::mutex m_stateMutex;
	State m_state;
	WiiUGamePadMotion m_motion;

	// the next picture, as the renderer handed it over
	std::mutex m_frameMutex;
	std::condition_variable m_frameReady;
	std::vector<uint8> m_frame;
	uint32 m_frameWidth = 0, m_frameHeight = 0, m_framePitch = 0;
	PixelFormat m_frameFormat = PixelFormat::RGBA8;
	Transfer m_frameTransfer = Transfer::None;
	bool m_frameFresh = false;

	std::mutex m_audioMutex;
	std::vector<sint16> m_audio;

	std::mutex m_micMutex;
	std::deque<sint16> m_mic;

	mutable std::mutex m_cameraMutex;
	std::vector<uint8> m_cameraPicture;
	uint32 m_cameraWidth = 0, m_cameraHeight = 0;
	uint64 m_cameraSerial = 0;
	WiiUGamePadCameraDecoder m_cameraDecoder;
};
