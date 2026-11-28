#pragma once

// The real Wii U GamePad's camera arrives as H.264 (640x480, Main profile, CABAC; wupstream_camera() makes each frame
// an access unit with its own parameter sets). This decodes it with the same decoder Cemu uses for the Wii U's
// h264 library (ih264d), into NV12: the format the Wii U's camera library hands to games.
class WiiUGamePadCameraDecoder
{
  public:
	WiiUGamePadCameraDecoder();
	~WiiUGamePadCameraDecoder();

	// one frame (Annex B); true if a picture came out of it
	bool Decode(const uint8* data, uint32 length);

	// the last picture: NV12, rows of width bytes (the luma, then the interleaved chroma at half height)
	const std::vector<uint8>& GetNV12() const
	{
		return m_picture;
	}
	uint32 GetWidth() const
	{
		return m_width;
	}
	uint32 GetHeight() const
	{
		return m_height;
	}

  private:
	bool Create();
	void Destroy();
	bool SetDecodeMode(bool headerOnly);
	bool SetupBuffers();

	void* m_codecHandle = nullptr; // (ih264d's iv_obj_t)
	bool m_haveBuffers = false;
	std::vector<std::vector<uint8>> m_displayBuf;
	std::vector<uint8> m_picture;
	uint32 m_width = 0, m_height = 0;
	uint32 m_failures = 0;
};
