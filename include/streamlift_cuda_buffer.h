#ifndef STREAMLIFT_CUDA_BUFFER_H
#define STREAMLIFT_CUDA_BUFFER_H
#include <cuda.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief CUDA memory types
 */
typedef enum Streamlift_CudaMemoryType
{
    STREAMLIFT_CUDAMEMORYTYPE_UNDEFINED = 0, ///< Undefined memory type
    STREAMLIFT_CUDAMEMORYTYPE_DEVICE,        ///< CUDA device memory type
    STREAMLIFT_CUDAMEMORYTYPE_HOST           ///< CUDA host memory type
} Streamlift_CudaMemoryType;

/**
 * @brief Cuda buffer struct definition
 */
typedef struct Streamlift_CudaBuffer
{
    Streamlift_CudaMemoryType memoryType;
    union
    {
        struct
        {
            CUdeviceptr pMemory;    ///< Pointer to the memory
            size_t rowPitch;        ///< Row pitch in bytes
        } pl;                       ///< Pitch linear memory
    };
} Streamlift_CudaBuffer;

#ifdef __cplusplus
}
#endif

#endif