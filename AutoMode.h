#ifndef AUTO_MODE_H
#define AUTO_MODE_H

#include <string>
#include <vector>
#include <cstdint>

struct AutoModeConfig {
    int batchSize = 1;           // Prefixes per batch (default 1 for 9-hex prefix = 2^36 keys)
    int prefixLen = 0;           // 0 = auto-detect from smart_history.db or default 9
    int filterLevel = 2;         // 0 = off, 1 = standard, 2 = strict smart filter (recommended)
    double edgeSkipPct = 0.5;    // Skip extreme start/end tail % of range (e.g. 0.5% each side)
    std::string historyFile = "smart_history.db";
    std::string resumeFile = "resume.state";
    int addrPrefixLen = 0;       // --prefix N (0 = off; save addresses matching first N target chars)
    std::string prefixOutFile = "Prefix.txt"; // --prefix-out FILE
    bool pureRandom = false;     // --random or -r N (continuous CSPRNG jumps inside Persistent Engine)
    bool directRange = false;    // Direct exact-range scan (when neither -a nor --random/-r is passed)
};

class AutoMode {
public:
    static int run(int argc, char** argv,
                   const std::string& targetAddress,
                   const std::vector<unsigned char>& hashORxpoint,
                   int compMode, int searchMode, int coinType,
                   bool useGpu, const std::string& outputFile, bool useSSE,
                   uint32_t maxFound, uint64_t rKey, int nbit2, int next, int zet, int display,
                   const std::string& globalRangeStart, const std::string& globalRangeEnd,
                   bool& should_exit,
                   const std::vector<int>& gpuId, const std::vector<int>& gridSize,
                   int nbCPUThread,
                   const std::string& inputFile,
                   const AutoModeConfig& cfg);
};

#endif
