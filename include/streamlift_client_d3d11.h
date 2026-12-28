/**
 * @file streamlift_client_d3d.h
 * @brief Streamlift client-side D3D11 specific API definitions
 */

#ifndef STREAMLIFT_CLIENT_D3D11_H
#define STREAMLIFT_CLIENT_D3D11_H

#include "streamlift_client.h"
#include <d3d11.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialize the Streamlift client
 * @param pSession Pointer to client session
 * @param pDevice D3D11 device
 * @param pConfig Pointer to client configuration
 */
STREAMLIFT_API Streamlift_Error Streamlift_Client_Init(Streamlift_Session *pSession, ID3D11Device* pDevice, Streamlift_Client_Config *pConfig);

/**
 * @brief Process a frame using Streamlift
 * @param session A client session
 * @param pContext D3D11 device context
 * @param pInputSRV Input shader resource view array
 * @param srvCount Number of input shader resource views
 * @param pOutputUAV Output unordered access view array
 * @param uavCount Number of output unordered access views
 * @param runtimeConfig Client runtime configuration
 */
STREAMLIFT_API Streamlift_Error Streamlift_Client_ProcessFrame(Streamlift_Session session, ID3D11DeviceContext* pContext, ID3D11ShaderResourceView** pInputSRV, uint32_t srvCount, ID3D11UnorderedAccessView** pOutputUAV, uint32_t uavCount, Streamlift_RuntimeConfig *runtimeConfig);

#ifdef __cplusplus
}
#endif

#endif // STREAMLIFT_CLIENT_D3D11_H 