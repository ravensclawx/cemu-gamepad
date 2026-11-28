#include "Cafe/HW/Latte/Core/Latte.h"
#include "Cafe/HW/Latte/Core/LatteTexture.h"
#include "Cafe/HW/Latte/Core/LatteTextureReadbackInfo.h"
#include "Cafe/HW/Latte/Renderer/Renderer.h"
#include "input/api/WiiUGamePad/WiiUGamePadLink.h"

// The emulated GamePad's picture to the real Wii U GamePad (input/api/WiiUGamePad): every time a game shows a frame on
// the GamePad (its DRC scan buffer), the frame is copied back from the GPU, without waiting for it, through the
// renderer's texture readback (Vulkan, OpenGL and Metal alike), and handed over once the GPU is done with it, a frame
// or two later. While the GPU is behind (three copies on their way) a frame is skipped rather than waited for.

namespace
{
	struct PendingReadback
	{
		LatteTextureReadbackInfo* info;
		uint32 width;
		uint32 height;
		WiiUGamePadLink::PixelFormat format;
	};
	std::deque<PendingReadback> s_pending;
	constexpr size_t kMaxPending = 3;

	void HandOverFinished(WiiUGamePadLink& link)
	{
		// the newest finished copy goes to the GamePad; any older one is late already
		while (!s_pending.empty() && s_pending.front().info->IsFinished())
		{
			PendingReadback p = s_pending.front();
			s_pending.pop_front();
			const bool newest = s_pending.empty() || !s_pending.front().info->IsFinished();
			if (newest && link.WantsFrames() && p.info->m_rowPitch != 0)
				link.PushFrame(p.info->GetData(), p.width, p.height, p.info->m_rowPitch, p.format);
			p.info->ReleaseData();
			delete p.info;
		}
	}
} // namespace

void LatteWiiUGamePad_CaptureDRC(LatteTextureView* textureView)
{
	auto& link = WiiUGamePadLink::instance();

	HandOverFinished(link);
	if (!link.WantsFrames() || s_pending.size() >= kMaxPending)
		return;

	WiiUGamePadLink::PixelFormat format;
	switch (textureView->format)
	{
	case Latte::E_GX2SURFFMT::R8_G8_B8_A8_UNORM:
	case Latte::E_GX2SURFFMT::R8_G8_B8_A8_SRGB:
		format = WiiUGamePadLink::PixelFormat::RGBA8;
		break;
	case Latte::E_GX2SURFFMT::R10_G10_B10_A2_UNORM:
		format = WiiUGamePadLink::PixelFormat::RGB10A2;
		break;
	default:
	{
		static bool s_logged = false;
		if (!s_logged)
			cemuLog_log(LogType::Force, "Wii U GamePad: the GamePad's picture is in format {:04x}, which can't be sent to it yet", (uint32)textureView->format);
		s_logged = true;
		return;
	}
	}
	if (textureView->baseTexture->overwriteInfo.hasResolutionOverwrite)
	{
		// (a graphic pack changes the GamePad's resolution: readback copies textures at their original size only)
		static bool s_logged = false;
		if (!s_logged)
			cemuLog_log(LogType::Force, "Wii U GamePad: a graphic pack changes the GamePad's resolution; set it back to 854x480 to see the picture on the GamePad");
		s_logged = true;
		return;
	}

	LatteTexture_UpdateDataToLatest(textureView->baseTexture);
	LatteTextureReadbackInfo* info = g_renderer->texture_createReadback(textureView);
	if (!info)
		return;
	info->StartTransfer(); // (Metal sets the row pitch here)
	s_pending.push_back({info, (uint32)textureView->baseTexture->width, (uint32)textureView->baseTexture->height, format});
}
