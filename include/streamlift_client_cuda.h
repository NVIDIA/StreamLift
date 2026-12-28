/**
 * @file streamlift_client_cuda.h
 * @brief Streamlift client-side CUDA specific API definitions
 */

#ifndef STREAMLIFT_CLIENT_CUDA_H
#define STREAMLIFT_CLIENT_CUDA_H

#include "streamlift_client.h"
#include "streamlift_cuda_buffer.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialize the Streamlift client
 * @param pSession Pointer to client session
 * @param context CUDA context
 * @param pConfig Pointer to client configuration
 */
STREAMLIFT_API Streamlift_Error Streamlift_Client_Init(Streamlift_Session *pSession, CUcontext context, Streamlift_Client_Config *pConfig);

/**
 * @brief Process a frame using Streamlift
 * @param session A client session
 * @param pInputs Input buffers
 * @param inputCount Number of input device pointers
 * @param pOutputs Output buffers
 * @param outputCount Number of output buffers
 * @param runtimeConfig Client runtime configuration
 * @param stream CUDA stream
 */
STREAMLIFT_API Streamlift_Error Streamlift_Client_ProcessFrame(Streamlift_Session session, const Streamlift_CudaBuffer *pInputs, uint32_t inputCount, const Streamlift_CudaBuffer *pOutputs, uint32_t outputCount, Streamlift_RuntimeConfig *runtimeConfig, CUstream stream);

#ifdef __cplusplus
}
#endif

#endif // STREAMLIFT_CLIENT_CUDA_H 