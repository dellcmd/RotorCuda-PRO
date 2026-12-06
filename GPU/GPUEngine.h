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

#ifndef GPUENGINEH
#define GPUENGINEH

#include <vector>
#include "../SECP256k1.h"

#define SEARCH_COMPRESSED 0
#define SEARCH_UNCOMPRESSED 1
#define SEARCH_BOTH 2

// operating mode
#define SEARCH_MODE_MA 1	// multiple addresses
#define SEARCH_MODE_SA 2	// single address
#define SEARCH_MODE_MX 3	// multiple xpoints
#define SEARCH_MODE_SX 4	// single xpoint

#define COIN_BTC 1
#define COIN_ETH 2

// Number of key per thread (must be a multiple of GRP_SIZE) per kernel call
#ifndef GRP_SIZE
#define GRP_SIZE 512
#endif
#ifndef GROUPS_PER_STEP
#define GROUPS_PER_STEP 4
#endif
#define STEP_SIZE (GRP_SIZE * GROUPS_PER_STEP)

// Number of thread per block
#define ITEM_SIZE_A 28
#define ITEM_SIZE_A32 (ITEM_SIZE_A/4)

#define ITEM_SIZE_X 40
#define ITEM_SIZE_X32 (ITEM_SIZE_X/4)

#define MAX_PFX_RANGES 4

struct PrefixRange {
	uint32_t minW[5]; // Big-endian 32-bit words of 20-byte Hash160/Keccak160 lower bound
	uint32_t maxW[5]; // Big-endian 32-bit words of 20-byte Hash160/Keccak160 upper bound
};

typedef struct {
	uint32_t thId;
	int16_t  incr;
	uint8_t* hash;
	bool mode;
} ITEM;

class GPUEngine
{

public:

	GPUEngine(Secp256K1* secp, int nbThreadGroup, int nbThreadPerGroup, int gpuId, uint32_t maxFound, 
		int searchMode, int compMode, int coinType, int64_t BLOOM_SIZE, uint64_t BLOOM_BITS, 
		uint8_t BLOOM_HASHES, const uint8_t* BLOOM_DATA, uint8_t* DATA, uint64_t TOTAL_COUNT, bool rKey);

	GPUEngine(Secp256K1* secp, int nbThreadGroup, int nbThreadPerGroup, int gpuId, uint32_t maxFound, 
		int searchMode, int compMode, int coinType, const uint32_t* hashORxpoint, bool rKey);

	~GPUEngine();

	bool SetKeys(Point* p, uint64_t maxLaunches = 0);
	bool ResetKeys(Point* p, uint64_t maxLaunches = 0);
	void Sync();
	void BindDevice();
	void SetPrefixRanges(const std::vector<PrefixRange>& ranges);

	bool LaunchSEARCH_MODE_MA(std::vector<ITEM>& dataFound, bool spinWait = false);
	bool LaunchSEARCH_MODE_SA(std::vector<ITEM>& dataFound, bool spinWait = false);
	bool LaunchSEARCH_MODE_MX(std::vector<ITEM>& dataFound, bool spinWait = false);
	bool LaunchSEARCH_MODE_SX(std::vector<ITEM>& dataFound, bool spinWait = false);

	int GetNbThread();
	int GetGroupSize();
	int GetStepSize();
	int GetCudaCores() const { return totalCudaCores; }

	//bool Check(Secp256K1 *secp);
	std::string deviceName;

	static void PrintCudaInfo();
	static void GenerateCode(Secp256K1* secp, int size);

private:
	void InitGenratorTable(Secp256K1* secp);

	bool callKernelSEARCH_MODE_MA();
	bool callKernelSEARCH_MODE_SA();
	bool callKernelSEARCH_MODE_MX();
	bool callKernelSEARCH_MODE_SX();

	int CheckBinary(const uint8_t* x, int K_LENGTH);

	int nbThread = 0;
	int nbThreadPerGroup = 0;
	int gpuId = -1;
	int totalCudaCores = 1;
	int pfxRangeCount = 0;
	int pfxFastMode = 0; // 0=none, 1=exact 1-range w0, 2=exact 2-range w0, 3=general range

	uint32_t* inputHashORxpoint = nullptr;
	uint32_t* inputHashORxpointPinned = nullptr;

	//uint8_t *bloomLookUp;
	uint8_t* inputBloomLookUp = nullptr;
	uint8_t* inputBloomLookUpPinned = nullptr;

	uint64_t* inputKey = nullptr;
	uint64_t* inputKeyPinned = nullptr;

	uint32_t* outputBuffer[2] = { nullptr, nullptr };
	uint32_t* outputBufferPinned[2] = { nullptr, nullptr };
	int curBuf = 0;

	uint64_t* __2Gnx = nullptr;
	uint64_t* __2Gny = nullptr;

	uint64_t* _Gx = nullptr;
	uint64_t* _Gy = nullptr;

	bool initialised = false;
	uint32_t compMode = 0;
	uint32_t searchMode = 0;
	uint32_t coinType = 0;
	bool littleEndian = true;

	bool rKey = false;
	uint32_t maxFound = 0;
	uint32_t outputSize = 0;

	int64_t BLOOM_SIZE = 0;
	uint64_t BLOOM_BITS = 0;
	uint8_t BLOOM_HASHES = 0;

	uint8_t* DATA = nullptr;
	uint64_t TOTAL_COUNT = 0;

	void* cudaStream = nullptr;
	void* cudaReadbackStream = nullptr;
	void* cudaEvt[2] = { nullptr, nullptr };
	bool boundedRun = false;
	uint64_t remainingToQueue = 0;

	bool queueKernel(int bufIdx);

};

#endif // GPUENGINEH
