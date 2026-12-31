**Contents**

1. [Overview](#1-overview)
2. [Getting Started](#2-getting-started)
   * [2.1 Application Integration](#21-application-integration)
   * [2.2 Downloading or Cloning the SDK](#22-downloading-or-cloning-the-sdk)
3. [Deinterlacing Presets](#3-deinterlacing-presets)
   * [3.1 Benefits](#31-benefits)
   * [3.2 Comparison](#32-comparison)
   * [3.3 End-to-End latency](#33-end-to-end-latency)
   * [3.4 Quality at 4K](#34-quality-at-4k)
4. [Citation](#4-citation)
5. [Security, Support and License](#5-security-support-and-license)

# 1. Overview

![StreamLift architecture](docs/streamlift_arch.png)

The StreamLift SDK is a collection of neural-assisted pre- and post-processing algorithms, called presets, that are designed to work with standard H.264/H.265 encoders and decoders. Each preset is divided into two components: a server component and a client component. Many presets have both components, while some have only one or the other.

The server part of the application processes the RGB frames, and any other metadata, with the server component (if the preset has one) before passing the processed frames to the NVIDIA NVENC encoder. Some presets integrate closely with NVENC, but only through its public API.

The application transmits the encoded frames, and any metadata, from the server machine to the client machine (the network transport is not part of the SDK). The client machine can decode the incoming stream with any decoder from any vendor. The decoded frames are then post-processed with the client component (if the preset has one) before they are displayed.

| Component | Part of StreamLift SDK |
|---|---|
| StreamLift algorithms (presets) | Core SDK: headers and libraries |
| NVENC and NVDEC integration | Code examples and documentation in [Integration.md](docs/Integration.md) |
| Decoders from other vendors | Not included; the decoded frames must meet [REQUIREMENTS.md](docs/REQUIREMENTS.md) |
| Networking | Not included |

# 2. Getting Started

## 2.1 Application Integration

The StreamLift SDK (version 1.5.3) ships with headers and dynamic link libraries. See [Integration.md](docs/Integration.md) for how to integrate StreamLift into your application. See [REQUIREMENTS.md](docs/REQUIREMENTS.md) for the platform, frame size, format, buffer and encoder requirements.

The headers are in `include/` and the libraries in `libs/<os>/<arch>/<Debug|Release>/`: `libs/windows/x86-64`, `libs/windows/aarch64`, `libs/linux/x86-64` and `libs/linux/aarch64`. The **Release** libraries are tuned for performance, while the **Debug** libraries add verbose error checking and debug symbols.

| Component | Header | Windows | Linux |
|---|---|---|---|
| Server (CUDA) | `streamlift_server.h` | `streamlift_server.lib` / `.dll` | `libstreamlift_server.so` |
| Client (CUDA) | `streamlift_client_cuda.h` | `streamlift_client_cuda.lib` / `.dll` | `libstreamlift_client_cuda.so` |
| Client (D3D11) | `streamlift_client_d3d11.h` | `streamlift_client_d3d11.lib` / `.dll` | - |

## 2.2 Downloading or Cloning the SDK

The simplest way to get the SDK is to download the source code archive (zip or tar.gz) of a release from the [Releases](https://github.com/NVIDIA/StreamLift/releases) page, which includes the libraries.

To clone the repository instead, install [Git LFS](https://git-lfs.com) first, because the libraries are stored with Git LFS.

```bash
git lfs install
git clone https://github.com/NVIDIA/StreamLift.git
```

# 3. Deinterlacing Presets

The deinterlacing presets are:

* `STREAMLIFT_PRESET_GAMES_4X_A` and `STREAMLIFT_PRESET_GAMES_4X_B`: 4x fewer pixels encoded, input downscaled both horizontally and vertically
* `STREAMLIFT_PRESET_GAMES_2X_A` and `STREAMLIFT_PRESET_GAMES_2X_B`: 2x fewer pixels encoded, input downscaled vertically (2:1)
* `STREAMLIFT_PRESET_DESKTOP`: about 3.8x fewer pixels encoded, input downscaled both horizontally and vertically but appends metadata to the frame

All of them have both a server and a client component. The server component lowers the resolution vertically, horizontally or both, so fewer pixels are sent to the encoder. The low-resolution frames go through the standard encoder and decoder, and the client component then upscales them back to full resolution before display.

These presets switch between temporal jitter downscaling and spatial downscaling, depending on whether the pixels in an area are static or moving.

## 3.1 Benefits

* **[Preserves UI quality](#341-static-pixels)**: static elements on the frame, such as the UI, crosshairs and mini-maps, are reconstructed accurately.
* **[Lower latency](#331-typical-end-to-end-4k-latency) or higher encoder/decoder throughput**: the standard encoder and decoder process fewer pixels, which reduces end-to-end latency or increases throughput.
* **[Better encoding quality in macroblock-limited scenarios](#343-mild-gradients)**: the encoder and decoder see a lower-resolution frame, so each macroblock covers a larger area of the original frame (2x2 larger with the 4X presets, 2x taller with the 2X presets) and there are fewer macroblocks to code. This helps in scenes with mild gradients, such as sky, smoke and indoor scenes with large flat walls.

## 3.2 Comparison

| Preset | Target use case | Target Resolution | 4K Quality | 4K Performance\* |
|---|---|---|---|---|
| `STREAMLIFT_PRESET_GAMES_4X_A` | Game streaming<br>(mostly dynamic content) | 4K | **Moving pixels:** 4-5 VMAF below native<br>**Static pixels:** Lossless | RTX 5090: **Server** 0.18 ms, **Client (CUDA)** 0.11 ms<br>RTX Spark: **Server** 0.89 ms, **Client (CUDA)** 0.73 ms<br>Intel 285K iGPU: **Client (D3D)** 3.85 ms |
| `STREAMLIFT_PRESET_GAMES_4X_B` | Game streaming<br>(mostly dynamic content) | 4K | **Moving pixels:** 3-4 VMAF below native<br>**Static pixels:** Lossless | RTX 5090: **Server** 0.18 ms, **Client (CUDA)** 0.14 ms<br>RTX Spark: **Server** 0.89 ms, **Client (CUDA)** 0.83 ms<br>Intel 285K iGPU: **Client (D3D)** 4.08 ms |
| `STREAMLIFT_PRESET_GAMES_2X_A` | Game streaming<br>(mostly dynamic content) | 1080p, 1440p, 4K | **Moving pixels:** 2-3 VMAF below native<br>**Static pixels:** Lossless | RTX 5090: **Server** 0.16 ms, **Client (CUDA)** 0.13 ms<br>RTX Spark: **Server** 0.92 ms, **Client (CUDA)** 0.97 ms<br>Intel 285K iGPU: **Client (D3D)** 4.72 ms |
| `STREAMLIFT_PRESET_GAMES_2X_B` | Game streaming<br>(mostly dynamic content) | 1080p, 1440p, 4K | **Moving pixels:** 2 VMAF below native<br>**Static pixels:** Lossless | RTX 5090: **Server** 0.16 ms, **Client (CUDA)** 0.14 ms<br>RTX Spark: **Server** 0.93 ms, **Client (CUDA)** 1.11 ms<br>Intel 285K iGPU: **Client (D3D)** 5.07 ms |
| `STREAMLIFT_PRESET_DESKTOP` | Desktop streaming<br>(mostly static content) | 1440p, 4K | **Moving pixels:** 1-2 VMAF below native<br>**Static pixels:** Lossless | RTX 5090: **Server** 0.11 ms, **Client (CUDA)** 0.07 ms<br>RTX Spark: **Server** 0.57 ms, **Client (CUDA)** 0.56 ms<br>Intel 285K iGPU: **Client (D3D)** 2.54 ms |

\* Performance is the GPU time of one StreamLift call per frame, with the frame already in GPU memory. It does not include the encoder or the decoder.

## 3.3 End-to-End latency

Time per frame from the 4K server input to the 4K client output, with the frames in GPU memory.
* Encode: RGB to NV12 conversion and NVENC (preset P4, low-latency tuning, CBR at 16 Mbps, two-pass).
* Decode: hardware decode (NVDEC or Windows Media Foundation on Intel) and NV12 to RGB conversion.
* Network, capture and display are not included.

### 3.3.1 Typical end-to-end 4K latency

`STREAMLIFT_PRESET_GAMES_4X_B` with an RTX 5090 server and an Intel 285K iGPU client (detailed data [section 3.3.4](#334-server-rtx-5090-client-intel-285k-igpu)). Total end-to-end latency drops by 53% with H.264 and 17% with H.265 (HEVC) in this server/client configuration. The deinterlacing presets yield favorable results when the encode/decode capacity is weaker than the GPU processing capacity.

![End-to-end 4K latency of GAMES_4X_B with an RTX 5090 server and an Intel 285K iGPU client](docs/latency_5090_igpu_games_4x_b.png)

### 3.3.2 Server: RTX 5090, Client: RTX Spark

| Mode | Codec | Preset | Server component<br>(RTX 5090) | Encode<br>(RTX 5090) | Decode<br>(RTX Spark) | Client component<br>(RTX Spark) | Total | Comment |
|------|-------|--------|------------------|--------|--------|------------------|-------|---------|
| Native 4K streaming<br>(No StreamLift) | H.264 | - | - | 13.03 ms | 2.12 ms | - | 15.15 ms | |
| With StreamLift | H.264 | `GAMES_4X_B` | 0.18 ms | 3.02 ms | 0.82 ms | 0.83 ms | 4.85 ms | 68% lower latency than native |
| With StreamLift | H.264 | `GAMES_2X_B` | 0.16 ms | 6.87 ms | 1.09 ms | 1.11 ms | 9.23 ms | 39% lower latency than native |
| With StreamLift | H.264 | `DESKTOP` | 0.11 ms | 2.90 ms | 0.75 ms | 0.56 ms | 4.32 ms | 71% lower latency than native |
| Native 4K streaming<br>(No StreamLift) | H.265 | - | - | 5.54 ms | 2.32 ms | - | 7.86 ms | |
| With StreamLift | H.265 | `GAMES_4X_B` | 0.18 ms | 3.03 ms | 0.83 ms | 0.83 ms | 4.87 ms | 38% lower latency than native |
| With StreamLift | H.265 | `GAMES_2X_B` | 0.16 ms | 5.45 ms | 1.25 ms | 1.11 ms | 7.97 ms | 1% higher latency than native |
| With StreamLift | H.265 | `DESKTOP` | 0.11 ms | 2.89 ms | 0.79 ms | 0.56 ms | 4.35 ms | 45% lower latency than native |

### 3.3.3 Server: RTX Spark, Client: RTX Spark

| Mode | Codec | Preset | Server component<br>(RTX Spark) | Encode<br>(RTX Spark) | Decode<br>(RTX Spark) | Client component<br>(RTX Spark) | Total | Comment |
|------|-------|--------|------------------|--------|--------|------------------|-------|---------|
| Native 4K streaming<br>(No StreamLift) | H.264 | - | - | 14.70 ms | 2.12 ms | - | 16.82 ms | |
| With StreamLift | H.264 | `GAMES_4X_B` | 0.89 ms | 4.03 ms | 0.82 ms | 0.83 ms | 6.57 ms | 61% lower latency than native |
| With StreamLift | H.264 | `GAMES_2X_B` | 0.93 ms | 7.91 ms | 1.09 ms | 1.11 ms | 11.04 ms | 34% lower latency than native |
| With StreamLift | H.264 | `DESKTOP` | 0.57 ms | 3.85 ms | 0.75 ms | 0.56 ms | 5.73 ms | 66% lower latency than native |
| Native 4K streaming<br>(No StreamLift) | H.265 | - | - | 12.10 ms | 2.32 ms | - | 14.42 ms | |
| With StreamLift | H.265 | `GAMES_4X_B` | 0.89 ms | 4.00 ms | 0.83 ms | 0.83 ms | 6.55 ms | 55% lower latency than native |
| With StreamLift | H.265 | `GAMES_2X_B` | 0.93 ms | 6.81 ms | 1.25 ms | 1.11 ms | 10.10 ms | 30% lower latency than native |
| With StreamLift | H.265 | `DESKTOP` | 0.57 ms | 3.92 ms | 0.79 ms | 0.56 ms | 5.84 ms | 60% lower latency than native |

### 3.3.4 Server: RTX 5090, Client: Intel 285K iGPU

| Mode | Codec | Preset | Server component<br>(RTX 5090) | Encode<br>(RTX 5090) | Decode\*<br>(Intel 285K iGPU) | Client component<br>(Intel 285K iGPU) | Total | Comment |
|------|-------|--------|------------------|--------|--------|------------------|-------|---------|
| Native 4K streaming<br>(No StreamLift) | H.264 | - | - | 13.03 ms | 6.36 ms | - | 19.39 ms | |
| With StreamLift | H.264 | `GAMES_4X_B` | 0.18 ms | 3.02 ms | 1.91 ms | 4.08 ms | 9.19 ms | 53% lower latency than native |
| With StreamLift | H.264 | `GAMES_2X_B` | 0.16 ms | 6.87 ms | 3.33 ms | 5.07 ms | 15.43 ms | 20% lower latency than native |
| With StreamLift | H.264 | `DESKTOP` | 0.11 ms | 2.90 ms | 1.97 ms | 2.54 ms | 7.52 ms | 61% lower latency than native |
| Native 4K streaming<br>(No StreamLift) | H.265 | - | - | 5.54 ms | 5.27 ms | - | 10.81 ms | |
| With StreamLift | H.265 | `GAMES_4X_B` | 0.18 ms | 3.03 ms | 1.68 ms | 4.08 ms | 8.97 ms | 17% lower latency than native |
| With StreamLift | H.265 | `GAMES_2X_B` | 0.16 ms | 5.45 ms | 2.86 ms | 5.07 ms | 13.54 ms | 25% higher latency than native |
| With StreamLift | H.265 | `DESKTOP` | 0.11 ms | 2.89 ms | 1.73 ms | 2.54 ms | 7.27 ms | 33% lower latency than native |

\* Client decode with the Windows Media Foundation decoder on the iGPU.

## 3.4 Quality at 4K

The following sections show the quality of the deinterlacing presets (`GAMES_4X_B`, `GAMES_2X_B`, `DESKTOP`) with and without standard encoding. Each crop is 256x256 pixels from a frame of a 4K video stream, zoomed in 2x for comparison. The No Encoder row passes the server output to the client losslessly. When the encoder is on, we use the following settings:
* H.265 (HEVC) with NVENC, decoded with NVDEC (section 3.4.3 also uses H.264).
* Preset P4, low-latency tuning, CBR with two-pass (full resolution), VBV buffer of one frame.
* 60 fps, P-frames only (no B-frames), infinite GOP, 4 reference frames.

In addition to the deinterlacing presets, we also add the following algorithms for comparison:
* Lanczos: downscaling (1/2 x 1/2) on the server and upscaling (2x2) on the client.
* Reference: native 4K streaming without any server or client pre- or post-processing.

### 3.4.1 Static Pixels

**Scene description:** A fully static toolbar in a 3D modeling application. The stream also contains a 3D model being manipulated in another pane, not shown in the crop.\
**Highlights:** All deinterlacing presets reconstruct thin text elements far more accurately than Lanczos.

![Static pixels: GAMES_4X_B, GAMES_2X_B, DESKTOP, Lanczos and native 4K, without an encoder and with HEVC at 16 and 8 Mbps](docs/quality_static_pixels_maya_hevc.png)

### 3.4.2 Static Pixels with Dynamic Background

**Scene description:** A static game HUD (showing inventory, hotkeys, etc.) over a moving background 3D scene.\
**Highlights:** The text elements, such as "X", "C" and "5", are crisper with `GAMES_4X_B` and `GAMES_2X_B` than with Lanczos.

![Static pixels with dynamic background: GAMES_4X_B, GAMES_2X_B, DESKTOP, Lanczos and native 4K, without an encoder and with HEVC at 40 and 20 Mbps](docs/quality_static_pixels_fortnite_hevc.png)

### 3.4.3 Mild Gradients

**Scene description:** A camera moving through a sky with soft clouds and only mild color gradients.\
**Highlights:** At low bitrates, native 4K streaming (Reference) shows block quantization artifacts. `GAMES_4X_B` codes 4x fewer macroblocks and shows fewer block artifacts.

![Mild gradients: GAMES_4X_B, GAMES_2X_B, DESKTOP, Lanczos and native 4K, without an encoder, with H.264 at 8 and 4 Mbps and with HEVC at 4 Mbps](docs/quality_mild_gradients_farcry6.png)

### 3.4.4 Fully Dynamic Pixels

**Scene description:** A moving game character, with no static pixels.

![Fully dynamic pixels: GAMES_4X_B, GAMES_2X_B, DESKTOP, Lanczos and native 4K, without an encoder and with HEVC at 40 and 20 Mbps](docs/quality_dynamic_pixels_watchdogs_hevc.png)

# 4. Citation

The BibTeX entry is:

```bibtex
@Misc{StreamLift26,
   author =      {Sayantan Datta and Anjul Patney and Dawid Paj{\k{a}}k and Olivier Lapicque},
   title =       {The {StreamLift} {SDK}},
   year =        {2026},
   month =       {12},
   note =        {Version 1.5.3},
   url =         {https://github.com/NVIDIA/StreamLift}
}
```

# 5. Security, Support and License

* Security: report vulnerabilities as described in [SECURITY.md](SECURITY.md). Do not file public issues for security reports.
* Support: experimental. For help, open a GitHub issue.
* License: see [LICENSE.md](LICENSE.md).
