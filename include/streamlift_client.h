/**
 * @file streamlift_client.h
 * @brief Streamlift client-side API definitions
 */

#ifndef STREAMLIFT_CLIENT_H
#define STREAMLIFT_CLIENT_H

#include "streamlift_def.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Client input configuration structure
 */
typedef struct Streamlift_Client_InputConfig
{
    int inWidth;                    ///< Input width
    int inHeight;                   ///< Input height
    Streamlift_Format inFmt;        ///< Input format
    Streamlift_Format outFmt;       ///< Output format
    Streamlift_Preset preset;       ///< Streaming preset
} Streamlift_Client_InputConfig;

/**
 * @brief Client output configuration structure
 */
typedef struct Streamlift_Client_OutputConfig
{
    int outWidth;                        ///< Output width
    int outHeight;                       ///< Output height
} Streamlift_Client_OutputConfig;

/**
 * @brief Client configuration structure
 */
typedef struct Streamlift_Client_Config
{
    Streamlift_Client_InputConfig inConfig; ///< Input configuration
    Streamlift_Client_OutputConfig outConfig; ///< Output configuration
} Streamlift_Client_Config;

/**
 * @brief Deinitialize the Streamlift client
 * @param pSession Pointer to client session
 */
STREAMLIFT_API Streamlift_Error Streamlift_Client_DeInit(Streamlift_Session *pSession);

/**
 * @brief Get the Streamlift client API version
 * @return Version string in format "major.minor.patch"
 */
STREAMLIFT_API uint32_t Streamlift_Client_GetVersion(void);

#ifdef __cplusplus
}
#endif

#endif // STREAMLIFT_CLIENT_H 