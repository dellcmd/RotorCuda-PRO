/*
 * This file is part of the VanitySearch distribution (https://github.com/JeanLucPons/VanitySearch).
 * Copyright (c) 2019 Jean Luc PONS.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, version 3.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <http://www.gnu.org/licenses/>.
*/

#include "GPUEngine.h"
#include <cuda.h>
#include <cuda_runtime.h>
#include <device_launch_parameters.h>

#include <stdint.h>
#include "../hash/sha256.h"
#include "../hash/ripemd160.h"
#include "../Timer.h"

#include "GPUMath.h"
#include "GPUHash.h"
#include "GPUBase58.h"
#include "GPUCompute.h"

// ---------------------------------------------------------------------------------------
#define CudaSafeCall( err ) __cudaSafeCall( err, __FILE__, __LINE__ )

inline void __cudaSafeCall(cudaError err, const char* file, const int line)
{
	if (cudaSuccess != err)
	{
		fprintf(stderr, "cudaSafeCall() failed at %s:%i : %s\n", file, line, cudaGetErrorString(err));
		exit(-1);
	}
	return;
}

// ---------------------------------------------------------------------------------------

// mode multiple addresses
__global__ void compute_keys_mode_ma(uint32_t mode, uint8_t* bloomLookUp, int BLOOM_BITS, uint8_t BLOOM_HASHES,
	uint64_t* keys, uint32_t maxFound, uint32_t* found)
{

	int xPtr = (blockIdx.x * blockDim.x) * 8;
	int yPtr = xPtr + 4 * blockDim.x;
	ComputeKeysSEARCH_MODE_MA(mode, keys + xPtr, keys + yPtr, bloomLookUp, BLOOM_BITS, BLOOM_HASHES, maxFound, found);

}

__global__ void compute_keys_comp_mode_ma(uint32_t mode, uint8_t* bloomLookUp, int BLOOM_BITS, uint8_t BLOOM_HASHES, uint64_t* keys,
	uint32_t maxFound, uint32_t* found)
{

	int xPtr = (blockIdx.x * blockDim.x) * 8;
	int yPtr = xPtr + 4 * blockDim.x;
	ComputeKeysSEARCH_MODE_MA(mode, keys + xPtr, keys + yPtr, bloomLookUp, BLOOM_BITS, BLOOM_HASHES, maxFound, found);

}

// mode single address
__global__ void compute_keys_mode_sa(uint32_t mode, uint32_t* hash160, uint64_t* keys, uint32_t maxFound, uint32_t* found)
{

	int xPtr = (blockIdx.x * blockDim.x) * 8;
	int yPtr = xPtr + 4 * blockDim.x;
	ComputeKeysSEARCH_MODE_SA(mode, keys + xPtr, keys + yPtr, hash160, maxFound, found);

}

__global__ void compute_keys_comp_mode_sa(uint64_t* keys, uint32_t maxFound, uint32_t* found)
{

	int xPtr = (blockIdx.x * blockDim.x) * 8;
	int yPtr = xPtr + 4 * blockDim.x;
	ComputeKeysCompSEARCH_MODE_SA(keys + xPtr, keys + yPtr, maxFound, found);

}

__global__ void compute_keys_comp_mode_sa_pfx1(uint64_t* keys, uint32_t maxFound, uint32_t* found)
{

	int xPtr = (blockIdx.x * blockDim.x) * 8;
	int yPtr = xPtr + 4 * blockDim.x;
	ComputeKeysCompSEARCH_MODE_SA_PFX1(keys + xPtr, keys + yPtr, maxFound, found);

}

__global__ void compute_keys_comp_mode_sa_pfx2(uint64_t* keys, uint32_t maxFound, uint32_t* found)
{

	int xPtr = (blockIdx.x * blockDim.x) * 8;
	int yPtr = xPtr + 4 * blockDim.x;
	ComputeKeysCompSEARCH_MODE_SA_PFX2(keys + xPtr, keys + yPtr, maxFound, found);

}

__global__ void compute_keys_comp_mode_sa_pfx(uint64_t* keys, uint32_t maxFound, uint32_t* found)
{

	int xPtr = (blockIdx.x * blockDim.x) * 8;
	int yPtr = xPtr + 4 * blockDim.x;
	ComputeKeysCompSEARCH_MODE_SA_PFX(keys + xPtr, keys + yPtr, maxFound, found);

}

// mode multiple x points
__global__ void compute_keys_comp_mode_mx(uint32_t mode, uint8_t* bloomLookUp, int BLOOM_BITS, uint8_t BLOOM_HASHES, uint64_t* keys,
	uint32_t maxFound, uint32_t* found)
{

	int xPtr = (blockIdx.x * blockDim.x) * 8;
	int yPtr = xPtr + 4 * blockDim.x;
	ComputeKeysSEARCH_MODE_MX(mode, keys + xPtr, keys + yPtr, bloomLookUp, BLOOM_BITS, BLOOM_HASHES, maxFound, found);

}

// mode single x point
__global__ void compute_keys_comp_mode_sx(uint32_t mode, uint32_t* xpoint, uint64_t* keys, uint32_t maxFound, uint32_t* found)
{

	int xPtr = (blockIdx.x * blockDim.x) * 8;
	int yPtr = xPtr + 4 * blockDim.x;
	ComputeKeysSEARCH_MODE_SX(mode, keys + xPtr, keys + yPtr, xpoint, maxFound, found);

}

// ---------------------------------------------------------------------------------------
// ethereum

__global__ void compute_keys_mode_eth_ma(uint8_t* bloomLookUp, int BLOOM_BITS, uint8_t BLOOM_HASHES, uint64_t* keys,
	uint32_t maxFound, uint32_t* found)
{

	int xPtr = (blockIdx.x * blockDim.x) * 8;
	int yPtr = xPtr + 4 * blockDim.x;
	ComputeKeysSEARCH_ETH_MODE_MA(keys + xPtr, keys + yPtr, bloomLookUp, BLOOM_BITS, BLOOM_HASHES, maxFound, found);

}

__global__ void compute_keys_mode_eth_sa(uint32_t* hash, uint64_t* keys, uint32_t maxFound, uint32_t* found)
{

	int xPtr = (blockIdx.x * blockDim.x) * 8;
	int yPtr = xPtr + 4 * blockDim.x;
	ComputeKeysSEARCH_ETH_MODE_SA(keys + xPtr, keys + yPtr, hash, maxFound, found);

}

// ---------------------------------------------------------------------------------------

using namespace std;

int _ConvertSMVer2Cores(int major, int minor)
{

	// Defines for GPU Architecture types (using the SM version to determine
	// the # of cores per SM
	typedef struct {
		int SM;  // 0xMm (hexidecimal notation), M = SM Major version,
		// and m = SM minor version
		int Cores;
	} sSMtoCores;

	sSMtoCores nGpuArchCoresPerSM[] = {
		{0x20, 32}, // Fermi Generation (SM 2.0) GF100 class
		{0x21, 48}, // Fermi Generation (SM 2.1) GF10x class
		{0x30, 192},
		{0x32, 192},
		{0x35, 192},
		{0x37, 192},
		{0x50, 128},
		{0x52, 128},
		{0x53, 128},
		{0x60,  64},
		{0x61, 128},
		{0x62, 128},
		{0x70,  64},
		{0x72,  64},
		{0x75,  64},
		{0x80,  64},
		{0x86, 128},
		{0x87, 128},
		{0x89, 128},
		{0x90, 128},
		{0xA0, 128},
		{0xC0, 128},
		{0xC1, 128},
		{-1, -1}
	};

	int index = 0;

	while (nGpuArchCoresPerSM[index].SM != -1) {
		if (nGpuArchCoresPerSM[index].SM == ((major << 4) + minor)) {
			return nGpuArchCoresPerSM[index].Cores;
		}

		index++;
	}

	return (major >= 9) ? 128 : 0;

}

// ----------------------------------------------------------------------------

GPUEngine::GPUEngine(Secp256K1* secp, int nbThreadGroup, int nbThreadPerGroup, int gpuId, uint32_t maxFound,
	int searchMode, int compMode, int coinType, int64_t BLOOM_SIZE, uint64_t BLOOM_BITS,
	uint8_t BLOOM_HASHES, const uint8_t* BLOOM_DATA, uint8_t* DATA, uint64_t TOTAL_COUNT, bool rKey)
{

	// Initialise CUDA
	this->gpuId = gpuId;
	this->nbThreadPerGroup = nbThreadPerGroup;
	this->searchMode = searchMode;
	this->compMode = compMode;
	this->coinType = coinType;
	this->rKey = rKey;

	this->BLOOM_SIZE = BLOOM_SIZE;
	this->BLOOM_BITS = BLOOM_BITS;
	this->BLOOM_HASHES = BLOOM_HASHES;
	this->DATA = DATA;
	this->TOTAL_COUNT = TOTAL_COUNT;

	initialised = false;

	int deviceCount = 0;
	CudaSafeCall(cudaGetDeviceCount(&deviceCount));

	// This function call returns 0 if there are no CUDA capable devices.
	if (deviceCount == 0) {
		printf("GPUEngine: There are no available device(s) that support CUDA\n");
		return;
	}

	CudaSafeCall(cudaSetDevice(gpuId));

	cudaDeviceProp deviceProp;
	CudaSafeCall(cudaGetDeviceProperties(&deviceProp, gpuId));

	if (nbThreadGroup == -1)
		nbThreadGroup = deviceProp.multiProcessorCount * ((nbThreadPerGroup >= 256) ? 4 : 8);

	this->nbThread = nbThreadGroup * nbThreadPerGroup;
	this->totalCudaCores = deviceProp.multiProcessorCount * _ConvertSMVer2Cores(deviceProp.major, deviceProp.minor);
	if (this->totalCudaCores <= 0) this->totalCudaCores = deviceProp.multiProcessorCount * 64;
	this->maxFound = maxFound;
	this->outputSize = (maxFound * ITEM_SIZE_A + 4);
	if (this->searchMode == (int)SEARCH_MODE_MX)
		this->outputSize = (maxFound * ITEM_SIZE_X + 4);

	char tmp[512];
	sprintf(tmp, "GPU #%d %s (%dx%d cores) Grid(%dx%d)",
		gpuId, deviceProp.name, deviceProp.multiProcessorCount,
		_ConvertSMVer2Cores(deviceProp.major, deviceProp.minor),
		nbThread / nbThreadPerGroup,
		nbThreadPerGroup);
	deviceName = std::string(tmp);

	// Prefer L1 (We do not use __shared__ at all)
	CudaSafeCall(cudaDeviceSetCacheConfig(cudaFuncCachePreferL1));

	size_t stackSize = (GRP_SIZE <= 512) ? 20480 : ((GRP_SIZE <= 1024) ? 36864 : 69632);
	CudaSafeCall(cudaDeviceSetLimit(cudaLimitStackSize, stackSize));

	cudaStream_t st = nullptr;
	cudaStream_t rbSt = nullptr;
	cudaEvent_t ev0 = nullptr, ev1 = nullptr;
	CudaSafeCall(cudaStreamCreateWithFlags(&st, cudaStreamNonBlocking));
	CudaSafeCall(cudaStreamCreateWithFlags(&rbSt, cudaStreamNonBlocking));
	CudaSafeCall(cudaEventCreateWithFlags(&ev0, cudaEventDisableTiming | cudaEventBlockingSync));
	CudaSafeCall(cudaEventCreateWithFlags(&ev1, cudaEventDisableTiming | cudaEventBlockingSync));
	cudaStream = (void*)st;
	cudaReadbackStream = (void*)rbSt;
	cudaEvt[0] = (void*)ev0;
	cudaEvt[1] = (void*)ev1;
	curBuf = 0;

	// Allocate memory (double-buffered output for zero-gap async GPU pipelining)
	CudaSafeCall(cudaMalloc((void**)&inputKey, nbThread * 32 * 2));
	CudaSafeCall(cudaHostAlloc(&inputKeyPinned, nbThread * 32 * 2, cudaHostAllocWriteCombined));

	for (int b = 0; b < 2; b++) {
		CudaSafeCall(cudaMalloc((void**)&outputBuffer[b], outputSize));
		CudaSafeCall(cudaHostAlloc(&outputBufferPinned[b], outputSize, cudaHostAllocDefault));
	}

	CudaSafeCall(cudaMalloc((void**)&inputBloomLookUp, BLOOM_SIZE));
	CudaSafeCall(cudaHostAlloc(&inputBloomLookUpPinned, BLOOM_SIZE, cudaHostAllocWriteCombined));

	memcpy(inputBloomLookUpPinned, BLOOM_DATA, BLOOM_SIZE);

	CudaSafeCall(cudaMemcpy(inputBloomLookUp, inputBloomLookUpPinned, BLOOM_SIZE, cudaMemcpyHostToDevice));
	CudaSafeCall(cudaFreeHost(inputBloomLookUpPinned));
	inputBloomLookUpPinned = NULL;

	// generator table
	InitGenratorTable(secp);


	CudaSafeCall(cudaGetLastError());

	compMode = SEARCH_COMPRESSED;
	initialised = true;

}

// ----------------------------------------------------------------------------

GPUEngine::GPUEngine(Secp256K1* secp, int nbThreadGroup, int nbThreadPerGroup, int gpuId, uint32_t maxFound,
	int searchMode, int compMode, int coinType, const uint32_t* hashORxpoint, bool rKey)
{

	// Initialise CUDA
	this->gpuId = gpuId;
	this->nbThreadPerGroup = nbThreadPerGroup;
	this->searchMode = searchMode;
	this->compMode = compMode;
	this->coinType = coinType;
	this->rKey = rKey;

	initialised = false;

	int deviceCount = 0;
	CudaSafeCall(cudaGetDeviceCount(&deviceCount));

	// This function call returns 0 if there are no CUDA capable devices.
	if (deviceCount == 0) {
		printf("GPUEngine: There are no available device(s) that support CUDA\n");
		return;
	}

	CudaSafeCall(cudaSetDevice(gpuId));

	cudaDeviceProp deviceProp;
	CudaSafeCall(cudaGetDeviceProperties(&deviceProp, gpuId));

	if (nbThreadGroup == -1)
		nbThreadGroup = deviceProp.multiProcessorCount * ((nbThreadPerGroup >= 256) ? 4 : 8);

	this->nbThread = nbThreadGroup * nbThreadPerGroup;
	this->totalCudaCores = deviceProp.multiProcessorCount * _ConvertSMVer2Cores(deviceProp.major, deviceProp.minor);
	if (this->totalCudaCores <= 0) this->totalCudaCores = deviceProp.multiProcessorCount * 64;
	this->maxFound = maxFound;
	this->outputSize = (maxFound * ITEM_SIZE_A + 4);
	if (this->searchMode == (int)SEARCH_MODE_SX)
		this->outputSize = (maxFound * ITEM_SIZE_X + 4);

	char tmp[512];
	sprintf(tmp, "GPU #%d %s (%dx%d cores) Grid(%dx%d)",
		gpuId, deviceProp.name, deviceProp.multiProcessorCount,
		_ConvertSMVer2Cores(deviceProp.major, deviceProp.minor),
		nbThread / nbThreadPerGroup,
		nbThreadPerGroup);
	deviceName = std::string(tmp);

	// Prefer L1 (We do not use __shared__ at all)
	CudaSafeCall(cudaDeviceSetCacheConfig(cudaFuncCachePreferL1));

	size_t stackSize = (GRP_SIZE <= 512) ? 20480 : ((GRP_SIZE <= 1024) ? 36864 : 69632);
	CudaSafeCall(cudaDeviceSetLimit(cudaLimitStackSize, stackSize));

	cudaStream_t st = nullptr;
	cudaStream_t rbSt = nullptr;
	cudaEvent_t ev0 = nullptr, ev1 = nullptr;
	CudaSafeCall(cudaStreamCreateWithFlags(&st, cudaStreamNonBlocking));
	CudaSafeCall(cudaStreamCreateWithFlags(&rbSt, cudaStreamNonBlocking));
	CudaSafeCall(cudaEventCreateWithFlags(&ev0, cudaEventDisableTiming | cudaEventBlockingSync));
	CudaSafeCall(cudaEventCreateWithFlags(&ev1, cudaEventDisableTiming | cudaEventBlockingSync));
	cudaStream = (void*)st;
	cudaReadbackStream = (void*)rbSt;
	cudaEvt[0] = (void*)ev0;
	cudaEvt[1] = (void*)ev1;
	curBuf = 0;

	// Allocate memory (double-buffered output for zero-gap async GPU pipelining)
	CudaSafeCall(cudaMalloc((void**)&inputKey, nbThread * 32 * 2));
	CudaSafeCall(cudaHostAlloc(&inputKeyPinned, nbThread * 32 * 2, cudaHostAllocWriteCombined));

	for (int b = 0; b < 2; b++) {
		CudaSafeCall(cudaMalloc((void**)&outputBuffer[b], outputSize));
		CudaSafeCall(cudaHostAlloc(&outputBufferPinned[b], outputSize, cudaHostAllocDefault));
	}

	int K_SIZE = 5;
	if (this->searchMode == (int)SEARCH_MODE_SX)
		K_SIZE = 8;

	CudaSafeCall(cudaMalloc((void**)&inputHashORxpoint, K_SIZE * sizeof(uint32_t)));
	CudaSafeCall(cudaHostAlloc(&inputHashORxpointPinned, K_SIZE * sizeof(uint32_t), cudaHostAllocWriteCombined));

	memcpy(inputHashORxpointPinned, hashORxpoint, K_SIZE * sizeof(uint32_t));

	CudaSafeCall(cudaMemcpy(inputHashORxpoint, inputHashORxpointPinned, K_SIZE * sizeof(uint32_t), cudaMemcpyHostToDevice));
	if (this->searchMode == (int)SEARCH_MODE_SA) {
		CudaSafeCall(cudaMemcpyToSymbol(c_targetHash, hashORxpoint, 5 * sizeof(uint32_t)));
		uint32_t zeroPfx = 0;
		CudaSafeCall(cudaMemcpyToSymbol(c_pfxCount, &zeroPfx, sizeof(uint32_t)));
	}
	CudaSafeCall(cudaFreeHost(inputHashORxpointPinned));
	inputHashORxpointPinned = NULL;

	// generator table
	InitGenratorTable(secp);


	CudaSafeCall(cudaGetLastError());

	compMode = SEARCH_COMPRESSED;
	initialised = true;

}

// ----------------------------------------------------------------------------

void GPUEngine::InitGenratorTable(Secp256K1* secp)
{

	// generator table
	uint64_t* _2GnxPinned;
	uint64_t* _2GnyPinned;

	uint64_t* GxPinned;
	uint64_t* GyPinned;

	uint64_t size = (uint64_t)GRP_SIZE;

	CudaSafeCall(cudaMalloc((void**)&__2Gnx, 4 * sizeof(uint64_t)));
	CudaSafeCall(cudaHostAlloc(&_2GnxPinned, 4 * sizeof(uint64_t), cudaHostAllocWriteCombined | cudaHostAllocMapped));

	CudaSafeCall(cudaMalloc((void**)&__2Gny, 4 * sizeof(uint64_t)));
	CudaSafeCall(cudaHostAlloc(&_2GnyPinned, 4 * sizeof(uint64_t), cudaHostAllocWriteCombined | cudaHostAllocMapped));

	size_t TSIZE = (size / 2) * 4 * sizeof(uint64_t);
	CudaSafeCall(cudaMalloc((void**)&_Gx, TSIZE));
	CudaSafeCall(cudaHostAlloc(&GxPinned, TSIZE, cudaHostAllocWriteCombined | cudaHostAllocMapped));

	CudaSafeCall(cudaMalloc((void**)&_Gy, TSIZE));
	CudaSafeCall(cudaHostAlloc(&GyPinned, TSIZE, cudaHostAllocWriteCombined | cudaHostAllocMapped));


	Point* Gn = new Point[size / 2];
	Point g = secp->G;
	Gn[0] = g;
	g = secp->DoubleDirect(g);
	Gn[1] = g;
	for (uint64_t i = 2; i < size / 2; i++) {
		g = secp->AddDirect(g, secp->G);
		Gn[i] = g;
	}
	// _2Gn = GRP_SIZE*G
	Point _2Gn = secp->DoubleDirect(Gn[size / 2 - 1]);

	int nbDigit = 4;
	for (int i = 0; i < nbDigit; i++) {
		_2GnxPinned[i] = _2Gn.x.bits64[i];
		_2GnyPinned[i] = _2Gn.y.bits64[i];
	}
	uint64_t* GnyPinned = nullptr;
#if USE_CONST_GEN
	CudaSafeCall(cudaHostAlloc(&GnyPinned, TSIZE, cudaHostAllocWriteCombined | cudaHostAllocMapped));
#endif
	for (uint64_t i = 0; i < size / 2; i++) {
		Int ny = Gn[i].y;
		ny.ModNeg();
		for (int j = 0; j < nbDigit; j++) {
			GxPinned[i * nbDigit + j] = Gn[i].x.bits64[j];
			GyPinned[i * nbDigit + j] = Gn[i].y.bits64[j];
#if USE_CONST_GEN
			GnyPinned[i * nbDigit + j] = ny.bits64[j];
#endif
		}
	}

	delete[] Gn;

	CudaSafeCall(cudaMemcpy(__2Gnx, _2GnxPinned, 4 * sizeof(uint64_t), cudaMemcpyHostToDevice));
#if USE_CONST_GEN
	CudaSafeCall(cudaMemcpyToSymbol(c_2Gnx, _2GnxPinned, 4 * sizeof(uint64_t)));
#endif
	CudaSafeCall(cudaFreeHost(_2GnxPinned));
	_2GnxPinned = NULL;

	CudaSafeCall(cudaMemcpy(__2Gny, _2GnyPinned, 4 * sizeof(uint64_t), cudaMemcpyHostToDevice));
#if USE_CONST_GEN
	CudaSafeCall(cudaMemcpyToSymbol(c_2Gny, _2GnyPinned, 4 * sizeof(uint64_t)));
#endif
	CudaSafeCall(cudaFreeHost(_2GnyPinned));
	_2GnyPinned = NULL;

	CudaSafeCall(cudaMemcpy(_Gx, GxPinned, TSIZE, cudaMemcpyHostToDevice));
#if USE_CONST_GEN
	CudaSafeCall(cudaMemcpyToSymbol(c_Gx, GxPinned, TSIZE));
#endif
	CudaSafeCall(cudaFreeHost(GxPinned));
	GxPinned = NULL;

	CudaSafeCall(cudaMemcpy(_Gy, GyPinned, TSIZE, cudaMemcpyHostToDevice));
#if USE_CONST_GEN
	CudaSafeCall(cudaMemcpyToSymbol(c_Gy, GyPinned, TSIZE));
	CudaSafeCall(cudaMemcpyToSymbol(c_Gny, GnyPinned, TSIZE));
	CudaSafeCall(cudaFreeHost(GnyPinned));
	GnyPinned = NULL;
#endif
	CudaSafeCall(cudaFreeHost(GyPinned));
	GyPinned = NULL;

	CudaSafeCall(cudaMemcpyToSymbol(_2Gnx, &__2Gnx, sizeof(uint64_t*)));
	CudaSafeCall(cudaMemcpyToSymbol(_2Gny, &__2Gny, sizeof(uint64_t*)));
	CudaSafeCall(cudaMemcpyToSymbol(Gx, &_Gx, sizeof(uint64_t*)));
	CudaSafeCall(cudaMemcpyToSymbol(Gy, &_Gy, sizeof(uint64_t*)));

	// Kernel uses 0 bytes shared memory and ~16.5 KB local stack (subp[]); give 100% of SM SRAM to L1 cache
	cudaFuncSetAttribute(compute_keys_comp_mode_sa, cudaFuncAttributePreferredSharedMemoryCarveout, cudaSharedmemCarveoutMaxL1);
	cudaFuncSetAttribute(compute_keys_comp_mode_sa_pfx1, cudaFuncAttributePreferredSharedMemoryCarveout, cudaSharedmemCarveoutMaxL1);
	cudaFuncSetAttribute(compute_keys_comp_mode_sa_pfx2, cudaFuncAttributePreferredSharedMemoryCarveout, cudaSharedmemCarveoutMaxL1);
	cudaFuncSetAttribute(compute_keys_comp_mode_sa_pfx, cudaFuncAttributePreferredSharedMemoryCarveout, cudaSharedmemCarveoutMaxL1);
}

// ----------------------------------------------------------------------------

int GPUEngine::GetGroupSize()
{
	return GRP_SIZE;
}

int GPUEngine::GetStepSize()
{
	if (searchMode == (int)SEARCH_MODE_SA && coinType == COIN_BTC && compMode == SEARCH_COMPRESSED)
		return STEP_SIZE;
	return GRP_SIZE;
}

// ----------------------------------------------------------------------------

void GPUEngine::PrintCudaInfo()
{
	const char* sComputeMode[] = {
		"Multiple host threads",
		"Only one host thread",
		"No host thread",
		"Multiple process threads",
		"Unknown",
		NULL
	};

	int deviceCount = 0;
	CudaSafeCall(cudaGetDeviceCount(&deviceCount));

	// This function call returns 0 if there are no CUDA capable devices.
	if (deviceCount == 0) {
		printf("GPUEngine: There are no available device(s) that support CUDA\n");
		return;
	}

	for (int i = 0; i < deviceCount; i++) {
		CudaSafeCall(cudaSetDevice(i));
		cudaDeviceProp deviceProp;
		CudaSafeCall(cudaGetDeviceProperties(&deviceProp, i));
		printf("GPU #%d %s (%dx%d cores) (Cap %d.%d) (%.1f MB) (%s)\n",
			i, deviceProp.name, deviceProp.multiProcessorCount,
			_ConvertSMVer2Cores(deviceProp.major, deviceProp.minor),
			deviceProp.major, deviceProp.minor, (double)deviceProp.totalGlobalMem / 1048576.0,
			sComputeMode[deviceProp.computeMode]);
	}
}

// ----------------------------------------------------------------------------

GPUEngine::~GPUEngine()
{
	if (gpuId >= 0) {
		cudaSetDevice(gpuId);
	}
	if (cudaStream) {
		cudaStreamSynchronize((cudaStream_t)cudaStream);
		cudaStreamDestroy((cudaStream_t)cudaStream);
		cudaStream = nullptr;
	}
	if (cudaReadbackStream) {
		cudaStreamSynchronize((cudaStream_t)cudaReadbackStream);
		cudaStreamDestroy((cudaStream_t)cudaReadbackStream);
		cudaReadbackStream = nullptr;
	}
	for (int b = 0; b < 2; b++) {
		if (cudaEvt[b]) {
			cudaEventDestroy((cudaEvent_t)cudaEvt[b]);
			cudaEvt[b] = nullptr;
		}
		if (outputBufferPinned[b]) { CudaSafeCall(cudaFreeHost(outputBufferPinned[b])); outputBufferPinned[b] = nullptr; }
		if (outputBuffer[b]) { CudaSafeCall(cudaFree(outputBuffer[b])); outputBuffer[b] = nullptr; }
	}
	if (inputKey) { CudaSafeCall(cudaFree(inputKey)); inputKey = nullptr; }
	if (searchMode == (int)SEARCH_MODE_MA || searchMode == (int)SEARCH_MODE_MX) {
		if (inputBloomLookUp) { CudaSafeCall(cudaFree(inputBloomLookUp)); inputBloomLookUp = nullptr; }
	} else {
		if (inputHashORxpoint) { CudaSafeCall(cudaFree(inputHashORxpoint)); inputHashORxpoint = nullptr; }
	}

	if (__2Gnx) { CudaSafeCall(cudaFree(__2Gnx)); __2Gnx = nullptr; }
	if (__2Gny) { CudaSafeCall(cudaFree(__2Gny)); __2Gny = nullptr; }
	if (_Gx) { CudaSafeCall(cudaFree(_Gx)); _Gx = nullptr; }
	if (_Gy) { CudaSafeCall(cudaFree(_Gy)); _Gy = nullptr; }

	if (inputKeyPinned) {
		CudaSafeCall(cudaFreeHost(inputKeyPinned));
		inputKeyPinned = nullptr;
	}
}

void GPUEngine::BindDevice()
{
	if (gpuId >= 0) {
		CudaSafeCall(cudaSetDevice(gpuId));
	}
}

static inline uint32_t hostBswap32(uint32_t v)
{
	return ((v & 0x000000FFu) << 24) | ((v & 0x0000FF00u) << 8) |
	       ((v & 0x00FF0000u) >> 8)  | ((v & 0xFF000000u) >> 24);
}

void GPUEngine::SetPrefixRanges(const std::vector<PrefixRange>& ranges)
{
	if (gpuId < 0) return;
	CudaSafeCall(cudaSetDevice(gpuId));
	uint32_t cnt = (ranges.size() < (size_t)MAX_PFX_RANGES) ? (uint32_t)ranges.size() : (uint32_t)MAX_PFX_RANGES;
	uint32_t minBuf[MAX_PFX_RANGES][5] = {{0}};
	uint32_t maxBuf[MAX_PFX_RANGES][5] = {{0}};
	uint32_t sum0Buf[MAX_PFX_RANGES] = {0};
	bool allExactW0 = (cnt > 0);
	for (uint32_t r = 0; r < cnt; ++r) {
		for (int j = 0; j < 5; ++j) {
			minBuf[r][j] = ranges[r].minW[j];
			maxBuf[r][j] = ranges[r].maxW[j];
		}
		if (ranges[r].minW[0] != ranges[r].maxW[0]) {
			allExactW0 = false;
		} else {
			sum0Buf[r] = hostBswap32(ranges[r].minW[0]) - 0xEFCDAB89ul;
		}
	}
	CudaSafeCall(cudaMemcpyToSymbol(c_pfxCount, &cnt, sizeof(uint32_t)));
	if (cnt > 0) {
		CudaSafeCall(cudaMemcpyToSymbol(c_pfxMin, minBuf, sizeof(minBuf)));
		CudaSafeCall(cudaMemcpyToSymbol(c_pfxMax, maxBuf, sizeof(maxBuf)));
		CudaSafeCall(cudaMemcpyToSymbol(c_pfxTargetSum0, sum0Buf, sizeof(sum0Buf)));
	}
	this->pfxRangeCount = (int)cnt;
	if (cnt == 0) this->pfxFastMode = 0;
	else if (allExactW0 && cnt == 1) this->pfxFastMode = 1;
	else if (allExactW0 && cnt == 2) this->pfxFastMode = 2;
	else this->pfxFastMode = 3;
}

// ----------------------------------------------------------------------------

int GPUEngine::GetNbThread()
{
	return nbThread;
}

// ----------------------------------------------------------------------------

bool GPUEngine::queueKernel(int bufIdx)
{
	CudaSafeCall(cudaSetDevice(gpuId));
	cudaStream_t st = (cudaStream_t)cudaStream;
	uint32_t* outBuf = outputBuffer[bufIdx];
	uint32_t* outPin = outputBufferPinned[bufIdx];
	cudaEvent_t ev = (cudaEvent_t)cudaEvt[bufIdx];

	CudaSafeCall(cudaMemsetAsync(outBuf, 0, 4, st));

	switch (searchMode) {
	case (int)SEARCH_MODE_MA:
		if (coinType == COIN_BTC) {
			if (compMode == SEARCH_COMPRESSED) {
				compute_keys_comp_mode_ma << < nbThread / nbThreadPerGroup, nbThreadPerGroup, 0, st >> >
					(compMode, inputBloomLookUp, BLOOM_BITS, BLOOM_HASHES, inputKey, maxFound, outBuf);
			} else {
				compute_keys_mode_ma << < nbThread / nbThreadPerGroup, nbThreadPerGroup, 0, st >> >
					(compMode, inputBloomLookUp, BLOOM_BITS, BLOOM_HASHES, inputKey, maxFound, outBuf);
			}
		} else {
			compute_keys_mode_eth_ma << < nbThread / nbThreadPerGroup, nbThreadPerGroup, 0, st >> >
				(inputBloomLookUp, BLOOM_BITS, BLOOM_HASHES, inputKey, maxFound, outBuf);
		}
		break;
	case (int)SEARCH_MODE_MX:
		if (compMode != SEARCH_COMPRESSED) {
			printf("GPUEngine: PubKeys search doesn't support uncompressed\n");
			return false;
		}
		compute_keys_comp_mode_mx << < nbThread / nbThreadPerGroup, nbThreadPerGroup, 0, st >> >
			(compMode, inputBloomLookUp, BLOOM_BITS, BLOOM_HASHES, inputKey, maxFound, outBuf);
		break;
	case (int)SEARCH_MODE_SA:
		if (coinType == COIN_BTC) {
			if (compMode == SEARCH_COMPRESSED) {
				if (pfxFastMode == 1) {
					compute_keys_comp_mode_sa_pfx1 << < nbThread / nbThreadPerGroup, nbThreadPerGroup, 0, st >> >
						(inputKey, maxFound, outBuf);
				} else if (pfxFastMode == 2) {
					compute_keys_comp_mode_sa_pfx2 << < nbThread / nbThreadPerGroup, nbThreadPerGroup, 0, st >> >
						(inputKey, maxFound, outBuf);
				} else if (pfxFastMode > 0) {
					compute_keys_comp_mode_sa_pfx << < nbThread / nbThreadPerGroup, nbThreadPerGroup, 0, st >> >
						(inputKey, maxFound, outBuf);
				} else {
					compute_keys_comp_mode_sa << < nbThread / nbThreadPerGroup, nbThreadPerGroup, 0, st >> >
						(inputKey, maxFound, outBuf);
				}
			} else {
				compute_keys_mode_sa << < nbThread / nbThreadPerGroup, nbThreadPerGroup, 0, st >> >
					(compMode, inputHashORxpoint, inputKey, maxFound, outBuf);
			}
		} else {
			compute_keys_mode_eth_sa << < nbThread / nbThreadPerGroup, nbThreadPerGroup, 0, st >> >
				(inputHashORxpoint, inputKey, maxFound, outBuf);
		}
		break;
	case (int)SEARCH_MODE_SX:
		if (compMode != SEARCH_COMPRESSED) {
			printf("GPUEngine: PubKeys search doesn't support uncompressed\n");
			return false;
		}
		compute_keys_comp_mode_sx << < nbThread / nbThreadPerGroup, nbThreadPerGroup, 0, st >> >
			(compMode, inputHashORxpoint, inputKey, maxFound, outBuf);
		break;
	default:
		return false;
	}

	cudaError_t err = cudaGetLastError();
	if (err != cudaSuccess) {
		printf("GPUEngine: Kernel: %s\n", cudaGetErrorString(err));
		return false;
	}

	// Queue the 4-byte count readback + event immediately on the same stream
	CudaSafeCall(cudaMemcpyAsync(outPin, outBuf, 4, cudaMemcpyDeviceToHost, st));
	CudaSafeCall(cudaEventRecord(ev, st));
	return true;
}

bool GPUEngine::callKernelSEARCH_MODE_MA() { return queueKernel(curBuf); }
bool GPUEngine::callKernelSEARCH_MODE_MX() { return queueKernel(curBuf); }
bool GPUEngine::callKernelSEARCH_MODE_SA() { return queueKernel(curBuf); }
bool GPUEngine::callKernelSEARCH_MODE_SX() { return queueKernel(curBuf); }

// ----------------------------------------------------------------------------

bool GPUEngine::SetKeys(Point* p, uint64_t maxLaunches)
{
	CudaSafeCall(cudaSetDevice(gpuId));
	cudaStream_t st = (cudaStream_t)cudaStream;
	for (int i = 0; i < nbThread; i += nbThreadPerGroup) {
		for (int j = 0; j < nbThreadPerGroup; j++) {
			inputKeyPinned[8 * i + j + 0 * nbThreadPerGroup] = p[i + j].x.bits64[0];
			inputKeyPinned[8 * i + j + 1 * nbThreadPerGroup] = p[i + j].x.bits64[1];
			inputKeyPinned[8 * i + j + 2 * nbThreadPerGroup] = p[i + j].x.bits64[2];
			inputKeyPinned[8 * i + j + 3 * nbThreadPerGroup] = p[i + j].x.bits64[3];

			inputKeyPinned[8 * i + j + 4 * nbThreadPerGroup] = p[i + j].y.bits64[0];
			inputKeyPinned[8 * i + j + 5 * nbThreadPerGroup] = p[i + j].y.bits64[1];
			inputKeyPinned[8 * i + j + 6 * nbThreadPerGroup] = p[i + j].y.bits64[2];
			inputKeyPinned[8 * i + j + 7 * nbThreadPerGroup] = p[i + j].y.bits64[3];
		}
	}

	CudaSafeCall(cudaMemcpyAsync(inputKey, inputKeyPinned, nbThread * 32 * 2, cudaMemcpyHostToDevice, st));

	// Prime pipeline slots (bounded runs drain cleanly with ZERO wasted kernels at chunk/jump boundary!)
	curBuf = 0;
	if (maxLaunches == 0) {
		boundedRun = false;
		remainingToQueue = 0;
		if (!queueKernel(0)) return false;
		if (!queueKernel(1)) return false;
	} else {
		boundedRun = true;
		if (!queueKernel(0)) return false;
		if (maxLaunches >= 2) {
			if (!queueKernel(1)) return false;
			remainingToQueue = maxLaunches - 2;
		} else {
			remainingToQueue = 0;
		}
	}
	return true;
}

bool GPUEngine::ResetKeys(Point* p, uint64_t maxLaunches)
{
	CudaSafeCall(cudaSetDevice(gpuId));
	if (cudaStream) {
		CudaSafeCall(cudaStreamSynchronize((cudaStream_t)cudaStream));
	}
	return SetKeys(p, maxLaunches);
}

void GPUEngine::Sync()
{
	CudaSafeCall(cudaSetDevice(gpuId));
	if (cudaStream) {
		CudaSafeCall(cudaStreamSynchronize((cudaStream_t)cudaStream));
	}
}

// ----------------------------------------------------------------------------

bool GPUEngine::LaunchSEARCH_MODE_MA(std::vector<ITEM>& dataFound, bool spinWait)
{
	CudaSafeCall(cudaSetDevice(gpuId));
	dataFound.clear();
	int b = curBuf;
	cudaEvent_t ev = (cudaEvent_t)cudaEvt[b];

	// Kernel (b^1) is ALREADY running on the GPU while we wait for kernel (b)!
	CudaSafeCall(cudaEventSynchronize(ev));

	uint32_t nbFound = outputBufferPinned[b][0];
	if (nbFound > maxFound) nbFound = maxFound;

	if (nbFound > 0) {
		cudaStream_t rbSt = (cudaStream_t)cudaReadbackStream;
		CudaSafeCall(cudaMemcpyAsync(outputBufferPinned[b], outputBuffer[b], nbFound * ITEM_SIZE_A + 4, cudaMemcpyDeviceToHost, rbSt));
		CudaSafeCall(cudaStreamSynchronize(rbSt));
		for (uint32_t i = 0; i < nbFound; i++) {
			uint32_t* itemPtr = outputBufferPinned[b] + (i * ITEM_SIZE_A32 + 1);
			uint8_t* hash = (uint8_t*)(itemPtr + 2);
			if (CheckBinary(hash, 20) > 0) {
				ITEM it;
				it.thId = itemPtr[0];
				int16_t* ptr = (int16_t*)&(itemPtr[1]);
				it.mode = (ptr[0] & 0x8000) != 0;
				it.incr = ptr[1];
				it.hash = (uint8_t*)(itemPtr + 2);
				dataFound.push_back(it);
			}
		}
	}

	// Re-queue slot b behind the already-running slot (b^1) unless draining a bounded run, then flip!
	bool ok = true;
	if (!boundedRun) {
		ok = queueKernel(b);
	} else if (remainingToQueue > 0) {
		remainingToQueue--;
		ok = queueKernel(b);
	}
	curBuf = b ^ 1;
	return ok;
}

// ----------------------------------------------------------------------------

bool GPUEngine::LaunchSEARCH_MODE_SA(std::vector<ITEM>& dataFound, bool spinWait)
{
	CudaSafeCall(cudaSetDevice(gpuId));
	dataFound.clear();
	int b = curBuf;
	cudaEvent_t ev = (cudaEvent_t)cudaEvt[b];

	// Kernel (b^1) is ALREADY running on the GPU while we harvest slot b!
	CudaSafeCall(cudaEventSynchronize(ev));

	uint32_t nbFound = outputBufferPinned[b][0];
	if (nbFound > maxFound) nbFound = maxFound;

	if (nbFound > 0) {
		cudaStream_t rbSt = (cudaStream_t)cudaReadbackStream;
		CudaSafeCall(cudaMemcpyAsync(outputBufferPinned[b], outputBuffer[b], nbFound * ITEM_SIZE_A + 4, cudaMemcpyDeviceToHost, rbSt));
		CudaSafeCall(cudaStreamSynchronize(rbSt));
		for (uint32_t i = 0; i < nbFound; i++) {
			uint32_t* itemPtr = outputBufferPinned[b] + (i * ITEM_SIZE_A32 + 1);
			ITEM it;
			it.thId = itemPtr[0];
			int16_t* ptr = (int16_t*)&(itemPtr[1]);
			it.mode = (ptr[0] & 0x8000) != 0;
			it.incr = ptr[1];
			it.hash = (uint8_t*)(itemPtr + 2);
			dataFound.push_back(it);
		}
	}

	bool ok = true;
	if (!boundedRun) {
		ok = queueKernel(b);
	} else if (remainingToQueue > 0) {
		remainingToQueue--;
		ok = queueKernel(b);
	}
	curBuf = b ^ 1;
	return ok;
}

// ----------------------------------------------------------------------------

bool GPUEngine::LaunchSEARCH_MODE_MX(std::vector<ITEM>& dataFound, bool spinWait)
{
	CudaSafeCall(cudaSetDevice(gpuId));
	dataFound.clear();
	int b = curBuf;
	cudaEvent_t ev = (cudaEvent_t)cudaEvt[b];

	CudaSafeCall(cudaEventSynchronize(ev));

	uint32_t nbFound = outputBufferPinned[b][0];
	if (nbFound > maxFound) nbFound = maxFound;

	if (nbFound > 0) {
		cudaStream_t rbSt = (cudaStream_t)cudaReadbackStream;
		CudaSafeCall(cudaMemcpyAsync(outputBufferPinned[b], outputBuffer[b], nbFound * ITEM_SIZE_X + 4, cudaMemcpyDeviceToHost, rbSt));
		CudaSafeCall(cudaStreamSynchronize(rbSt));
		for (uint32_t i = 0; i < nbFound; i++) {
			uint32_t* itemPtr = outputBufferPinned[b] + (i * ITEM_SIZE_X32 + 1);
			uint8_t* pubkey = (uint8_t*)(itemPtr + 2);
			if (CheckBinary(pubkey, 32) > 0) {
				ITEM it;
				it.thId = itemPtr[0];
				int16_t* ptr = (int16_t*)&(itemPtr[1]);
				it.mode = (ptr[0] & 0x8000) != 0;
				it.incr = ptr[1];
				it.hash = (uint8_t*)(itemPtr + 2);
				dataFound.push_back(it);
			}
		}
	}

	bool ok = true;
	if (!boundedRun) {
		ok = queueKernel(b);
	} else if (remainingToQueue > 0) {
		remainingToQueue--;
		ok = queueKernel(b);
	}
	curBuf = b ^ 1;
	return ok;
}

// ----------------------------------------------------------------------------

bool GPUEngine::LaunchSEARCH_MODE_SX(std::vector<ITEM>& dataFound, bool spinWait)
{
	CudaSafeCall(cudaSetDevice(gpuId));
	dataFound.clear();
	int b = curBuf;
	cudaEvent_t ev = (cudaEvent_t)cudaEvt[b];

	CudaSafeCall(cudaEventSynchronize(ev));

	uint32_t nbFound = outputBufferPinned[b][0];
	if (nbFound > maxFound) nbFound = maxFound;

	if (nbFound > 0) {
		cudaStream_t rbSt = (cudaStream_t)cudaReadbackStream;
		CudaSafeCall(cudaMemcpyAsync(outputBufferPinned[b], outputBuffer[b], nbFound * ITEM_SIZE_X + 4, cudaMemcpyDeviceToHost, rbSt));
		CudaSafeCall(cudaStreamSynchronize(rbSt));
		for (uint32_t i = 0; i < nbFound; i++) {
			uint32_t* itemPtr = outputBufferPinned[b] + (i * ITEM_SIZE_X32 + 1);
			ITEM it;
			it.thId = itemPtr[0];
			int16_t* ptr = (int16_t*)&(itemPtr[1]);
			it.mode = (ptr[0] & 0x8000) != 0;
			it.incr = ptr[1];
			it.hash = (uint8_t*)(itemPtr + 2);
			dataFound.push_back(it);
		}
	}

	bool ok = true;
	if (!boundedRun) {
		ok = queueKernel(b);
	} else if (remainingToQueue > 0) {
		remainingToQueue--;
		ok = queueKernel(b);
	}
	curBuf = b ^ 1;
	return ok;
}

// ----------------------------------------------------------------------------

int GPUEngine::CheckBinary(const uint8_t* _x, int K_LENGTH)
{
	uint8_t* temp_read;
	uint64_t half, min, max, current; //, current_offset
	int64_t rcmp;
	int32_t r = 0;
	min = 0;
	current = 0;
	max = TOTAL_COUNT;
	half = TOTAL_COUNT;
	while (!r && half >= 1) {
		half = (max - min) / 2;
		temp_read = DATA + ((current + half) * K_LENGTH);
		rcmp = memcmp(_x, temp_read, K_LENGTH);
		if (rcmp == 0) {
			r = 1;  //Found!!
		}
		else {
			if (rcmp < 0) { //data < temp_read
				max = (max - half);
			}
			else { // data > temp_read
				min = (min + half);
			}
			current = min;
		}
	}
	return r;
}




