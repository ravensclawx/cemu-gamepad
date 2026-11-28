/* wup-cemu's GamePad test (see CMakeLists.txt): everything the emulated GamePad gets from a real one, on its screen */
#include <coreinit/screen.h>
#include <coreinit/cache.h>
#include <coreinit/memdefaultheap.h>
#include <coreinit/thread.h>
#include <coreinit/time.h>
#include <vpad/input.h>
#include <mic/mic.h>
#include <camera/camera.h>
#include <whb/proc.h>
#include <sndcore2/core.h>
#include <sndcore2/voice.h>
#include <sndcore2/device.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <malloc.h>

static uint8_t *drc;
static uint32_t drcSize;
static volatile uint32_t camFrames;
static volatile uint8_t *camLast;
static CAMSurface camSurface;
static CAMHandle cam = -1;

static void camEvent(CAMEventData *e)
{
    if (e->eventType == CAMERA_DECODE_DONE && !e->decode.failed)
    {
        camLast = e->decode.surfaceBuffer;
        camFrames++;
        CAMSubmitTargetSurface(cam, &camSurface);
    }
}

static void rect(int x, int y, int w, int h, uint32_t c)
{
    for (int j = y; j < y + h; j++)
        for (int i = x; i < x + w; i++)
            OSScreenPutPixelEx(SCREEN_DRC, i, j, c);
}

int main(int argc, char **argv)
{
    WHBProcInit();
    OSScreenInit();
    drcSize = OSScreenGetBufferSizeEx(SCREEN_DRC);
    uint32_t tvSize = OSScreenGetBufferSizeEx(SCREEN_TV);
    void *tv = memalign(0x100, tvSize);
    drc = memalign(0x100, drcSize);
    OSScreenSetBufferEx(SCREEN_TV, tv);
    OSScreenSetBufferEx(SCREEN_DRC, drc);
    OSScreenEnableEx(SCREEN_TV, TRUE);
    OSScreenEnableEx(SCREEN_DRC, TRUE);

    /* the microphone (tried again every second until there is a GamePad to have one) */
    MICWorkMemory micMem = { 0x2800, memalign(0x40, 0x2800 * 2) };
    MICError micErr;
    MICHandle mic = -1;

    /* a 440 Hz tone on the GamePad's speakers while B is held */
    AXInitParams ax = { AX_INIT_RENDERER_48KHZ, { 0 }, AX_INIT_PIPELINE_SINGLE };
    AXInitWithParams(&ax);
    static int16_t tone[48000 / 440 * 40];
    const int toneLen = sizeof tone / sizeof tone[0];
    for (int i = 0; i < toneLen; i++)
        tone[i] = (int16_t)(12000 * sinf(2.0f * 3.14159265f * 440.0f * i / 48000.0f));
    DCFlushRange(tone, sizeof tone);
    AXVoice *voice = AXAcquireVoice(31, NULL, NULL);
    if (voice)
    {
        AXVoiceBegin(voice);
        AXSetVoiceType(voice, 0);
        AXVoiceVeData ve = { 0x8000, 0 };
        AXSetVoiceVe(voice, &ve);
        AXVoiceDeviceMixData mix[6];
        memset(mix, 0, sizeof mix);
        mix[0].bus[0].volume = 0x8000;
        mix[1].bus[0].volume = 0x8000;
        AXSetVoiceDeviceMix(voice, AX_DEVICE_TYPE_DRC, 0, mix);
        AXVoiceOffsets off = { AX_VOICE_FORMAT_LPCM16, AX_VOICE_LOOP_ENABLED, 0, (uint32_t)(48000 / 440 * 40 - 1), 0, tone };
        AXSetVoiceOffsets(voice, &off);
        AXSetVoiceSrcType(voice, AX_VOICE_SRC_TYPE_NONE);
        AXSetVoiceSrcRatio(voice, 1.0f);
        AXVoiceEnd(voice);
    }

    /* the camera: NV12 640x480, pitch 768 */
    CAMStreamInfo stream = { CAMERA_STREAM_TYPE_1, CAMERA_HEIGHT, CAMERA_WIDTH };
    CAMSetupInfo setup;
    memset(&setup, 0, sizeof setup);
    setup.streamInfo = stream;
    setup.workMem.size = CAMGetMemReq(&stream);
    setup.workMem.pMem = memalign(0x100, setup.workMem.size);
    setup.eventHandler = camEvent;
    setup.mode.forceDrc = CAMERA_FORCE_DRC_OFF;
    setup.mode.fps = CAMERA_FPS_30;
    setup.threadAffinity = OS_THREAD_ATTRIB_AFFINITY_CPU1;
    CAMError camErr;
    cam = CAMInit(0, &setup, &camErr);
    camSurface.surfaceSize = CAMERA_YUV_BUFFER_SIZE;
    camSurface.surfaceBuffer = memalign(CAMERA_YUV_BUFFER_ALIGNMENT, CAMERA_YUV_BUFFER_SIZE);
    camSurface.height = CAMERA_HEIGHT;
    camSurface.width = CAMERA_WIDTH;
    camSurface.pitch = CAMERA_PITCH;
    camSurface.alignment = CAMERA_YUV_BUFFER_ALIGNMENT;
    if (cam >= 0)
    {
        CAMOpen(cam);
        CAMSubmitTargetSurface(cam, &camSurface);
    }

    uint32_t frame = 0;
    while (WHBProcIsRunning())
    {
        VPADStatus s;
        VPADReadError err;
        VPADRead(VPAD_CHAN_0, &s, 1, &err);
        VPADTouchData tp;
        VPADGetTPCalibratedPoint(VPAD_CHAN_0, &tp, &s.tpNormal);
        static uint8_t motor[] = { 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff };
        if (err == VPAD_READ_SUCCESS && (s.trigger & VPAD_BUTTON_A))
            VPADControlMotor(VPAD_CHAN_0, motor, 60);
        if (voice && err == VPAD_READ_SUCCESS)
        {
            if (s.trigger & VPAD_BUTTON_B) AXSetVoiceState(voice, AX_VOICE_STATE_PLAYING);
            if (s.release & VPAD_BUTTON_B) AXSetVoiceState(voice, AX_VOICE_STATE_STOPPED);
        }
        if (mic < 0 && frame % 60 == 0)
        {
            mic = MICInit(MIC_INSTANCE_0, 0, &micMem, &micErr);
            if (mic >= 0)
                MICOpen(mic);
        }

        /* the microphone's level: the loudest of the last 1024 samples */
        int level = 0;
        if (mic >= 0)
        {
            MICStatus st;
            if (MICGetStatus(mic, &st) == MIC_ERROR_OK && st.availableData > 0)
            {
                int16_t *b = micMem.sampleBuffer;
                int n = st.availableData < 1024 ? st.availableData : 1024;
                for (int i = 0; i < n; i++)
                {
                    int v = b[(st.bufferPos + st.availableData - n + i) % micMem.sampleMaxCount];
                    if (abs(v) > level) level = abs(v);
                }
                MICSetDataConsumed(mic, st.availableData);
            }
        }

        OSScreenClearBufferEx(SCREEN_TV, 0x10203000);
        OSScreenClearBufferEx(SCREEN_DRC, 0x20304000);
        char l[128];
        snprintf(l, sizeof l, "wup-cemu GamePad test  frame %u  read %d", (unsigned)frame++, (int)err);
        OSScreenPutFontEx(SCREEN_DRC, 0, 0, l);
        snprintf(l, sizeof l, "hold %08x  L %+.2f %+.2f  R %+.2f %+.2f", (unsigned)s.hold, s.leftStick.x, s.leftStick.y, s.rightStick.x, s.rightStick.y);
        OSScreenPutFontEx(SCREEN_DRC, 0, 1, l);
        snprintf(l, sizeof l, "touch %d valid %d  raw %d,%d  screen %d,%d", s.tpNormal.touched, s.tpNormal.validity, s.tpNormal.x, s.tpNormal.y, tp.x, tp.y);
        OSScreenPutFontEx(SCREEN_DRC, 0, 2, l);
        snprintf(l, sizeof l, "acc %+.2f %+.2f %+.2f  |%.2f|", s.accelerometer.acc.x, s.accelerometer.acc.y, s.accelerometer.acc.z, s.accelerometer.magnitude);
        OSScreenPutFontEx(SCREEN_DRC, 0, 3, l);
        snprintf(l, sizeof l, "gyro %+.3f %+.3f %+.3f", s.gyro.x, s.gyro.y, s.gyro.z);
        OSScreenPutFontEx(SCREEN_DRC, 0, 4, l);
        snprintf(l, sizeof l, "angle %+.3f %+.3f %+.3f", s.angle.x, s.angle.y, s.angle.z);
        OSScreenPutFontEx(SCREEN_DRC, 0, 5, l);
        snprintf(l, sizeof l, "mic %d (handle %d)  camera %d (handle %d)  A motor B tone", level, mic, (int)camFrames, cam);
        OSScreenPutFontEx(SCREEN_DRC, 0, 6, l);
        /* the mic's level as a bar, the touch as a square, the camera as a 160x120 grey picture */
        rect(20, 200, level * 400 / 32768, 16, 0x40ff4000);
        if (s.tpNormal.touched) /* (the calibrated point is in 1280x720 units) */
            rect(tp.x * 854 / 1280 - 8, tp.y * 480 / 720 - 8, 16, 16, 0xffff0000);
        if (camLast)
        {
            const uint8_t *y = (const uint8_t *)camLast;
            for (int j = 0; j < 120; j++)
                for (int i = 0; i < 160; i++)
                {
                    uint32_t v = y[(j * 4) * CAMERA_PITCH + i * 4];
                    OSScreenPutPixelEx(SCREEN_DRC, 660 + i, 260 + j, v << 24 | v << 16 | v << 8);
                }
        }
        DCFlushRange(tv, tvSize);
        DCFlushRange(drc, drcSize);
        OSScreenFlipBuffersEx(SCREEN_TV);
        OSScreenFlipBuffersEx(SCREEN_DRC);
        OSSleepTicks(OSMillisecondsToTicks(16));
    }
    if (cam >= 0) { CAMClose(cam); CAMExit(cam); }
    if (mic >= 0) { MICClose(mic); MICUninit(mic); }
    WHBProcShutdown();
    return 0;
}
