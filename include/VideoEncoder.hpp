#pragma once
#include <vector>
#include <cstdint>

#ifdef _WIN32
#include <d3d11.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mftransform.h>
#endif

struct VideoEncoderConfig {
    uint32_t width = 1920;
    uint32_t height = 1080;
    uint32_t fps = 60;
    uint32_t bitrate = 5000000; // 5 Mbps
    bool lowLatency = true;
};

class VideoEncoder {
public:
    VideoEncoder();
    ~VideoEncoder();

    bool Initialize(void* device, const VideoEncoderConfig& config = VideoEncoderConfig());
    bool EncodeFrame(void* texture, std::vector<uint8_t>& outBitstream);
    void Shutdown();

    // Runtime bitrate adaptation (bandwidth-adaptive codec).
    // Applies the new target bitrate to the live H.264 MFT via ICodecAPI
    // (CODECAPI_AVEncCommonMeanBitRate) without a full encoder restart, which
    // would drop frames and spike latency. Also mirrors the value onto
    // MF_MT_AVG_BITRATE so downstream muxers/routers see consistent metadata.
    // Returns false if the encoder is not initialized or the MFT rejected the
    // rate change (caller should keep the prior rate and retry later).
    // Bounds: clamps to [kMinBitrate, kMaxBitrate] to avoid nonsensical rates.
    bool SetBitrate(uint32_t bitrate);

    // Adaptive rate-control helpers. These are pure decisions — they inspect
    // recent network measurements and recommend a new bitrate. Keeping them
    // free of encoder state makes them unit-testable without an MFT present.
    static constexpr uint32_t kMinBitrate = 250000;      // 0.25 Mbps floor
    static constexpr uint32_t kMaxBitrate = 20000000;    // 20 Mbps ceiling

    // Given current bitrate, recent RTT (ms), and packet loss fraction [0,1],
    // returns the recommended next bitrate. Multiplicative decrease on loss /
    // high latency (fast backoff), additive increase on clean conditions (slow
    // probe up) — the classic AIMD shape used by WebRTC-style congestion control.
    static uint32_t RecommendBitrate(uint32_t currentBitrate, double rttMs, double lossFraction);

    bool IsInitialized() const { return m_initialized; }
    VideoEncoderConfig GetConfig() const { return m_config; }

private:
    bool m_initialized;
    VideoEncoderConfig m_config;

#ifdef _WIN32
    ID3D11Device* m_device;
    IMFTransform* m_encoder;
    IMFMediaType* m_inputType;
    IMFMediaType* m_outputType;
    DWORD m_inputBufferId;
    DWORD m_outputBufferId;
#endif
};
