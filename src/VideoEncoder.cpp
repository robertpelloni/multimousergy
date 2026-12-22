#include "VideoEncoder.hpp"
#include <iostream>

VideoEncoder::VideoEncoder()
    : m_initialized(false) {
#ifdef _WIN32
    m_device = nullptr;
    m_encoder = nullptr;
    m_inputType = nullptr;
    m_outputType = nullptr;
    m_inputBufferId = 0;
    m_outputBufferId = 0;
#endif
}

VideoEncoder::~VideoEncoder() {
    Shutdown();
}

void VideoEncoder::Shutdown() {
#ifdef _WIN32
    if (m_encoder) {
        // End-of-stream + flush before release: dropping a streaming H.264
        // MFT without flushing can stall inside Release() (the driver waits on
        // an in-flight GPU-backed sample). Best-effort: HRESULTs ignored,
        // shutdown must not fail; the drain is bounded (8 outputs max).
        m_encoder->ProcessMessage(MFT_MESSAGE_NOTIFY_END_OF_STREAM, 0);
        for (int i = 0; i < 8; ++i) {
            MFT_OUTPUT_DATA_BUFFER out = {0};
            out.dwStreamID = 0;
            DWORD status = 0;
            HRESULT hr = m_encoder->ProcessOutput(0, 1, &out, &status);
            if (out.pSample) out.pSample->Release();
            if (out.pEvents) out.pEvents->Release();
            if (hr != S_OK) break;
        }
        m_encoder->ProcessMessage(MFT_MESSAGE_COMMAND_FLUSH, 0);
    }
    if (m_outputType) {
        m_outputType->Release();
        m_outputType = nullptr;
    }
    if (m_inputType) {
        m_inputType->Release();
        m_inputType = nullptr;
    }
    if (m_encoder) {
        m_encoder->Release();
        m_encoder = nullptr;
    }
    m_device = nullptr;
#endif
    m_initialized = false;
}

#ifdef _WIN32
#include <wmcodecdsp.h>
#include <codecapi.h>

bool VideoEncoder::Initialize(void* devicePtr, const VideoEncoderConfig& config) {
    Shutdown();
    m_config = config;
    m_device = static_cast<ID3D11Device*>(devicePtr);

    std::cout << "[VideoEncoder] Initializing hardware H.264 encoder (Media Foundation MFT) "
              << m_config.width << "x" << m_config.height << " @" << m_config.fps << "fps, Bitrate: "
              << m_config.bitrate << "bps..." << std::endl;

    HRESULT hr = MFStartup(MF_VERSION);
    if (FAILED(hr)) return false;

    hr = CoCreateInstance(CLSID_CMSH264EncoderMFT, NULL, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&m_encoder));
    if (FAILED(hr) || !m_encoder) return false;

    // Set Low-Latency Rate Control and Quality
    ICodecAPI* pCodecApi = nullptr;
    hr = m_encoder->QueryInterface(IID_PPV_ARGS(&pCodecApi));
    if (SUCCEEDED(hr)) {
        VARIANT var = {0};
        var.vt = VT_BOOL;
        var.boolVal = m_config.lowLatency ? VARIANT_TRUE : VARIANT_FALSE;
        pCodecApi->SetValue(&CODECAPI_AVLowLatencyMode, &var);

        VARIANT varBitrate = {0};
        varBitrate.vt = VT_UI4;
        varBitrate.ulVal = m_config.bitrate;
        pCodecApi->SetValue(&CODECAPI_AVEncCommonMeanBitRate, &varBitrate);
        pCodecApi->Release();
    }

    // Configure Output Media Type (H.264)
    hr = MFCreateMediaType(&m_outputType);
    if (FAILED(hr)) return false;
    m_outputType->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
    m_outputType->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_H264);
    m_outputType->SetUINT32(MF_MT_AVG_BITRATE, m_config.bitrate);
    MFSetAttributeSize(m_outputType, MF_MT_FRAME_SIZE, m_config.width, m_config.height);
    MFSetAttributeRatio(m_outputType, MF_MT_FRAME_RATE, m_config.fps, 1);
    MFSetAttributeRatio(m_outputType, MF_MT_PIXEL_ASPECT_RATIO, 1, 1);
    m_outputType->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive);
    m_outputType->SetUINT32(MF_MT_MPEG2_PROFILE, eAVEncH264VProfile_Base);

    hr = m_encoder->SetOutputType(0, m_outputType, 0);
    if (FAILED(hr)) return false;

    // Configure Input Media Type (NV12 / RGB32)
    hr = MFCreateMediaType(&m_inputType);
    if (FAILED(hr)) return false;
    m_inputType->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
    m_inputType->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_NV12);
    MFSetAttributeSize(m_inputType, MF_MT_FRAME_SIZE, m_config.width, m_config.height);
    MFSetAttributeRatio(m_inputType, MF_MT_FRAME_RATE, m_config.fps, 1);
    MFSetAttributeRatio(m_inputType, MF_MT_PIXEL_ASPECT_RATIO, 1, 1);
    m_inputType->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive);

    hr = m_encoder->SetInputType(0, m_inputType, 0);
    if (FAILED(hr)) return false;

    m_initialized = true;
    return true;
}

bool VideoEncoder::EncodeFrame(void* texturePtr, std::vector<uint8_t>& outBitstream) {
    outBitstream.clear();
    ID3D11Texture2D* texture = static_cast<ID3D11Texture2D*>(texturePtr);
    if (!m_initialized || !m_device || !texture || !m_encoder) return false;

    IMFSample* pSample = nullptr;
    IMFMediaBuffer* pBuffer = nullptr;
    HRESULT hr = MFCreateSample(&pSample);
    if (FAILED(hr)) return false;

    hr = MFCreateDXGISurfaceBuffer(__uuidof(ID3D11Texture2D), texture, 0, FALSE, &pBuffer);
    if (SUCCEEDED(hr)) {
        pSample->AddBuffer(pBuffer);

        hr = m_encoder->ProcessInput(0, pSample, 0);
        if (SUCCEEDED(hr)) {
            MFT_OUTPUT_DATA_BUFFER outputData = {0};
            outputData.dwStreamID = 0;
            DWORD status = 0;
            hr = m_encoder->ProcessOutput(0, 1, &outputData, &status);

            if (hr == S_OK && outputData.pSample) {
                IMFMediaBuffer* pOutBuf = nullptr;
                outputData.pSample->GetBufferByIndex(0, &pOutBuf);
                if (pOutBuf) {
                    BYTE* pData = nullptr;
                    DWORD len = 0;
                    pOutBuf->Lock(&pData, NULL, &len);
                    if (pData && len > 0) {
                        outBitstream.insert(outBitstream.end(), pData, pData + len);
                    }
                    pOutBuf->Unlock();
                    pOutBuf->Release();
                }
                outputData.pSample->Release();
            }
            if (outputData.pEvents) outputData.pEvents->Release();
        }
        pBuffer->Release();
    }
    pSample->Release();

    return !outBitstream.empty();
}

// Applies a new target bitrate to the live H.264 MFT without restarting it.
// Restarting would flush the rate-control state and cause a visible quality
// spike / dropped frames; ICodecAPI lets us retune mid-stream instead.
bool VideoEncoder::SetBitrate(uint32_t bitrate) {
    if (!m_initialized || !m_encoder) return false;

    // Clamp to sane bounds so a bad measurement can't wedge the encoder.
    if (bitrate < kMinBitrate) bitrate = kMinBitrate;
    if (bitrate > kMaxBitrate) bitrate = kMaxBitrate;

    ICodecAPI* pCodecApi = nullptr;
    HRESULT hr = m_encoder->QueryInterface(IID_PPV_ARGS(&pCodecApi));
    if (FAILED(hr) || !pCodecApi) return false;

    VARIANT varBitrate = {0};
    varBitrate.vt = VT_UI4;
    varBitrate.ulVal = bitrate;
    hr = pCodecApi->SetValue(&CODECAPI_AVEncCommonMeanBitRate, &varBitrate);
    pCodecApi->Release();
    if (FAILED(hr)) return false;

    // Keep the media-type metadata consistent so anything reading
    // MF_MT_AVG_BITRATE downstream agrees with the live encoder setting.
    if (m_outputType) m_outputType->SetUINT32(MF_MT_AVG_BITRATE, bitrate);
    m_config.bitrate = bitrate;
    return true;
}

#else
// Cross-platform mock implementation for CI and non-Windows targets
bool VideoEncoder::Initialize(void* devicePtr, const VideoEncoderConfig& config) {
    m_config = config;
    m_initialized = true;
    std::cout << "[VideoEncoder] (Cross-Platform) Initialized video encoder simulator: "
              << m_config.width << "x" << m_config.height << " @" << m_config.fps << "fps" << std::endl;
    return true;
}

bool VideoEncoder::EncodeFrame(void* texturePtr, std::vector<uint8_t>& outBitstream) {
    if (!m_initialized) return false;
    outBitstream.clear();

    // Generate a valid mock H.264 Annex B NAL unit header (0x00, 0x00, 0x00, 0x01, 0x67 for SPS, 0x68 for PPS, 0x65 for IDR)
    const uint8_t mockH264Frame[] = {
        0x00, 0x00, 0x00, 0x01, 0x67, 0x42, 0x00, 0x1f, // Mock SPS
        0x00, 0x00, 0x00, 0x01, 0x68, 0xce, 0x3c, 0x80, // Mock PPS
        0x00, 0x00, 0x00, 0x01, 0x65, 0x88, 0x84, 0x00  // Mock IDR slice
    };
    outBitstream.assign(mockH264Frame, mockH264Frame + sizeof(mockH264Frame));
    return true;
}

// Cross-platform SetBitrate stub: records the rate so adaptive logic can be
// exercised in CI without a real MFT. No encoder to retune on this path.
bool VideoEncoder::SetBitrate(uint32_t bitrate) {
    if (!m_initialized) return false;
    if (bitrate < kMinBitrate) bitrate = kMinBitrate;
    if (bitrate > kMaxBitrate) bitrate = kMaxBitrate;
    m_config.bitrate = bitrate;
    return true;
}
#endif

// Adaptive bitrate recommendation (AIMD congestion-control shape).
// Platform-independent and free of encoder state so it is unit-testable.
//
// Why AIMD: multiplicative decrease reacts fast when the network signals
// congestion (loss or ballooning RTT), which is where overshoot hurts most;
// additive increase probes upward slowly when conditions are clean, avoiding
// the sawtooth oscillation you get from naive linear ramping. This mirrors the
// approach used by WebRTC's congestion controller and is robust to noisy
// measurements.
//
// Inputs:
//   currentBitrate - the present target rate in bits/sec
//   rttMs          - recent round-trip time in milliseconds
//   lossFraction   - recent packet loss as a fraction in [0,1]
// Returns the recommended next bitrate, clamped to [kMinBitrate, kMaxBitrate].
uint32_t VideoEncoder::RecommendBitrate(uint32_t currentBitrate, double rttMs, double lossFraction) {
    // Sanitize inputs so a NaN/negative measurement can't propagate.
    if (currentBitrate < kMinBitrate) currentBitrate = kMinBitrate;
    if (currentBitrate > kMaxBitrate) currentBitrate = kMaxBitrate;
    if (!(lossFraction > 0.0)) lossFraction = 0.0;          // also catches NaN
    if (lossFraction > 1.0) lossFraction = 1.0;
    if (!(rttMs > 0.0)) rttMs = 0.0;                        // also catches NaN

    // Congestion signals: any meaningful loss, or RTT above a 150ms budget
    // (the classic interactive-latency threshold), triggers backoff.
    const bool congested = (lossFraction > 0.02) || (rttMs > 150.0);

    double next = static_cast<double>(currentBitrate);
    if (congested) {
        // Multiplicative decrease, scaled by severity: heavier loss / latency
        // cuts harder (down to a 0.5x floor in one step).
        double severity = lossFraction;                      // 0..1
        if (rttMs > 150.0) {
            // Normalize RTT overshoot into the same 0..1 severity band.
            double rttSeverity = (rttMs - 150.0) / 350.0;    // 500ms+ -> full severity
            if (rttSeverity > severity) severity = rttSeverity;
        }
        if (severity > 1.0) severity = 1.0;
        double factor = 1.0 - 0.5 * severity;                // 1.0 .. 0.5
        next *= factor;
    } else {
        // Additive increase: probe up by 5% of the current rate each step,
        // with a small absolute floor so low rates still climb at a visible pace.
        double increment = next * 0.05;
        if (increment < 50000.0) increment = 50000.0;        // +50kbps floor
        next += increment;
    }

    if (next < kMinBitrate) next = kMinBitrate;
    if (next > kMaxBitrate) next = kMaxBitrate;
    return static_cast<uint32_t>(next);
}
