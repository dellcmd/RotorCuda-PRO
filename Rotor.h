#ifndef ROTORH
#define ROTORH

#include <string>
#include <vector>
#include <functional>
#include <atomic>
#include "SECP256k1.h"
#include "Bloom.h"
#include "GPU/GPUEngine.h"
#ifdef WIN64
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#else
#include <pthread.h>
#endif

#define CPU_GRP_SIZE (1024*2)

class Rotor;

typedef struct {
	Rotor* obj;
	int  threadId;
	bool isRunning;
	bool hasStarted;

	int  gridSizeX;
	int  gridSizeY;
	int  gpuId;

	Int rangeStart;
	Int rangeEnd;
	bool rKeyRequest;
} TH_PARAM;


struct AutoModeUIInfo {
	std::string targetLabel;
	int filterLevel = 2;
	double edgeSkipPct = 0.5;
	int prefixLen = 9;
	int suffixLen = 9;
	int batchSize = 1;
	std::string historyFile = "smart_history.db";
	std::string resumeFile = "resume.state";
	std::string addrPrefixStr;
	int addrPrefixChars = 0;
	int addrPrefixRangesCount = 0;
	std::string prefixOutFile = "Prefix.txt";
	bool pureRandom = false;
	bool directRange = false;
	uint64_t rKeyBillion = 10;
	std::string globalRangeStartHex;
	std::string globalRangeEndHex;
	int globalBits = 0;
	int spanBits = 0;
	double spanKeysD = 0.0;
	std::string outputFile = "Found.txt";
	std::string modeSummary;
	int display = 1;
	std::string effRangeStartHex;
	std::string effRangeEndHex;
	int varyingBits = 0;
	int minPop = 0;
	int maxPop = 0;
	std::string startTimeStr;
	std::function<void(uint64_t& intervalsOut, uint64_t& gapsOut, double& globalPctOut)> getHistoryStats;
};

class Rotor
{

public:

	static bool InitConsoleUI();

	Rotor(const std::string& inputFile, int compMode, int searchMode, int coinType, bool useGpu, 
		const std::string& outputFile, bool useSSE, uint32_t maxFound, uint64_t rKey, int nbit2, int next, int zet, int display,
		const std::string& rangeStart, const std::string& rangeEnd, bool& should_exit);

	Rotor(const std::vector<unsigned char>& hashORxpoint, int compMode, int searchMode, int coinType, 
		bool useGpu, const std::string& outputFile, bool useSSE, uint32_t maxFound, uint64_t rKey, int nbit2, int next, int zet, int display,
		const std::string& rangeStart, const std::string& rangeEnd, bool& should_exit);

	~Rotor();

	void Search(int nbThread, std::vector<int> gpuId, std::vector<int> gridSize, bool& should_exit);
	bool ConfigureAddressPrefix(const std::string& fullAddress, int prefixChars, const std::string& prefixFile);
	const std::string& GetAddrPrefixStr() const { return addrPrefixStr; }
	int GetAddrPrefixRangesCount() const { return (int)addrPrefixRanges.size(); }
	uint64_t GetPrefixFoundCount() const { return nbPrefixFound.load(std::memory_order_relaxed); }
	uint64_t GetTargetCount() const { return targetCounter; }
	uint64_t GetBloomBytes() const { return BLOOM_N; }
	bool RunPersistentGPUAuto(
		const std::vector<int>& gpuId,
		const std::vector<int>& gridSize,
		bool& should_exit,
		const AutoModeUIInfo& uiInfo,
		std::function<bool(std::string& startHex, std::string& endHex, std::string& prefixLabel, int& prefixCount, uint64_t& skippedWeak, double& globalProgressPct, bool& isResumed)> getNextBatch,
		std::function<void(bool foundKey, double batchKeys, double batchSeconds)> onBatchDone);
	bool RunPersistentCPUAuto(
		int nbCPUThread,
		bool& should_exit,
		const AutoModeUIInfo& uiInfo,
		std::function<bool(std::string& startHex, std::string& endHex, std::string& prefixLabel, int& prefixCount, uint64_t& skippedWeak, double& globalProgressPct, bool& isResumed)> getNextBatch,
		std::function<void(bool foundKey, double batchKeys, double batchSeconds)> onBatchDone);
	void FindKeyCPU(TH_PARAM* p);
	void FindKeyGPU(TH_PARAM* p);

private:

	void InitGenratorTable();

	std::string GetHex(std::vector<unsigned char>& buffer);
	bool checkPrivKey(std::string addr, Int& key, int32_t incr, bool mode);
	bool checkPrivKeyETH(std::string addr, Int& key, int32_t incr);
	bool checkPrivKeyX(Int& key, int32_t incr, bool mode);

	void checkMultiAddresses(bool compressed, Int key, int i, Point p1);
	void checkMultiAddressesETH(Int key, int i, Point p1);
	void checkSingleAddress(bool compressed, Int key, int i, Point p1);
	void checkSingleAddressETH(Int key, int i, Point p1);
	void checkMultiXPoints(bool compressed, Int key, int i, Point p1);
	void checkSingleXPoint(bool compressed, Int key, int i, Point p1);

	void checkMultiAddressesSSE(bool compressed, Int key, int i, Point p1, Point p2, Point p3, Point p4);
	void checkSingleAddressesSSE(bool compressed, Int key, int i, Point p1, Point p2, Point p3, Point p4);

	void output(std::string addr, std::string pAddr, std::string pAddrHex, std::string pubKey);
	void outputPrefix(std::string addr, std::string pAddr, std::string pAddrHex, std::string pubKey);
	bool MatchHashPrefixCPU(const uint8_t* h20) const;
	bool checkPrefixOnlyBTC(Int& key, int32_t incr, bool mode, std::string* matchedAddrOut = nullptr);
	bool checkPrefixOnlyETH(Int& key, int32_t incr, std::string* matchedAddrOut = nullptr);
	bool isAlive(TH_PARAM* p);

	bool hasStarted(TH_PARAM* p);
	uint64_t getGPUCount();
	uint64_t getCPUCount();
	void rKeyRequest(TH_PARAM* p);
	void SetupRanges(uint32_t totalThreads);

	void getCPUStartingKey(Int& tRangeStart, Int& tRangeEnd, Int& key, Point& startP);
	void getGPUStartingKeys(Int& tRangeStart, Int& tRangeEnd, int groupSize, int nbThread, Int* keys, Point* p);

	int CheckBloomBinary(const uint8_t* _xx, uint32_t K_LENGTH);
	bool MatchHash(uint32_t* _h);
	bool MatchXPoint(uint32_t* _h);
	std::string formatThousands(uint64_t x);
	char* toTimeStr(int sec, char* timeStr);

	Secp256K1* secp = nullptr;
	Bloom* bloom = nullptr;

	uint64_t counters[256];
	double startTime;

	int compMode;
	int searchMode;
	int coinType;

	bool useGpu = false;
	bool endOfSearch = false;
	int nbCPUThread = 0;
	int nbGPUThread = 0;
	int nbFoundKey = 0;
	uint64_t targetCounter;
	std::string stroka;
	std::string outputFile;
	std::string inputFile;
	std::string prefixOutFile = "Prefix.txt";
	std::string addrPrefixStr;
	int addrPrefixLen = 0;
	std::vector<PrefixRange> addrPrefixRanges;
	std::atomic<uint64_t> nbPrefixFound{0};
	std::string lastPrefixAddr;
	std::string lastFoundAddr;
	std::string lastFoundBlock;
	uint32_t hash160Keccak[5];
	uint32_t xpoint[8];
	bool useSSE;
	Int rangeStart8;
	Int rangeStart;
	Int rangeEnd;
	Int rangeDiff;
	Int rangeDiff2;
	Int rangeDiffcp;
	Int rangeDiffbar;
	Int gir;
	int trk = 0;
	Int razn;
	Int rhex;
	int minuty;
	int zhdat;
	uint64_t value777;
	uint32_t maxFound;
	uint64_t rKey;
	int next;
	int zet;
	int display;
	int nbit2;
	int gpucores;
	uint64_t lastrKey;
	uint64_t rKeyCount2;
	int corres;
	uint8_t* DATA = nullptr;
	uint64_t TOTAL_COUNT = 0;
	uint64_t BLOOM_N = 0;

#ifdef WIN64
	HANDLE ghMutex = NULL;
#else
	pthread_mutex_t ghMutex = PTHREAD_MUTEX_INITIALIZER;
#endif

};

#endif // ROTORH
