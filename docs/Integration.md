# 1. Integration

This guide shows how to add StreamLift (SDK 1.5.3) to a streaming application. The StreamLift SDK ships with headers and dynamic link libraries. The release libraries are tuned for performance, while the debug libraries add verbose error checking and debug symbols.

## 1.1 Integration Flow

The StreamLift API keeps no global state. All state, including the history that some presets carry from frame to frame, is stored in a session. Each session runs one preset (algorithm), and several sessions can be chained, with the output of one session as the input of the next.

A streaming application chains two sessions on each side: the StreamLift preset, and a bypass preset that converts between RGB and the NV12 format of the video codec:

![StreamLift integration flow](streamlift_integration_flow.png)

Every **session**, on either side, uses the same three functions:
1. **Streamlift_Server/Client_Init:** Called once per preset; initializes a new session that encapsulates the preset. The application fills `config.inConfig`: the preset, the input width and height, and the input and output formats. The function checks the configuration, fills `config.outConfig` with the output width and height, and returns a **session handle**. The parent application uses `outConfig` to size the output buffers.
2. **Streamlift_Server/Client_ProcessFrame:** Processes one or multiple frames; typically called in a loop to continuously process the frames with the selected preset. The application fills the runtime data (`Streamlift_RuntimeConfig`), for example the time index; its layout depends on the preset (see [REQUIREMENTS.md](REQUIREMENTS.md#4-runtime-data)). The function then queues the work on the CUDA stream or the D3D11 device context and returns.
3. **Streamlift_Server/Client_DeInit:** Called once per preset; releases the session's internal resources.

The server and client sessions must agree on three things: the same preset, a client input size equal to the server output size, and other per-frame synchronization data. The parent application should allocate/deallocate and manage the memory required for the input and output of the presets. The application allocates and owns all input and output buffers; the SDK never allocates or frees them.
* **CUDA:** each buffer is described by a `Streamlift_CudaBuffer` with its memory type, device pointer (`pl.pMemory`) and row pitch in bytes (`pl.rowPitch`). The application chooses the row pitch and must allocate at least `rowPitch` x height bytes. An NV12 frame takes two buffers, one for the luma plane and one for the interleaved chroma plane. The row pitch must follow the minimum and alignment rules (see [REQUIREMENTS.md](REQUIREMENTS.md#31-cuda-buffers)).
* **D3D11:** each buffer is a 2D texture. The client reads its inputs through shader resource views (SRVs) and writes its outputs through unordered access views (UAVs). The texture layout is managed by D3D11, so no row pitch is passed (see [REQUIREMENTS.md](REQUIREMENTS.md#32-d3d11-resources)).

The device, buffer and work queue objects passed to the SDK depend on the side and the API:

| Objects | Server | Client (CUDA) | Client (D3D11) |
|---|---|---|---|
| Device | `CUcontext` | `CUcontext` | `ID3D11Device` |
| Buffers | `Streamlift_CudaBuffer` | `Streamlift_CudaBuffer` | SRV (input) and UAV (output) |
| Work queue | `CUstream` | `CUstream` | `ID3D11DeviceContext` |

# 2. Presets `STREAMLIFT_PRESET_GAMES_4X_A/4X_B/2X_A/2X_B`
The integration is identical for all four presets; only the `preset` value changes. A real application should include all four steps (2.1-2.4), but for testing purposes one may skip 2.2 and 2.3.

## 2.1 Server Processing
On Windows, link the server application with `streamlift_server.lib` and ship `streamlift_server.dll`. On Linux, link with `libstreamlift_server.so` for the target architecture (x86_64 or aarch64). The **debug** libraries report more verbose error checks and error codes.

```cpp
#include <cuda.h>
#include "streamlift_server.h"

// Initialize the server preset
Streamlift_Server_Config serverConfig;
serverConfig.inConfig.preset   = STREAMLIFT_PRESET_GAMES_4X_B; // or _4X_A, _2X_A, _2X_B
serverConfig.inConfig.inWidth  = width;
serverConfig.inConfig.inHeight = height;
serverConfig.inConfig.inFmt    = STREAMLIFT_FORMAT_R8G8B8A8;
serverConfig.inConfig.outFmt   = STREAMLIFT_FORMAT_R8G8B8A8;
Streamlift_Session serverSession = nullptr;
if (Streamlift_Server_Init(&serverSession, cuContext, &serverConfig) != STREAMLIFT_SUCCESS) {
    // handle failure, check returned error codes for details
}

bool hasHud = false;                                  // optionally provide an additional RGBA buffer containing only the HUD

// Set up input/output buffers (pitch-linear RGBA, 4 bytes per pixel)
CUdeviceptr inPtr, hudPtr = 0, outPtr;
cuMemAlloc(&inPtr,  serverConfig.inConfig.inWidth * serverConfig.inConfig.inHeight * 4);
cuMemAlloc(&outPtr, serverConfig.outConfig.outWidth * serverConfig.outConfig.outHeight * 4);

Streamlift_CudaBuffer in[2];                          // in[0]: RGBA frame, in[1]: HUD layer, same size and format
in[0].memoryType  = STREAMLIFT_CUDAMEMORYTYPE_DEVICE;
in[0].pl.pMemory  = inPtr;
in[0].pl.rowPitch = serverConfig.inConfig.inWidth * 4;
if (hasHud) {
    cuMemAlloc(&hudPtr, serverConfig.inConfig.inWidth * serverConfig.inConfig.inHeight * 4);
    in[1] = in[0];
    in[1].pl.pMemory = hudPtr;
}

Streamlift_CudaBuffer rgbaOut;
rgbaOut.memoryType  = STREAMLIFT_CUDAMEMORYTYPE_DEVICE;
rgbaOut.pl.pMemory  = outPtr;
rgbaOut.pl.rowPitch = serverConfig.outConfig.outWidth * 4;

// Allocate runtime data
unsigned int serverData[3] = {};
Streamlift_RuntimeConfig serverRuntime = { 3 * sizeof(unsigned int), serverData };

for (uint32_t frameIdx = 0; ; frameIdx++) {
    // Set up runtime data (on the CPU)
    uint32_t prevFrameAvgQp = 0;                      // average QP of the previous encoded frame; set by the encoder in 2.2; keep 0 (default) without it
    int lanczosBias = 0;                              // -100 to 100; biases towards deinterlacing or Lanczos downscaling; default 0
    serverData[0] = frameIdx;                         // time index
    serverData[1] = prevFrameAvgQp;
    serverData[2] = static_cast<unsigned int>(lanczosBias);

    // Optionally copy the frame into in[0] on the GPU, and the HUD layer into in[1] if hasHud.
    // Skip this step if the in[0] and in[1] buffers are already populated.
    cuMemcpyHtoD(inPtr, rgbaSource, serverConfig.inConfig.inWidth * serverConfig.inConfig.inHeight * 4);
    if (hasHud) cuMemcpyHtoD(hudPtr, hudSource, serverConfig.inConfig.inWidth * serverConfig.inConfig.inHeight * 4);

    // Run StreamLift server processing; rgbaOut contains the processed output
    if (Streamlift_Server_ProcessFrame(serverSession, in, hasHud ? 2 : 1, &rgbaOut, 1, &serverRuntime, stream) != STREAMLIFT_SUCCESS) {
        // handle failure, check returned error codes for details
    }
}

Streamlift_Server_DeInit(&serverSession);
cuMemFree(inPtr);
if (hasHud) cuMemFree(hudPtr);
cuMemFree(outPtr);
```

## 2.2 Interface with NVENC
This section shows how to interface with the NVENC encoder. The code snippets show only the additions to section 2.1; unchanged code from section 2.1 is shown as an ellipsis (`...`). For NVENC integration, link the application with `nvencodeapi.lib` on Windows or `libnvidia-encode.so` on Linux, both from the [NVIDIA Video Codec SDK](https://developer.nvidia.com/video-codec-sdk) (13.1).

```cpp
#include "NvEncoder/NvEncoderCuda.h"                 // NvEncoderCuda helper from the Video Codec SDK samples
// StreamLift server includes, as in section 2.1
...

// Initialize the server preset, see section 2.1
...

// Initialize the bypass preset for RGB->NV12 conversion
Streamlift_Server_Config bypassConfig;
bypassConfig.inConfig.preset   = STREAMLIFT_PRESET_BYPASS;
bypassConfig.inConfig.inWidth  = serverConfig.outConfig.outWidth;  // output size of the server preset
bypassConfig.inConfig.inHeight = serverConfig.outConfig.outHeight; // output size of the server preset
bypassConfig.inConfig.inFmt    = STREAMLIFT_FORMAT_R8G8B8A8;       // output format of the server preset
bypassConfig.inConfig.outFmt   = STREAMLIFT_FORMAT_NV12;           // NV12 format required by the encoder
Streamlift_Session bypassSession = nullptr;
if (Streamlift_Server_Init(&bypassSession, cuContext, &bypassConfig) != STREAMLIFT_SUCCESS) {
    // handle failure, check returned error codes for details
}

// Set up input/output buffers for the server preset, see section 2.1
...

// Set up NV12 buffer for RGB->NV12 conversion (luma plane followed by the chroma plane, 1.5 bytes per pixel)
CUdeviceptr nv12Ptr;
cuMemAlloc(&nv12Ptr, bypassConfig.outConfig.outWidth * bypassConfig.outConfig.outHeight * 3 / 2);

Streamlift_CudaBuffer nv12Out[2];                     // nv12Out[0]: luma plane, nv12Out[1]: interleaved UV chroma plane
nv12Out[0].memoryType  = STREAMLIFT_CUDAMEMORYTYPE_DEVICE;
nv12Out[0].pl.pMemory  = nv12Ptr;
nv12Out[0].pl.rowPitch = bypassConfig.outConfig.outWidth;
nv12Out[1] = nv12Out[0];
nv12Out[1].pl.pMemory  = nv12Ptr + bypassConfig.outConfig.outWidth * bypassConfig.outConfig.outHeight;

// Allocate the server preset runtime data, see section 2.1
...

// Allocate the bypass preset runtime data
Streamlift_RuntimeConfig bypassRuntime = { 0, nullptr };

// Create NVENC.
bool useHevc = true;                                  // false for H.264
NvEncoderCuda encoder(cuContext, bypassConfig.outConfig.outWidth, bypassConfig.outConfig.outHeight, NV_ENC_BUFFER_FORMAT_NV12, 0);
NV_ENC_INITIALIZE_PARAMS initializeParams = { NV_ENC_INITIALIZE_PARAMS_VER };
NV_ENC_CONFIG encodeConfig = { NV_ENC_CONFIG_VER };
initializeParams.encodeConfig = &encodeConfig;
encoder.CreateDefaultEncoderParams(&initializeParams, useHevc ? NV_ENC_CODEC_HEVC_GUID : NV_ENC_CODEC_H264_GUID, NV_ENC_PRESET_P4_GUID, NV_ENC_TUNING_INFO_LOW_LATENCY);
encodeConfig.gopLength = NVENC_INFINITE_GOPLENGTH;
encodeConfig.frameIntervalP = 1;
if (useHevc) {
    encodeConfig.encodeCodecConfig.hevcConfig.idrPeriod = NVENC_INFINITE_GOPLENGTH;
    encodeConfig.encodeCodecConfig.hevcConfig.numRefL0 = NV_ENC_NUM_REF_FRAMES_4;
}
else {
    encodeConfig.encodeCodecConfig.h264Config.idrPeriod = NVENC_INFINITE_GOPLENGTH;
    encodeConfig.encodeCodecConfig.h264Config.numRefL0 = NV_ENC_NUM_REF_FRAMES_4;
}
encodeConfig.rcParams.rateControlMode = NV_ENC_PARAMS_RC_CBR;
encodeConfig.rcParams.multiPass = NV_ENC_TWO_PASS_FULL_RESOLUTION;
encodeConfig.rcParams.averageBitRate = bitrateKbps * 1000;  // in bits/sec
initializeParams.frameRateDen = 1;
initializeParams.frameRateNum = fps;
encodeConfig.rcParams.vbvBufferSize = (uint32_t)((encodeConfig.rcParams.averageBitRate * initializeParams.frameRateDen / (float)initializeParams.frameRateNum) * 1.05f);
encodeConfig.rcParams.maxBitRate = encodeConfig.rcParams.averageBitRate;
encodeConfig.rcParams.vbvInitialDelay = encodeConfig.rcParams.vbvBufferSize;
encoder.CreateEncoder(&initializeParams);

uint32_t prevFrameAvgQp = 0;                          // declared outside the loop so that the QP carries over to the next frame
for (uint32_t frameIdx = 0; ; frameIdx++) {
    // Set up runtime data, copy the inputs and run the server preset, see section 2.1
    ...

    // Run the bypass preset; nv12Out contains the NV12 frame for the encoder
    if (Streamlift_Server_ProcessFrame(bypassSession, &rgbaOut, 1, nv12Out, 2, &bypassRuntime, stream) != STREAMLIFT_SUCCESS) {
        // handle failure, check returned error codes for details
    }

    // Copy the NV12 frame into the encoder input frame
    const NvEncInputFrame* encoderInputFrame = encoder.GetNextInputFrame();
    NvEncoderCuda::CopyToDeviceFrame(cuContext,
        (void *)nv12Ptr,
        0,
        (CUdeviceptr)encoderInputFrame->inputPtr,
        (int)encoderInputFrame->pitch,
        encoder.GetEncodeWidth(),
        encoder.GetEncodeHeight(),
        CU_MEMORYTYPE_DEVICE,
        encoderInputFrame->bufferFormat,
        encoderInputFrame->chromaOffsets,
        encoderInputFrame->numChromaPlanes);

    // Encode; EncodeFrame also returns the frame's average QP (NV_ENC_LOCK_BITSTREAM::frameAvgQP) for the next server call
    NV_ENC_PIC_PARAMS picParams = { NV_ENC_PIC_PARAMS_VER };
    picParams.encodePicFlags = frameIdx == 0 ? NV_ENC_PIC_FLAG_FORCEIDR | NV_ENC_PIC_FLAG_OUTPUT_SPSPPS : 0; // the first frame carries the stream headers
    std::vector<NvEncOutputFrame> vPacket;
    encoder.EncodeFrame(vPacket, &picParams, &prevFrameAvgQp);

    // Send the packets in vPacket to the client
}

// Deinitialize the server preset, see section 2.1
...

// Deinitialize the bypass preset and free the NV12 buffer
Streamlift_Server_DeInit(&bypassSession);
cuMemFree(nv12Ptr);
```

## 2.3 Interface with NVDEC
This section shows how to interface with the NVDEC decoder. The code snippets show only the additions to section 2.4.1 (CUDA) or 2.4.2 (D3D11); unchanged code from those sections is shown as an ellipsis (`...`). For NVDEC integration, link the application with `nvcuvid.lib` on Windows or `libnvcuvid.so` on Linux, both from the [NVIDIA Video Codec SDK](https://developer.nvidia.com/video-codec-sdk) (13.1). NVDEC runs on CUDA, so the D3D11 client also needs a CUDA context for the decoder.

### 2.3.1 CUDA

```cpp
#include "NvDecoder/NvDecoder.h"                     // NvDecoder helper from the Video Codec SDK samples
// StreamLift client includes, as in section 2.4.1
...

// Initialize the client preset, see section 2.4.1
...

// Initialize the bypass preset for NV12->RGB conversion
Streamlift_Client_Config bypassConfig;
bypassConfig.inConfig.preset   = STREAMLIFT_PRESET_BYPASS;
bypassConfig.inConfig.inWidth  = decodedWidth;                  // decoded frame size
bypassConfig.inConfig.inHeight = decodedHeight;                 // decoded frame size
bypassConfig.inConfig.inFmt    = STREAMLIFT_FORMAT_NV12;        // NV12 format returned by the decoder
bypassConfig.inConfig.outFmt   = STREAMLIFT_FORMAT_R8G8B8A8;    // input format of the client preset
Streamlift_Session bypassSession = nullptr;
if (Streamlift_Client_Init(&bypassSession, cuContext, &bypassConfig) != STREAMLIFT_SUCCESS) {
    // handle failure, check returned error codes for details
}

// Set up input/output buffers for the client preset, see section 2.4.1
...

// Set up NV12 buffer for NV12->RGB conversion (luma plane followed by the chroma plane, 1.5 bytes per pixel)
CUdeviceptr nv12Ptr;
cuMemAlloc(&nv12Ptr, bypassConfig.inConfig.inWidth * bypassConfig.inConfig.inHeight * 3 / 2);

Streamlift_CudaBuffer nv12In[2];                      // nv12In[0]: luma plane, nv12In[1]: interleaved UV chroma plane
nv12In[0].memoryType  = STREAMLIFT_CUDAMEMORYTYPE_DEVICE;
nv12In[0].pl.pMemory  = nv12Ptr;
nv12In[0].pl.rowPitch = bypassConfig.inConfig.inWidth;
nv12In[1] = nv12In[0];
nv12In[1].pl.pMemory  = nv12Ptr + bypassConfig.inConfig.inWidth * bypassConfig.inConfig.inHeight;

// Allocate the client preset runtime data, see section 2.4.1
...

// Allocate the bypass preset runtime data
Streamlift_RuntimeConfig bypassRuntime = { 0, nullptr };

// Create NVDEC; decoded frames are returned as NV12 frames in host memory
bool useHevc = true;                                  // false for H.264
NvDecoder decoder(cuContext, false, useHevc ? cudaVideoCodec_HEVC : cudaVideoCodec_H264, true);

for (uint32_t frameIdx = 0; ; frameIdx++) {
    // Receive the packets that the server sent for frameIdx (section 2.2) into packet and packetSize, and decode them
    int numFrames = decoder.Decode(packet, packetSize, 0, frameIdx);
    for (int i = 0; i < numFrames; i++) {
        int64_t timeIndex;
        uint8_t* nv12Frame = decoder.GetFrame(&timeIndex); // timeIndex: the frameIdx of the packets this frame was decoded from

        // Copy the decoded frame into the NV12 buffer
        cuMemcpyHtoD(nv12Ptr, nv12Frame, bypassConfig.inConfig.inWidth * bypassConfig.inConfig.inHeight * 3 / 2);

        // Run the bypass preset; rgbaIn contains the RGB frame for the client preset
        if (Streamlift_Client_ProcessFrame(bypassSession, nv12In, 2, &rgbaIn, 1, &bypassRuntime, stream) != STREAMLIFT_SUCCESS) {
            // handle failure, check returned error codes for details
        }

        // Set up runtime data with timeIndex as the time index and run the client preset, see section 2.4.1
        ...
    }
}

// Deinitialize the client preset, see section 2.4.1
...

// Deinitialize the bypass preset and free the NV12 buffer
Streamlift_Client_DeInit(&bypassSession);
cuMemFree(nv12Ptr);
```

### 2.3.2 D3D11

```cpp
#include <cuda.h>
#include "NvDecoder/NvDecoder.h"                     // NvDecoder helper from the Video Codec SDK samples
// StreamLift client includes, as in section 2.4.2
...

// Create the D3D11 device and context and initialize the client preset, see section 2.4.2.
// Set clientConfig.inConfig.inFmt to STREAMLIFT_FORMAT_R10G10B10A2, the output format of the bypass preset.
...

// Initialize the bypass preset for NV12->RGB conversion
Streamlift_Client_Config bypassConfig;
bypassConfig.inConfig.preset   = STREAMLIFT_PRESET_BYPASS;
bypassConfig.inConfig.inWidth  = decodedWidth;                  // decoded frame size
bypassConfig.inConfig.inHeight = decodedHeight;                 // decoded frame size
bypassConfig.inConfig.inFmt    = STREAMLIFT_FORMAT_NV12;        // NV12 format returned by the decoder
bypassConfig.inConfig.outFmt   = STREAMLIFT_FORMAT_R10G10B10A2; // input format of the client preset
Streamlift_Session bypassSession = nullptr;
if (Streamlift_Client_Init(&bypassSession, device, &bypassConfig) != STREAMLIFT_SUCCESS) {
    // handle failure, check returned error codes for details
}

// Set up input/output textures for the client preset, see section 2.4.2.
// Create inTex with DXGI_FORMAT_R10G10B10A2_UNORM to match STREAMLIFT_FORMAT_R10G10B10A2.
...

// Set up NV12 texture for NV12->RGB conversion
D3D11_TEXTURE2D_DESC nv12Desc = {};
nv12Desc.Width            = bypassConfig.inConfig.inWidth;
nv12Desc.Height           = bypassConfig.inConfig.inHeight;
nv12Desc.MipLevels        = 1;
nv12Desc.ArraySize        = 1;
nv12Desc.Format           = DXGI_FORMAT_NV12;
nv12Desc.SampleDesc.Count = 1;
nv12Desc.Usage            = D3D11_USAGE_DYNAMIC;      // written by the CPU every frame
nv12Desc.BindFlags        = D3D11_BIND_SHADER_RESOURCE;
nv12Desc.CPUAccessFlags   = D3D11_CPU_ACCESS_WRITE;
ID3D11Texture2D* nv12Tex;
device->CreateTexture2D(&nv12Desc, nullptr, &nv12Tex);

D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
srvDesc.ViewDimension       = D3D11_SRV_DIMENSION_TEXTURE2D;
srvDesc.Texture2D.MipLevels = 1;
ID3D11ShaderResourceView* nv12Srvs[2];                // nv12Srvs[0]: luma plane, nv12Srvs[1]: interleaved UV chroma plane
srvDesc.Format = DXGI_FORMAT_R8_UNORM;
device->CreateShaderResourceView(nv12Tex, &srvDesc, &nv12Srvs[0]);
srvDesc.Format = DXGI_FORMAT_R8G8_UNORM;
device->CreateShaderResourceView(nv12Tex, &srvDesc, &nv12Srvs[1]);

ID3D11UnorderedAccessView* rgbInUav;                  // the bypass preset writes the client input inTex through an unordered access view
device->CreateUnorderedAccessView(inTex, nullptr, &rgbInUav);

// Allocate the client preset runtime data, see section 2.4.2
...

// Allocate the bypass preset runtime data
Streamlift_RuntimeConfig bypassRuntime = { 0, nullptr };

// Create NVDEC on a CUDA context of the same GPU; decoded frames are returned as NV12 frames in host memory
bool useHevc = true;                                  // false for H.264
NvDecoder decoder(cuContext, false, useHevc ? cudaVideoCodec_HEVC : cudaVideoCodec_H264, true);

for (uint32_t frameIdx = 0; ; frameIdx++) {
    // Receive the packets that the server sent for frameIdx (section 2.2) into packet and packetSize, and decode them
    int numFrames = decoder.Decode(packet, packetSize, 0, frameIdx);
    for (int i = 0; i < numFrames; i++) {
        int64_t timeIndex;
        uint8_t* nv12Frame = decoder.GetFrame(&timeIndex); // timeIndex: the frameIdx of the packets this frame was decoded from

        // Copy the decoded frame into the NV12 texture row by row (luma rows followed by chroma rows)
        D3D11_MAPPED_SUBRESOURCE mapped;
        if (SUCCEEDED(context->Map(nv12Tex, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
            const UINT width = bypassConfig.inConfig.inWidth;
            const UINT rows  = bypassConfig.inConfig.inHeight * 3 / 2;
            for (UINT row = 0; row < rows; row++)
                std::memcpy((uint8_t*)mapped.pData + row * mapped.RowPitch, nv12Frame + row * width, width);
            context->Unmap(nv12Tex, 0);
        }

        // Run the bypass preset; inTex contains the RGB frame for the client preset
        if (Streamlift_Client_ProcessFrame(bypassSession, context, nv12Srvs, 2, &rgbInUav, 1, &bypassRuntime) != STREAMLIFT_SUCCESS) {
            // handle failure, check returned error codes for details
        }

        // Set up runtime data with timeIndex as the time index and run the client preset, see section 2.4.2
        ...
    }
}

// Deinitialize the client preset, see section 2.4.2
...

// Deinitialize the bypass preset and release the NV12 texture and views
Streamlift_Client_DeInit(&bypassSession);
nv12Srvs[0]->Release();
nv12Srvs[1]->Release();
rgbInUav->Release();
nv12Tex->Release();
```

## 2.4 Client Processing

### 2.4.1 CUDA
On Windows, link the client application with `streamlift_client_cuda.lib` and ship `streamlift_client_cuda.dll`. On Linux, link with `libstreamlift_client_cuda.so` for the target architecture (x86_64 or aarch64).

```cpp
#include <cuda.h>
#include "streamlift_client_cuda.h"

// Initialize the client preset
Streamlift_Client_Config clientConfig;
clientConfig.inConfig.preset   = STREAMLIFT_PRESET_GAMES_4X_B;    // must match the server preset
clientConfig.inConfig.inWidth  = serverOutWidth;                  // output size of the server preset, usually the same as decodedWidth
clientConfig.inConfig.inHeight = serverOutHeight;                 // output size of the server preset, usually the same as decodedHeight
clientConfig.inConfig.inFmt    = STREAMLIFT_FORMAT_R8G8B8A8;
clientConfig.inConfig.outFmt   = STREAMLIFT_FORMAT_R8G8B8A8;
Streamlift_Session clientSession = nullptr;
if (Streamlift_Client_Init(&clientSession, cuContext, &clientConfig) != STREAMLIFT_SUCCESS) {
    // handle failure, check returned error codes for details
}

// Set up input/output buffers (pitch-linear RGBA, 4 bytes per pixel)
CUdeviceptr inPtr, outPtr;
cuMemAlloc(&inPtr,  clientConfig.inConfig.inWidth * clientConfig.inConfig.inHeight * 4);
cuMemAlloc(&outPtr, clientConfig.outConfig.outWidth * clientConfig.outConfig.outHeight * 4);

Streamlift_CudaBuffer rgbaIn;
rgbaIn.memoryType  = STREAMLIFT_CUDAMEMORYTYPE_DEVICE;
rgbaIn.pl.pMemory  = inPtr;
rgbaIn.pl.rowPitch = clientConfig.inConfig.inWidth * 4;

Streamlift_CudaBuffer rgbaOut;
rgbaOut.memoryType  = STREAMLIFT_CUDAMEMORYTYPE_DEVICE;
rgbaOut.pl.pMemory  = outPtr;
rgbaOut.pl.rowPitch = clientConfig.outConfig.outWidth * 4;

// Allocate runtime data
unsigned int clientData[2] = {};
Streamlift_RuntimeConfig clientRuntime = { 2 * sizeof(unsigned int), clientData };

for (uint32_t frameIdx = 0; ; frameIdx++) {
    // Set up runtime data (on the CPU)
    int lanczosBias = 0;                              // -100 to 100; biases towards StreamLift or Lanczos upscaling; default 0
    clientData[0] = frameIdx;                         // time index; same as the server time index for this frame
    clientData[1] = static_cast<unsigned int>(lanczosBias);

    // Optionally copy the decoded frame into rgbaIn on the GPU.
    // Skip this step if rgbaIn is already populated, e.g. by the bypass preset in 2.3.
    cuMemcpyHtoD(inPtr, rgbaDecoded, clientConfig.inConfig.inWidth * clientConfig.inConfig.inHeight * 4);

    // Run StreamLift client processing; rgbaOut contains the upscaled output
    if (Streamlift_Client_ProcessFrame(clientSession, &rgbaIn, 1, &rgbaOut, 1, &clientRuntime, stream) != STREAMLIFT_SUCCESS) {
        // handle failure, check returned error codes for details
    }
}

Streamlift_Client_DeInit(&clientSession);
cuMemFree(inPtr);
cuMemFree(outPtr);
```

### 2.4.2 D3D11

The D3D11 client is available on Windows only. Link the client application with `streamlift_client_d3d11.lib` and `d3d11.lib`, and ship `streamlift_client_d3d11.dll`. It takes the same configuration and runtime data as 2.4.1, with a D3D11 device and context instead of a CUDA context and stream, and shader resource and unordered access views instead of CUDA buffers.

```cpp
#include <d3d11.h>
#include "streamlift_client_d3d11.h"

// Create a new D3D11 device and its immediate context (placeholder, e.g. a wrapper around D3D11CreateDevice)
ID3D11Device*        device  = nullptr;
ID3D11DeviceContext* context = nullptr;
CreateD3D11Device(&device, &context);

// Initialize the client preset
Streamlift_Client_Config clientConfig;
clientConfig.inConfig.preset   = STREAMLIFT_PRESET_GAMES_4X_B;    // must match the server preset
clientConfig.inConfig.inWidth  = serverOutWidth;                  // output size of the server preset, usually the same as decodedWidth
clientConfig.inConfig.inHeight = serverOutHeight;                 // output size of the server preset, usually the same as decodedHeight
clientConfig.inConfig.inFmt    = STREAMLIFT_FORMAT_R8G8B8A8;      // STREAMLIFT_FORMAT_R10G10B10A2 when the input comes from the bypass preset in 2.3
clientConfig.inConfig.outFmt   = STREAMLIFT_FORMAT_R8G8B8A8;
Streamlift_Session clientSession = nullptr;
if (Streamlift_Client_Init(&clientSession, device, &clientConfig) != STREAMLIFT_SUCCESS) {
    // handle failure, check returned error codes for details
}

// Set up input/output textures (RGBA, 4 bytes per pixel)
D3D11_TEXTURE2D_DESC texDesc = {};
texDesc.Width            = clientConfig.inConfig.inWidth;
texDesc.Height           = clientConfig.inConfig.inHeight;
texDesc.MipLevels        = 1;
texDesc.ArraySize        = 1;
texDesc.Format           = DXGI_FORMAT_R8G8B8A8_UNORM;     // DXGI_FORMAT_R10G10B10A2_UNORM for STREAMLIFT_FORMAT_R10G10B10A2
texDesc.SampleDesc.Count = 1;
texDesc.Usage            = D3D11_USAGE_DEFAULT;
texDesc.BindFlags        = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_UNORDERED_ACCESS;
ID3D11Texture2D *inTex, *outTex;
device->CreateTexture2D(&texDesc, nullptr, &inTex);
texDesc.Width  = clientConfig.outConfig.outWidth;
texDesc.Height = clientConfig.outConfig.outHeight;
texDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
device->CreateTexture2D(&texDesc, nullptr, &outTex);

ID3D11ShaderResourceView*  rgbaInSrv;                 // the client reads its input through a shader resource view
ID3D11UnorderedAccessView* rgbaOutUav;                // and writes its output through an unordered access view
device->CreateShaderResourceView(inTex, nullptr, &rgbaInSrv);
device->CreateUnorderedAccessView(outTex, nullptr, &rgbaOutUav);

// Allocate runtime data
unsigned int clientData[2] = {};
Streamlift_RuntimeConfig clientRuntime = { 2 * sizeof(unsigned int), clientData };

for (uint32_t frameIdx = 0; ; frameIdx++) {
    // Set up runtime data (on the CPU)
    int lanczosBias = 0;                              // -100 to 100; biases towards StreamLift or Lanczos upscaling; default 0
    clientData[0] = frameIdx;                         // time index; same as the server time index for this frame
    clientData[1] = static_cast<unsigned int>(lanczosBias);

    // Optionally copy the decoded frame into inTex on the GPU.
    // Skip this step if inTex is already populated, e.g. by the bypass preset in 2.3.
    context->UpdateSubresource(inTex, 0, nullptr, rgbaDecoded, clientConfig.inConfig.inWidth * 4, 0);

    // Run StreamLift client processing; outTex contains the upscaled output
    if (Streamlift_Client_ProcessFrame(clientSession, context, &rgbaInSrv, 1, &rgbaOutUav, 1, &clientRuntime) != STREAMLIFT_SUCCESS) {
        // handle failure, check returned error codes for details
    }
}

Streamlift_Client_DeInit(&clientSession);
rgbaInSrv->Release();
rgbaOutUav->Release();
inTex->Release();
outTex->Release();
```

# 3. `STREAMLIFT_PRESET_DESKTOP`
The integration follows section 2. The subsections below show only the changes; unchanged code from section 2 is shown as an ellipsis (`...`).

## 3.1 Server Processing
```cpp
// Initialize the server preset, as in section 2.1, with the desktop preset
serverConfig.inConfig.preset   = STREAMLIFT_PRESET_DESKTOP;
...

// Set up input/output buffers, as in section 2.1, without the HUD buffer (hasHud = false)
...

// Allocate runtime data: the time index only
unsigned int serverData[1] = {};
Streamlift_RuntimeConfig serverRuntime = { sizeof(unsigned int), serverData };

for (uint32_t frameIdx = 0; ; frameIdx++) {
    // Set up runtime data (on the CPU)
    serverData[0] = frameIdx;                         // time index

    // Copy the frame into in[0] and run the server preset with one input, see section 2.1
    ...
}

// Deinitialize the server preset and free the buffers, see section 2.1
...
```

## 3.2 Interface with NVENC
The desktop preset needs two extra encoder settings: reference picture list modification for HEVC, and a reference picture hint on every frame for H.264 and HEVC. It does not use the frame QP. The other encoder settings are the same as in section 2.2.

```cpp
// Create NVENC, as in section 2.2, and for HEVC also enable reference picture list modification
...
if (useHevc) {
    encodeConfig.encodeCodecConfig.hevcConfig.idrPeriod = NVENC_INFINITE_GOPLENGTH;
    encodeConfig.encodeCodecConfig.hevcConfig.numRefL0 = NV_ENC_NUM_REF_FRAMES_4;
    encodeConfig.encodeCodecConfig.hevcConfig.enableRefPicListModification = 1;  // <-- new, required for the desktop preset
}
...
encoder.CreateEncoder(&initializeParams);

for (uint32_t frameIdx = 0; ; frameIdx++) {
    // Run the server and bypass presets and copy the NV12 frame into the encoder input frame, see section 2.2
    ...

    // Encode with the reference picture hint, H.264 and HEVC
    NV_ENC_PIC_PARAMS picParams = { NV_ENC_PIC_PARAMS_VER };
    picParams.encodePicFlags = frameIdx == 0 ? NV_ENC_PIC_FLAG_FORCEIDR | NV_ENC_PIC_FLAG_OUTPUT_SPSPPS : 0; // the first frame carries the stream headers
    picParams.diffPicNumHint = 4;                     // <-- new, required for the desktop preset
    std::vector<NvEncOutputFrame> vPacket;
    encoder.EncodeFrame(vPacket, &picParams);        

    // Send the packets in vPacket to the client
}
```

## 3.3 Interface with NVDEC
Same as section 2.3.

### 3.3.1 CUDA
Same as section 2.3.1.

### 3.3.2 D3D11
Same as section 2.3.2.

## 3.4 Client Processing

### 3.4.1 CUDA
```cpp
// Initialize the client preset, as in section 2.4.1, with the desktop preset
clientConfig.inConfig.preset   = STREAMLIFT_PRESET_DESKTOP;       // must match the server preset
...

// Set up input/output buffers, see section 2.4.1
...

// Allocate runtime data: the time index only
unsigned int clientData[1] = {};
Streamlift_RuntimeConfig clientRuntime = { sizeof(unsigned int), clientData };

for (uint32_t frameIdx = 0; ; frameIdx++) {
    // Set up runtime data (on the CPU)
    clientData[0] = frameIdx;                         // time index; same as the server time index for this frame

    // Copy the decoded frame into rgbaIn and run the client preset, see section 2.4.1
    ...
}

// Deinitialize the client preset and free the buffers, see section 2.4.1
...
```

### 3.4.2 D3D11
Same changes as section 3.4.1, applied to section 2.4.2.
