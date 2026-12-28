/**
 * @file streamlift_def.h
 * @brief Common definitions for Streamlift SDK
 */

#ifndef STREAMLIFT_DEF_H
#define STREAMLIFT_DEF_H
#include <stdint.h>
#include <stddef.h>

#ifdef _WIN32
#define STREAMLIFT_API __declspec(dllexport)
#else
#define STREAMLIFT_API
#ifndef NDEBUG
#define _DEBUG 1
#endif
#endif

#ifdef __cplusplus
extern "C" {
#endif

#define STREAMLIFT_VERSION_MAJOR(x) ((x) >> 24)
#define STREAMLIFT_VERSION_MINOR(x) (((x) >> 16) & 0xFF)
#define STREAMLIFT_VERSION_PATCH(x) ((x) & 0xFFFF)

typedef struct Streamlift_Session_T* Streamlift_Session;

/**
 * @brief Runtime configuration structure
 */
typedef struct Streamlift_RuntimeConfig
{
    size_t size;                        ///< Size of the data (in bytes)
    void *data;                        ///< Data pointer
} Streamlift_RuntimeConfig;

/**
 * @brief Common error codes
 */
typedef enum Streamlift_Error
{
    STREAMLIFT_SUCCESS = 0,                     ///< Operation completed successfully
    STREAMLIFT_ERROR_PRESET_NOT_AVAIL,          ///< No such preset available
    STREAMLIFT_ERROR_INVALID_SESSION,           ///< Invalid session
    STREAMLIFT_ERROR_SESSION_INITIALIZED,       ///< Session already initialized
    STREAMLIFT_ERROR_INPUT_FORMAT_UNSUPPORTED,  ///< Unsupported input format
    STREAMLIFT_ERROR_OUTPUT_FORMAT_UNSUPPORTED, ///< Unsupported output format
    STREAMLIFT_ERROR_INPUT_SIZE_INVALID_MULT2,  ///< Input size is invalid, width and height must be multiple of 2
    STREAMLIFT_ERROR_INPUT_SIZE_INVALID_MULT4,  ///< Input size is invalid, width and height must be multiple of 4
    STREAMLIFT_ERROR_INPUT_SIZE_INVALID_MULT8,  ///< Input size is invalid, width and height must be multiple of 8
    STREAMLIFT_ERROR_INPUT_SIZE_INVALID,        ///< Input size is invalid, width and height must be between 8 and 16384, otherwise, the input size is not supported by the preset
    STREAMLIFT_ERROR_CUDA_CONTEXT_INVALID,      ///< Invalid CUDA context
    STREAMLIFT_ERROR_CUDA_BUFFER_INIT_FAILED,   ///< CUDA buffer init failed
    STREAMLIFT_ERROR_CUDA_CB_INIT_FAILED,       ///< CUDA constant buffer init failed
    STREAMLIFT_ERROR_CUDA,                      ///< CUDA error occurred
    STREAMLIFT_ERROR_D3D_DEVICE_INVALID,        ///< Invalid D3D device
    STREAMLIFT_ERROR_D3D_CONTEXT_INVALID,       ///< Invalid D3D context
    STREAMLIFT_ERROR_D3D_SHADER_COMPILE_FAILED, ///< D3D shader compile failed
    STREAMLIFT_ERROR_D3D_TEXTURE_INIT_FAILED,   ///< D3D texture init failed
    STREAMLIFT_ERROR_D3D_CB_INIT_FAILED,        ///< D3D constant buffer init failed
    STREAMLIFT_ERROR_D3D,                       ///< D3D error occurred
    STREAMLIFT_ERROR_UNKNOWN                    ///< Unknown error occurred
} Streamlift_Error;

/**
 * @brief Streaming algorithm types
 */
typedef enum Streamlift_Preset
{
    STREAMLIFT_PRESET_BYPASS,           ///< Bypass mode - no processing
    STREAMLIFT_PRESET_GAMES_4X_A,       ///< Game streaming mode, 4x preset A
    STREAMLIFT_PRESET_GAMES_4X_B,       ///< Game streaming mode, 4x preset B
    STREAMLIFT_PRESET_GAMES_2X_A,       ///< Game streaming mode, 2x (2:1 vertical) preset A
    STREAMLIFT_PRESET_GAMES_2X_B,       ///< Game streaming mode, 2x (2:1 vertical) preset B
    STREAMLIFT_PRESET_DESKTOP,          ///< Desktop streaming mode
} Streamlift_Preset;

/**
 * @brief Streamlift format types
 */
typedef enum Streamlift_Format
{
    STREAMLIFT_FORMAT_R8G8B8,       ///< RGB format, Inteleaved 8-bit unorm RGB
    STREAMLIFT_FORMAT_R8G8B8A8,     ///< RGBA format, equivalent to DXGI_FORMAT_R8G8B8A8_UNORM
    STREAMLIFT_FORMAT_R32G32B32A32, ///< RGBA format, equivalent to DXGI_FORMAT_R32G32B32A32_FLOAT
    STREAMLIFT_FORMAT_NV12,         ///< NV12 format, equivalent to DXGI_FORMAT_NV12
    STREAMLIFT_FORMAT_R10G10B10A2,  ///< R10G10B10A2 format, equivalent to DXGI_FORMAT_R10G10B10A2_UNORM
} Streamlift_Format;

#ifdef __cplusplus
}
#endif

#endif // STREAMLIFT_DEF_H 