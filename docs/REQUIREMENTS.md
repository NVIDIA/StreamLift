# Requirements

This page lists what StreamLift (SDK 1.5.3) expects from the application: frame sizes and formats, buffer layout, runtime data and encoder settings. See [Integration.md](Integration.md) for code that meets these requirements.

# 1. Platforms

| Component | API | Platforms |
|---|---|---|
| Server | CUDA (driver API context and stream) | Windows x64, Windows ARM64, Linux x86_64, Linux aarch64 |
| Client | CUDA | Windows x64, Windows ARM64, Linux x86_64, Linux aarch64 |
| Client | D3D11 | Windows x64, Windows ARM64 |

* The CUDA server and client need an Ampere or newer GPU and an R580 or newer driver.
* The D3D11 client runs on any D3D11 GPU (shader model 5.0).
* The Linux libraries need glibc 2.34 or newer.

The code in [Integration.md](Integration.md) encodes and decodes with NVENC and NVDEC from the [NVIDIA Video Codec SDK](https://developer.nvidia.com/video-codec-sdk) (13.1).

# 2. Frame sizes and formats

`Streamlift_Server_Init` and `Streamlift_Client_Init` check the size and format, and fill `outConfig` with the output size. Size all buffers from `outConfig`. A session keeps its size and preset; to change either, call `DeInit` and `Init` again.

## 2.1 Server

| Preset | Input size (Width: W, Height: H) | Input format | Output format | Output size |
|---|---|---|---|---|
| `GAMES_4X_A`, `GAMES_4X_B` | W and H multiples of 4 | `R8G8B8A8` | `R8G8B8A8` | W/2 x H/2 |
| `GAMES_2X_A`, `GAMES_2X_B` | W multiple of 2, H multiple of 4 | `R8G8B8A8` | `R8G8B8A8` | W x H/2 |
| `DESKTOP` | W and H multiples of 8 | `R8G8B8A8` | `R8G8B8A8` | (W/2 + side band) x H/2 |
| `BYPASS` | any; even W and H for NV12 output | `R8G8B8A8` | `R8G8B8A8` or `NV12` | W x H |

## 2.2 Client

The client input is the server output, so its size is the server's `outConfig`.

| Preset | Input size (Width: W, Height: H) | Input format | Output format | Output size |
|---|---|---|---|---|
| `GAMES_4X_A`, `GAMES_4X_B` | W and H multiples of 2 | **CUDA:** `R8G8B8A8`<br>**D3D11:** `R8G8B8A8` or `R10G10B10A2` | **CUDA:** `R8G8B8A8`<br>**D3D11:** `R8G8B8A8` or `R32G32B32A32` | 2W x 2H |
| `GAMES_2X_A`, `GAMES_2X_B` | W and H multiples of 2 | as above | as above | W x 2H |
| `DESKTOP` | W and H multiples of 4, including the side band | as above | as above | the original server input size |
| `BYPASS` | any; even W and H for NV12 input | **CUDA:** `NV12` or `R8G8B8A8`<br>**D3D11:** `NV12`, `R8G8B8A8`, `R10G10B10A2` or `R32G32B32A32` | **CUDA:** `R8G8B8A8`<br>**D3D11:** `R8G8B8A8`, `R10G10B10A2` or `R32G32B32A32` | W x H |

Use the same preset on the server and the client.

# 3. Buffers

## 3.1 CUDA buffers

* Every buffer is pitch-linear device memory (`STREAMLIFT_CUDAMEMORYTYPE_DEVICE`).
* `R8G8B8A8` uses 4 bytes per pixel.
* `NV12` is passed as two buffers: the luma plane (1 byte per pixel) and the interleaved UV chroma plane (2 bytes per pair, half height). The planes may share one allocation.
* Each buffer may have its own `rowPitch`, with these rules:

| Buffer | Minimum `rowPitch` | `rowPitch` must be a multiple of |
|---|---|---|
| `R8G8B8A8` | width x 4 | 4 |
| NV12 luma, server output | width | 2 |
| NV12 luma, client input | width | 1 |
| NV12 chroma | width | 2 |

Debug builds return an error for a `rowPitch` that breaks these rules. Release builds do not check them.

## 3.2 D3D11 resources

* Inputs are shader resource views and outputs are unordered access views.
* An `NV12` input is passed as two views of the NV12 texture: `R8_UNORM` for luma and `R8G8_UNORM` for chroma.
* The output texture format must match `outFmt` (for example `DXGI_FORMAT_R8G8B8A8_UNORM` for `R8G8B8A8`).

## 3.3 HUD input

The games presets accept an optional second server input containing only the HUD. It has the same size and format as the frame (`inputCount = 2`). `DESKTOP` takes no HUD input.

# 4. Runtime data

| Preset | Server runtime data | Client runtime data |
|---|---|---|
| Games presets | 3 x `unsigned int`: time index, average QP of the previous encoded frame, Lanczos bias (-100 to 100) | 2 x `unsigned int`: time index, Lanczos bias (-100 to 100) |
| `DESKTOP` | 1 x `unsigned int`: time index | 1 x `unsigned int`: time index |
| `BYPASS` | none | none |

* Increase the time index by one every frame.
* The client must use the time index the server used for the same frame.
* Pass a QP of 0 when there is no encoder feedback.

# 5. Encoder settings

The presets are tuned and tested with the NVENC settings in [Integration.md section 2.2](Integration.md#22-interface-with-nvenc). `DESKTOP` needs two more settings, shown in [section 3.2](Integration.md#32-interface-with-nvenc).
