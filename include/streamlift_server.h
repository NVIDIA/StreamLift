/**
 * @file streamlift_server.h
 * @brief Streamlift server-side API definitions
 */

#ifndef STREAMLIFT_SERVER_H
#define STREAMLIFT_SERVER_H

#include "streamlift_def.h"
#include "streamlift_cuda_buffer.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Server input configuration structure
 */
typedef struct Streamlift_Server_InputConfig
{
    int inWidth;                        ///< Input width
    int inHeight;                       ///< Input height
    Streamlift_Format inFmt;            ///< Input format
    Streamlift_Format outFmt;           ///< Output format
    Streamlift_Preset preset;           ///< Streaming preset
} Streamlift_Server_InputConfig;

/**
 * @brief Server output configuration structure
 */
typedef struct Streamlift_Server_OutputConfig
{
    int outWidth;                        ///< Output width
    int outHeight;                       ///< Output height
    int diffRefPicHint;                   ///< Reference frame hint for H.264/265
} Streamlift_Server_OutputConfig;

/** 
 * @brief Server configuration structure
 */
typedef struct Streamlift_Server_Config
{
    Streamlift_Server_InputConfig inConfig;     ///< Input configuration
    Streamlift_Server_OutputConfig outConfig;   ///< Output configuration
} Streamlift_Server_Config;

/**
 * @brief Initialize the Streamlift server
 * @param context CUDA context
 * @param pConfig Pointer to server configuration
 */
STREAMLIFT_API Streamlift_Error Streamlift_Server_Init(Streamlift_Session *pSession, CUcontext context, Streamlift_Server_Config *pConfig);

/**
 * @brief Process a frame using Streamlift
 * @param session An initialized Streamlift server session
 * @param pInputs Input buffers
 * @param inputCount Number of input buffers
 * @param pOutputs Output buffers
 * @param outputCount Number of output buffers
 * @param runtimeConfig Client runtime configuration
 * @param stream CUDA stream
 */
STREAMLIFT_API Streamlift_Error Streamlift_Server_ProcessFrame(Streamlift_Session session, const Streamlift_CudaBuffer *pInputs, uint32_t inputCount, const Streamlift_CudaBuffer *pOutputs, uint32_t outputCount, Streamlift_RuntimeConfig *runtimeConfig, CUstream stream);

/**
 * @brief Deinitialize the Streamlift server
 * @param pConfig Pointer to server configuration
 */
STREAMLIFT_API Streamlift_Error Streamlift_Server_DeInit(Streamlift_Session *pSession);

/**
 * @brief Get the Streamlift server API version
 * @return Version string in format "major.minor.patch"
 */
STREAMLIFT_API uint32_t Streamlift_Server_GetVersion(void);

#ifdef __cplusplus
}
#endif

#endif // STREAMLIFT_SERVER_H