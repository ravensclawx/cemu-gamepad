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
		WiiUGamePadLink::Transfer transfer;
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
				link.PushFrame(p.info->GetData(), p.width, p.height, p.info->m_rowPitch, p.format, p.transfer);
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
	case Latte::E_GX2SURFFMT::R11_G11_B10_FLOAT:
		format = WiiUGamePadLink::PixelFormat::RG11B10F;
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

	// as Cemu's output shader shows it (RendererOuputShader: applySRGBEncoding): the copy holds the buffer's bytes; an
	// sRGB buffer's are encoded already, and the scan buffer's format says whether the screen gets encoded values. Games
	// that render linear into a plain buffer and scan out as sRGB looked dark on the GamePad without this
	const bool bufferSRGB = HAS_FLAG(textureView->format, Latte::E_GX2SURFFMT::FMT_BIT_SRGB);
	const bool scanSRGB = LatteGPUState.drcBufferUsesSRGB;
	const WiiUGamePadLink::Transfer transfer = bufferSRGB == scanSRGB ? WiiUGamePadLink::Transfer::None
											 : scanSRGB					? WiiUGamePadLink::Transfer::EncodeSRGB
																		: WiiUGamePadLink::Transfer::DecodeSRGB;
	static int s_lastTransfer = -1;
	if ((int)transfer != s_lastTransfer)
	{
		s_lastTransfer = (int)transfer;
		static const char* const kNames[] = {"as it is", "sRGB-encoded", "sRGB-decoded"};
		cemuLog_log(LogType::Force, "Wii U GamePad: the picture is sent {} (its buffer {}, the scan buffer {})", kNames[(int)transfer], bufferSRGB ? "sRGB" : "linear", scanSRGB ? "sRGB" : "linear");
	}

	LatteTexture_UpdateDataToLatest(textureView->baseTexture);
	LatteTextureReadbackInfo* info = g_renderer->texture_createReadback(textureView);
	if (!info)
		return;
	info->StartTransfer(); // (Metal sets the row pitch here)
	s_pending.push_back({info, (uint32)textureView->baseTexture->width, (uint32)textureView->baseTexture->height, format, transfer});
}
