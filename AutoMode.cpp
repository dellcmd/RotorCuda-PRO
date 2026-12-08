#include "AutoMode.h"
#include "Rotor.h"
#include "Timer.h"
#include <fstream>
#include <sstream>
#include <iostream>
#include <algorithm>
#include <random>
#include <cmath>
#include <cstring>
#include <cstdlib>
#include <ctime>
#include <memory>
#include <sys/stat.h>
#include <cstdio>
#ifdef WIN64
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <process.h>
#include <io.h>
#include <intrin.h>
#else
#include <unistd.h>
#endif

using namespace std;

extern bool gAutoDashboardActive;

static inline int portable_popcount64(unsigned long long x) {
#if defined(__GNUC__) || defined(__clang__)
    return __builtin_popcountll(x);
#else
    x = x - ((x >> 1) & 0x5555555555555555ULL);
    x = (x & 0x3333333333333333ULL) + ((x >> 2) & 0x3333333333333333ULL);
    return (int)((((x + (x >> 4)) & 0x0F0F0F0F0F0F0F0FULL) * 0x0101010101010101ULL) >> 56);
#endif
}

static inline int portable_clz64(unsigned long long x) {
    if (x == 0ULL) return 64;
#if defined(__GNUC__) || defined(__clang__)
    return __builtin_clzll(x);
#elif defined(_MSC_VER)
    unsigned long idx = 0;
    _BitScanReverse64(&idx, x);
    return (int)(63UL - idx);
#else
    int n = 0;
    while ((x & (1ULL << 63)) == 0ULL) { x <<= 1; n++; }
    return n;
#endif
}

static inline unsigned int portable_getpid() {
#ifdef WIN64
    return (unsigned int)_getpid();
#else
    return (unsigned int)getpid();
#endif
}

static inline void portable_fsync(FILE* fp) {
    if (!fp) return;
    fflush(fp);
#ifdef WIN64
    _commit(_fileno(fp));
#else
    fsync(fileno(fp));
#endif
}

static inline void atomic_replace_file(const string& tmp, const string& dst) {
#ifdef WIN64
    MoveFileExA(tmp.c_str(), dst.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
#else
    ::rename(tmp.c_str(), dst.c_str());
#endif
}

static const vector<string> FOUND_FILES = {"FOUND.TXT", "found.txt", "Found.txt"};

static inline bool file_exists(const string& name) {
    struct stat buffer;
    return (stat(name.c_str(), &buffer) == 0);
}

static inline unsigned long long hex_to_u64(const string& s) {
    return strtoull(s.c_str(), nullptr, 16);
}

static inline string u64_to_hex(unsigned long long v, int width) {
    char buf[32];
    snprintf(buf, sizeof(buf), "%0*llx", width, v);
    return string(buf);
}

// ============================================================================
// High-Speed Zero-Allocation Unlikely-Prefix Filter
// Skips degenerate/low-entropy/extreme-bit-weight prefixes unlikely in CSPRNG
// ============================================================================
static inline bool is_prefix_likely(unsigned long long val,
                                    int prefixLen,
                                    unsigned long long randBitMask,
                                    int minPop, int maxPop,
                                    int filterLevel)
{
    if (filterLevel <= 0) return true;

    // Extract hex nibbles MSB -> LSB into a tiny stack array (no heap allocs)
    uint8_t nib[16];
    for (int i = prefixLen - 1; i >= 0; --i) {
        nib[i] = (uint8_t)(val & 0xFULL);
        val >>= 4;
    }

    // 1. Reject all-digits (no a..f) and all-letters-after-first (all a..f after nib[0])
    bool hasAlpha = false;
    bool restAllAlpha = (prefixLen > 1);
    for (int i = 0; i < prefixLen; ++i) {
        bool isA = (nib[i] >= 10);
        if (isA) hasAlpha = true;
        if (i > 0 && !isA) restAllAlpha = false;
    }
    if (!hasAlpha || restAllAlpha) return false;

    // 2. Reject 3+ consecutive identical hex characters (e.g. 000, aaa, fff)
    for (int i = 0; i + 2 < prefixLen; ++i) {
        if (nib[i] == nib[i + 1] && nib[i] == nib[i + 2]) return false;
    }

    // 3. Reject 4+ ascending or descending sequential runs (e.g. 0123, abcd, fedc)
    for (int i = 0; i + 3 < prefixLen; ++i) {
        int d1 = (int)nib[i + 1] - (int)nib[i];
        if (d1 == 1 || d1 == -1) {
            if ((int)nib[i + 2] - (int)nib[i + 1] == d1 &&
                (int)nib[i + 3] - (int)nib[i + 2] == d1) {
                return false;
            }
        }
    }

    // 4. Frequency count, distinct characters & Shannon entropy
    uint8_t freq[16] = {0};
    int distinct = 0;
    int maxFreq = 0;
    for (int i = 0; i < prefixLen; ++i) {
        uint8_t c = nib[i];
        if (freq[c] == 0) distinct++;
        freq[c]++;
        if (freq[c] > maxFreq) maxFreq = freq[c];
    }

    int maxAllowedFreq = (filterLevel >= 2) ? (prefixLen / 2) : (prefixLen / 2 + 1);
    if (maxFreq > maxAllowedFreq) return false;

    double entropy = 0.0;
    double invLen = 1.0 / (double)prefixLen;
    for (int c = 0; c < 16; ++c) {
        if (freq[c] > 0) {
            double p = (double)freq[c] * invLen;
            entropy -= p * log2(p);
        }
    }
    double minEntropy = (filterLevel >= 2) ? 2.25 : 2.10;
    if (entropy < minEntropy) return false;

    if (filterLevel >= 2) {
        // 5. Minimum distinct hex symbols
        int minDistinct = (prefixLen >= 10) ? 6 : 5;
        if (distinct < minDistinct) return false;

        // 6. Reject repeating 2-char alternating patterns (e.g. ababab, 191919)
        for (int i = 0; i + 5 < prefixLen; ++i) {
            if (nib[i] == nib[i + 2] && nib[i] == nib[i + 4] &&
                nib[i + 1] == nib[i + 3] && nib[i + 1] == nib[i + 5]) {
                return false;
            }
        }

        // 7. Hamming Bit-Weight balance on the varying bits of the prefix
        if (randBitMask != 0ULL) {
            // Reconstruct original value (fast bit-pack from nibbles)
            unsigned long long orig = 0;
            for (int i = 0; i < prefixLen; ++i) orig = (orig << 4) | nib[i];
            int pop = portable_popcount64(orig & randBitMask);
            if (pop < minPop || pop > maxPop) return false;
        }
    }

    return true;
}

// ============================================================================
// Fast O(log N) Interval & Gap Manager with Append-Only Fast Persistence
// ============================================================================
class SmartHistoryManager {
    string filepath;
    int prefixLen;
    unsigned long long globalMin;
    unsigned long long globalMax;
    unsigned long long effMin;
    unsigned long long effMax;
    unsigned long long randBitMask;
    int minPop, maxPop;
    int filterLevel;

    vector<pair<unsigned long long, unsigned long long>> intervals;
    vector<pair<unsigned long long, unsigned long long>> gaps;
    vector<unsigned long long> gapPrefixSums;
    unsigned long long totalGapWeight = 0;
    unsigned long long totalScannedCount = 0;
    uint64_t pendingAppends = 0;
    uint64_t totalSkippedWeak = 0;

    mt19937_64 rng;

    void merge_intervals() {
        if (intervals.empty()) {
            totalScannedCount = 0;
            return;
        }
        sort(intervals.begin(), intervals.end());
        vector<pair<unsigned long long, unsigned long long>> merged;
        merged.reserve(intervals.size());
        auto curr = intervals[0];
        for (size_t i = 1; i < intervals.size(); ++i) {
            if (intervals[i].first <= curr.second + 1) {
                if (intervals[i].second > curr.second) curr.second = intervals[i].second;
            } else {
                merged.push_back(curr);
                curr = intervals[i];
            }
        }
        merged.push_back(curr);
        intervals.swap(merged);

        totalScannedCount = 0;
        for (const auto& iv : intervals) {
            unsigned long long lo = max(iv.first, globalMin);
            unsigned long long hi = min(iv.second, globalMax);
            if (hi >= lo) totalScannedCount += (hi - lo + 1);
        }
    }

    void rebuild_gaps() {
        gaps.clear();
        gapPrefixSums.clear();
        totalGapWeight = 0;

        unsigned long long cursor = effMin;
        for (const auto& iv : intervals) {
            if (iv.second < effMin) continue;
            if (iv.first > effMax) break;
            if (iv.first > cursor) {
                unsigned long long ge = min(iv.first - 1, effMax);
                if (ge >= cursor) {
                    gaps.push_back({cursor, ge});
                    totalGapWeight += (ge - cursor + 1);
                    gapPrefixSums.push_back(totalGapWeight);
                }
            }
            if (iv.second >= cursor) {
                if (iv.second >= effMax) {
                    cursor = effMax + 1;
                    break;
                }
                cursor = iv.second + 1;
            }
        }
        if (cursor <= effMax) {
            gaps.push_back({cursor, effMax});
            totalGapWeight += (effMax - cursor + 1);
            gapPrefixSums.push_back(totalGapWeight);
        }
    }

public:
    SmartHistoryManager(const string& fp, int pLen,
                        unsigned long long gMin, unsigned long long gMax,
                        double edgeSkipPct, int fLevel, bool quiet = false)
        : filepath(fp), prefixLen(pLen),
          globalMin(gMin), globalMax(gMax), filterLevel(fLevel)
    {
        // Seed MT19937-64 with high-entropy OS randomness
        random_device rd;
        seed_seq ss{rd(), rd(), rd(), rd(), (unsigned int)time(nullptr), portable_getpid()};
        rng.seed(ss);

        // Compute effective inner bounds after skipping extreme edge margins
        unsigned long long span = (globalMax - globalMin);
        unsigned long long margin = 0;
        if (edgeSkipPct > 0.0 && edgeSkipPct < 45.0) {
            margin = (unsigned long long)((double)span * (edgeSkipPct / 100.0));
        }
        effMin = globalMin + margin;
        effMax = globalMax - margin;
        if (effMin > effMax) { effMin = globalMin; effMax = globalMax; }

        // Compute varying bits mask between effMin and effMax for Hamming weight filter
        unsigned long long diff = globalMin ^ globalMax;
        int highDiffBit = 0;
        if (diff > 0) highDiffBit = 64 - portable_clz64(diff);
        randBitMask = (highDiffBit >= 64) ? ~0ULL : ((1ULL << highDiffBit) - 1ULL);
        int randBits = portable_popcount64(randBitMask);
        double mu = 0.5 * (double)randBits;
        double sigma = 0.5 * sqrt((double)randBits);
        minPop = max(0, (int)floor(mu - 2.2 * sigma));
        maxPop = min(randBits, (int)ceil(mu + 2.2 * sigma));

        load(quiet);
    }

    void load(bool quiet = false) {
        intervals.clear();
        FILE* fp = fopen(filepath.c_str(), "r");
        if (fp) {
            char line[128];
            while (fgets(line, sizeof(line), fp)) {
                char* comma = strchr(line, ',');
                if (!comma) continue;
                *comma = '\0';
                unsigned long long s = strtoull(line, nullptr, 16);
                unsigned long long e = strtoull(comma + 1, nullptr, 16);
                if (e >= s) intervals.push_back({s, e});
            }
            fclose(fp);
        }
        merge_intervals();
        rebuild_gaps();
        if (!quiet) {
            printf("  [*] History loaded: %zu merged intervals (%.4f%% covered) | Active gaps: %zu\n",
                   intervals.size(), get_progress(), gaps.size());
            printf("  [*] Effective prefix range: %s -> %s (Varying bits: %d, Hamming window: [%d..%d])\n",
                   u64_to_hex(effMin, prefixLen).c_str(), u64_to_hex(effMax, prefixLen).c_str(),
                   portable_popcount64(randBitMask), minPop, maxPop);
        }
    }

    // Fast O(1) append after each completed batch; full atomic compact every 50 batches or on exit
    void add_range(unsigned long long s, unsigned long long e) {
        // Append immediately to disk for crash durability (< 0.05 ms)
        FILE* fp = fopen(filepath.c_str(), "a");
        if (fp) {
            fprintf(fp, "%0*llx,%0*llx\n", prefixLen, s, prefixLen, e);
            fflush(fp);
            fclose(fp);
        }

        // Insert into sorted intervals in-memory and keep merged
        auto it = lower_bound(intervals.begin(), intervals.end(), make_pair(s, e));
        intervals.insert(it, {s, e});
        // Local merge around insertion point (fast!)
        merge_intervals();
        rebuild_gaps();

        pendingAppends++;
        if (pendingAppends >= 50) {
            compact_save();
        }
    }

    void compact_save() {
        if (pendingAppends == 0 && file_exists(filepath)) return;
        string tmp = filepath + ".tmp";
        FILE* fp = fopen(tmp.c_str(), "w");
        if (!fp) return;
        for (const auto& iv : intervals) {
            fprintf(fp, "%0*llx,%0*llx\n", prefixLen, iv.first, prefixLen, iv.second);
        }
        portable_fsync(fp);
        fclose(fp);
        atomic_replace_file(tmp, filepath);
        pendingAppends = 0;
    }

    bool pick_next_batch(int batchSize, unsigned long long& outStart, int& outCount) {
        if (gaps.empty() || totalGapWeight == 0) return false;

        uniform_int_distribution<unsigned long long> wDist(1, totalGapWeight);
        unsigned long long fallbackStart = gaps[0].first;
        int fallbackCount = 1;

        const int MAX_ATTEMPTS = 2000;
        for (int attempt = 0; attempt < MAX_ATTEMPTS; ++attempt) {
            // O(log N) weighted gap pick using prefix sums + binary search
            unsigned long long r = wDist(rng);
            auto it = lower_bound(gapPrefixSums.begin(), gapPrefixSums.end(), r);
            size_t idx = (size_t)(it - gapPrefixSums.begin());
            if (idx >= gaps.size()) idx = gaps.size() - 1;

            const auto& g = gaps[idx];
            unsigned long long gLen = g.second - g.first + 1;
            unsigned long long candStart;
            int candCount;

            if (gLen <= (unsigned long long)batchSize) {
                candStart = g.first;
                candCount = (int)gLen;
            } else {
                uniform_int_distribution<unsigned long long> posDist(g.first, g.second - (unsigned long long)batchSize + 1);
                candStart = posDist(rng);
                candCount = batchSize;
            }

            fallbackStart = candStart;
            fallbackCount = candCount;

            // Validate prefix(es) against unlikely-range filter
            bool allGood = true;
            int checkLimit = min(candCount, 16);
            for (int k = 0; k < checkLimit; ++k) {
                if (!is_prefix_likely(candStart + (unsigned long long)k,
                                      prefixLen, randBitMask, minPop, maxPop, filterLevel)) {
                    allGood = false;
                    break;
                }
            }
            if (allGood) {
                outStart = candStart;
                outCount = candCount;
                return true;
            }
            totalSkippedWeak++;
        }

        outStart = fallbackStart;
        outCount = fallbackCount;
        return true;
    }

    double get_progress() const {
        unsigned long long total = globalMax - globalMin + 1;
        if (total == 0) return 0.0;
        return ((double)totalScannedCount / (double)total) * 100.0;
    }

    uint64_t get_skipped_weak() const { return totalSkippedWeak; }
    size_t get_interval_count() const { return intervals.size(); }
    size_t get_gap_count() const { return gaps.size(); }
    string get_eff_min_hex() const { return u64_to_hex(effMin, prefixLen); }
    string get_eff_max_hex() const { return u64_to_hex(effMax, prefixLen); }
    int get_varying_bits() const { return portable_popcount64(randBitMask); }
    int get_min_pop() const { return minPop; }
    int get_max_pop() const { return maxPop; }
};

// ============================================================================
// Atomic Resume State Manager
// ============================================================================
class ResumeManager {
    string filepath;
public:
    explicit ResumeManager(const string& fp) : filepath(fp) {}
    bool exists() const { return file_exists(filepath); }

    bool load(unsigned long long& s, unsigned long long& e) const {
        ifstream f(filepath);
        if (!f.is_open()) return false;
        string content;
        if (!getline(f, content)) return false;
        size_t pos = content.find(',');
        if (pos == string::npos) return false;
        s = strtoull(content.substr(0, pos).c_str(), nullptr, 10);
        e = strtoull(content.substr(pos + 1).c_str(), nullptr, 10);
        return (e >= s && (s != 0 || e != 0));
    }

    void save(unsigned long long s, unsigned long long e) const {
        string tmp = filepath + ".tmp";
        FILE* fp = fopen(tmp.c_str(), "w");
        if (fp) {
            fprintf(fp, "%llu,%llu\n", s, e);
            portable_fsync(fp);
            fclose(fp);
            atomic_replace_file(tmp, filepath);
        }
    }

    void removeFile() const {
        ::remove(filepath.c_str());
    }
};

// Auto-detect prefix length from an existing smart_history.db (if present)
static int detect_history_prefix_len(const string& filepath) {
    FILE* fp = fopen(filepath.c_str(), "r");
    if (!fp) return 0;
    char line[128];
    int detected = 0;
    while (fgets(line, sizeof(line), fp)) {
        char* comma = strchr(line, ',');
        if (comma) {
            detected = (int)(comma - line);
            break;
        }
    }
    fclose(fp);
    return detected;
}

// ============================================================================
// Main Persistent AutoMode Entry Point
// ============================================================================
int AutoMode::run(int argc, char** argv,
                  const string& targetAddress,
                  const vector<unsigned char>& hashORxpoint,
                  int compMode, int searchMode, int coinType,
                  bool useGpu, const string& outputFile, bool useSSE,
                  uint32_t maxFound, uint64_t rKey, int nbit2, int next, int zet, int display,
                  const string& globalRangeStart, const string& globalRangeEnd,
                  bool& should_exit,
                  const vector<int>& gpuId, const vector<int>& gridSize,
                  int nbCPUThread,
                  const string& inputFile,
                  const AutoModeConfig& cfg)
{
    // 1. Resolve global range across ALL modes (Auto -a, Random --random/-r, and Direct Scan)
    string rStartHex = globalRangeStart;
    string rEndHex   = globalRangeEnd;
    bool hasExplicitRange = (!rEndHex.empty() && rEndHex != "0");
    if (hasExplicitRange && (rStartHex.empty() || rStartHex == "0")) {
        rStartHex = "1";
    }
    if (!hasExplicitRange) {
        if (next > 0 && next <= 256) {
            Int lo((uint64_t)1);
            if (next > 1) lo.ShiftL(next - 1);
            int hiBits = (zet > next && zet <= 256) ? zet : next;
            Int hi((uint64_t)1);
            if (hiBits >= 256) {
                hi.SetBase16("FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFEBAAEDCE6AF48A03BBFD25E8CD0364140");
            } else {
                hi.ShiftL(hiBits);
                hi.SubOne();
            }
            rStartHex = lo.GetBase16();
            rEndHex   = hi.GetBase16();
        } else if (cfg.pureRandom || cfg.directRange) {
            rStartHex = "0000000000000000000000000000000000000000000000000000000000000001";
            rEndHex   = "FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFEBAAEDCE6AF48A03BBFD25E8CD0364140";
        } else {
            rStartHex = "400000000000000000";
            rEndHex   = "7fffffffffffffffff";
        }
    }

    Int sChk, eChk;
    sChk.SetBase16(rStartHex.c_str());
    eChk.SetBase16(rEndHex.c_str());
    if (sChk.IsZero()) {
        sChk.SetInt32(1);
        rStartHex = sChk.GetBase16();
    }
    if (sChk.IsGreater(&eChk)) {
        printf("\n  Error: Range start (%s) must be <= range end (%s).\n", rStartHex.c_str(), rEndHex.c_str());
        return -1;
    }

    // Lowercase and ensure equal hex length
    transform(rStartHex.begin(), rStartHex.end(), rStartHex.begin(), ::tolower);
    transform(rEndHex.begin(), rEndHex.end(), rEndHex.begin(), ::tolower);
    size_t fullHexLen = max(rStartHex.size(), rEndHex.size());
    if (rStartHex.size() < fullHexLen) rStartHex = string(fullHexLen - rStartHex.size(), '0') + rStartHex;
    if (rEndHex.size() < fullHexLen)   rEndHex   = string(fullHexLen - rEndHex.size(), '0') + rEndHex;

    const bool useSmartAuto = (!cfg.pureRandom && !cfg.directRange);

    // 2. Determine prefix length (only used in Smart Auto-Mode)
    int prefixLen = 1;
    int suffixLen = (fullHexLen > 1) ? (int)(fullHexLen - 1) : 0;
    string suffixStart, suffixEnd;
    unsigned long long globalMin = 0, globalMax = 0;

    if (useSmartAuto) {
        prefixLen = cfg.prefixLen;
        if (prefixLen <= 0) {
            int histLen = detect_history_prefix_len(cfg.historyFile);
            if (histLen > 0 && histLen < (int)fullHexLen && histLen <= 15) {
                prefixLen = histLen;
            } else {
                // Default: keep suffix around 9 hex digits (2^36 = 68.7B keys per prefix) for large ranges
                prefixLen = (fullHexLen > 9) ? (int)(fullHexLen - 9) : max(1, (int)fullHexLen - 6);
            }
        }
        if (prefixLen >= (int)fullHexLen) prefixLen = max(1, (int)fullHexLen - 1);
        if (prefixLen > 15) prefixLen = 15; // fits safely in uint64_t

        suffixLen = (int)fullHexLen - prefixLen;
        suffixStart.assign((size_t)max(0, suffixLen), '0');
        suffixEnd.assign((size_t)max(0, suffixLen), 'f');

        globalMin = hex_to_u64(rStartHex.substr(0, (size_t)prefixLen));
        globalMax = hex_to_u64(rEndHex.substr(0, (size_t)prefixLen));
    }

    bool interactiveDash = (display > 0) && Rotor::InitConsoleUI();

    if (!interactiveDash && display > 0) {
        printf("\n==============================================================================\n");
        if (cfg.pureRandom) {
            printf("  Rotor-Cuda PRO - Persistent Random Mode (CSPRNG Jumps)\n");
            printf("==============================================================================\n");
            printf("  [*] Search Range  : %s -> %s\n", rStartHex.c_str(), rEndHex.c_str());
            printf("  [*] Random Jump   : Every %llu billion keys (CSPRNG parallel anchors)\n",
                   (unsigned long long)(rKey > 0 ? rKey : 10ULL));
        } else if (cfg.directRange) {
            printf("  Rotor-Cuda PRO - Direct Exact-Range Scan\n");
            printf("==============================================================================\n");
            printf("  [*] Search Range  : %s -> %s\n", rStartHex.c_str(), rEndHex.c_str());
            printf("  [*] Output File   : %s\n", outputFile.c_str());
        } else {
            printf("  Rotor-Cuda PRO - Persistent Auto-Mode (Zero-Restart + Smart Filter)\n");
            printf("==============================================================================\n");
            printf("  [*] Global Range  : %s -> %s (%zu hex chars)\n", rStartHex.c_str(), rEndHex.c_str(), fullHexLen);
            printf("  [*] Prefix/Suffix : %d hex prefix + %d hex suffix (2^%d keys/prefix)\n",
                   prefixLen, suffixLen, suffixLen * 4);
            printf("  [*] Batch Size    : %d prefix(es)/batch | Filter Level: %d | Edge Skip: %.2f%%\n",
                   cfg.batchSize, cfg.filterLevel, cfg.edgeSkipPct);
            printf("  [*] History DB    : %s | Resume File: %s\n", cfg.historyFile.c_str(), cfg.resumeFile.c_str());
        }
        if (cfg.addrPrefixLen > 0 && searchMode == (int)SEARCH_MODE_SA) {
            printf("  [*] Addr Prefix   : First %d chars -> independent log file: %s\n",
                   cfg.addrPrefixLen, cfg.prefixOutFile.c_str());
        }
        printf("==============================================================================\n");
    }

    // In Smart Auto-Mode, check existing target output file before starting (supports custom -o files cleanly!)
    auto isDefaultFoundName = [](const string& outFn) -> bool {
        for (const auto& fn : FOUND_FILES) {
            if (outFn == fn) return true;
        }
        return false;
    };
    auto targetFoundFileExists = [&](std::string* matchedOut = nullptr) -> bool {
        if (!useSmartAuto) return false;
        if (isDefaultFoundName(outputFile)) {
            for (const auto& fn : FOUND_FILES) {
                if (file_exists(fn)) {
                    if (matchedOut) *matchedOut = fn;
                    return true;
                }
            }
            return false;
        }
        if (!outputFile.empty() && file_exists(outputFile)) {
            if (matchedOut) *matchedOut = outputFile;
            return true;
        }
        return false;
    };

    {
        std::string existingFn;
        if (targetFoundFileExists(&existingFn)) {
            printf("\n[!!!] STOPPING: Found file already exists (%s).\n", existingFn.c_str());
            return 0;
        }
    }

    unique_ptr<SmartHistoryManager> history;
    if (useSmartAuto) {
        history.reset(new SmartHistoryManager(cfg.historyFile, prefixLen, globalMin, globalMax, cfg.edgeSkipPct, cfg.filterLevel, interactiveDash));
    }
    ResumeManager resume(cfg.resumeFile);

    // Track current active batch and any remaining tail from a larger resume range
    unsigned long long activeStart = 0;
    unsigned long long activeEnd   = 0;
    unsigned long long resumeTailEnd = 0;
    bool hasResumeTail = false;
    bool hasActiveBatch = false;
    bool directBatchIssued = false;

    auto getNextBatch = [&](string& outStartHex, string& outEndHex, string& outPrefixLabel,
                            int& outPrefixCount, uint64_t& outSkippedWeak,
                            double& outGlobalPct, bool& outIsResumed) -> bool {
        if (should_exit) return false;
        if (targetFoundFileExists()) return false;

        if (cfg.directRange) {
            if (directBatchIssued) return false;
            directBatchIssued = true;
            outStartHex = rStartHex;
            outEndHex   = rEndHex;
            outPrefixLabel = "Direct Range";
            outPrefixCount = 1;
            outSkippedWeak = 0;
            outGlobalPct = 0.0;
            outIsResumed = false;
            return true;
        }

        if (cfg.pureRandom || !history) {
            outStartHex = rStartHex;
            outEndHex   = rEndHex;
            outPrefixLabel = "random";
            outPrefixCount = 1;
            outSkippedWeak = 0;
            outGlobalPct = 0.0;
            outIsResumed = false;
            return true;
        }

        unsigned long long s = 0, e = 0;
        int cnt = 0;
        hasResumeTail = false;
        resumeTailEnd = 0;
        outIsResumed = false;

        if (resume.exists() && resume.load(s, e)) {
            if (s >= globalMin && e <= globalMax && e >= s) {
                // Chunk large multi-prefix resume ranges by cfg.batchSize so progress saves every batch!
                unsigned long long totalRem = e - s + 1;
                if (totalRem > (unsigned long long)cfg.batchSize) {
                    hasResumeTail = true;
                    resumeTailEnd = e;
                    e = s + (unsigned long long)cfg.batchSize - 1;
                    cnt = cfg.batchSize;
                } else {
                    cnt = (int)totalRem;
                }
                outIsResumed = true;
            } else {
                // Resume state belongs to a different range/prefix length - clear it
                resume.removeFile();
                cnt = 0;
            }
        }

        if (cnt == 0) {
            if (!history->pick_next_batch(cfg.batchSize, s, cnt)) {
                return false;
            }
            e = s + (unsigned long long)cnt - 1;
            resume.save(s, e);
        }

        activeStart = s;
        activeEnd   = e;
        hasActiveBatch = true;

        string sPre = u64_to_hex(s, prefixLen);
        string ePre = u64_to_hex(e, prefixLen);
        outStartHex = sPre + suffixStart;
        outEndHex   = ePre + suffixEnd;
        outPrefixLabel = (s == e) ? sPre : (sPre + ".." + ePre);
        outPrefixCount = cnt;
        outSkippedWeak = history->get_skipped_weak();
        outGlobalPct = history->get_progress();
        return true;
    };

    auto onBatchDone = [&](bool foundKey, double /*batchKeys*/, double /*batchSeconds*/) {
        if (!useSmartAuto || !history) return;
        if (!hasActiveBatch) return;
        if (foundKey) {
            resume.removeFile();
            history->compact_save();
            hasActiveBatch = false;
            return;
        }
        history->add_range(activeStart, activeEnd);
        if (hasResumeTail && activeEnd < resumeTailEnd) {
            resume.save(activeEnd + 1, resumeTailEnd);
        } else {
            resume.removeFile();
        }
        hasActiveBatch = false;
    };

    // Suppress stray constructor/prefix startup prints when the unified interactive dashboard is active
    if (interactiveDash) {
        gAutoDashboardActive = true;
    }

    // Instantiate Rotor ONCE and keep engine alive across all batches!
    Rotor* v = nullptr;
    if (searchMode == (int)SEARCH_MODE_SA || searchMode == (int)SEARCH_MODE_SX) {
        v = new Rotor(hashORxpoint, compMode, searchMode, coinType, useGpu, outputFile, useSSE,
                      maxFound, rKey, nbit2, next, zet, display,
                      rStartHex, rEndHex, should_exit);
    } else {
        v = new Rotor(inputFile, compMode, searchMode, coinType, useGpu, outputFile, useSSE,
                      maxFound, rKey, nbit2, next, zet, display,
                      rStartHex, rEndHex, should_exit);
    }

    if (cfg.addrPrefixLen > 0 && searchMode == (int)SEARCH_MODE_SA) {
        string fullAddr = (coinType == COIN_ETH) ? ("0x" + targetAddress) : targetAddress;
        if (!v->ConfigureAddressPrefix(fullAddr, cfg.addrPrefixLen, cfg.prefixOutFile)) {
            gAutoDashboardActive = false;
            printf("  Error: Failed to configure --prefix %d for target address %s\n",
                   cfg.addrPrefixLen, fullAddr.c_str());
            delete v;
            return -1;
        }
    }

    // Format start timestamp cleanly (without trailing newline)
    time_t nowTs = time(nullptr);
    string startTsStr;
    if (const char* ct = ctime(&nowTs)) {
        startTsStr = ct;
        while (!startTsStr.empty() && (startTsStr.back() == '\n' || startTsStr.back() == '\r')) {
            startTsStr.pop_back();
        }
    }
    Int gEndInt;
    gEndInt.SetBase16(rEndHex.c_str());
    Int gDiffInt(&eChk);
    gDiffInt.Sub(&sChk);
    int spanBits = gDiffInt.GetBitLength();
    if (spanBits <= 0) spanBits = 1;
    Int gCountInt(&gDiffInt);
    gCountInt.AddOne();

    std::string modeSummary = (coinType == COIN_ETH)
        ? std::string("ETH Uncompressed")
        : (compMode == SEARCH_COMPRESSED ? std::string("BTC Compressed")
           : (compMode == SEARCH_UNCOMPRESSED ? std::string("BTC Uncompressed") : std::string("BTC Comp+Uncomp")));

    AutoModeUIInfo uiInfo;
    if (searchMode == (int)SEARCH_MODE_SA) {
        uiInfo.targetLabel = (coinType == COIN_ETH) ? ("0x" + targetAddress) : targetAddress;
    } else if (searchMode == (int)SEARCH_MODE_SX) {
        uiInfo.targetLabel = "XPoint: " + targetAddress;
    } else {
        char mbuf[256];
        const char* kind = (searchMode == (int)SEARCH_MODE_MX) ? "XPoints"
                         : ((coinType == COIN_ETH) ? "ETH addrs" : "BTC addrs");
        double bloomMB = (double)v->GetBloomBytes() / (1024.0 * 1024.0);
        snprintf(mbuf, sizeof(mbuf), "%s   (%llu %s | Bloom %.2f MB)",
                 inputFile.c_str(), (unsigned long long)v->GetTargetCount(), kind, bloomMB);
        uiInfo.targetLabel = mbuf;
    }
    uiInfo.filterLevel = cfg.filterLevel;
    uiInfo.edgeSkipPct = cfg.edgeSkipPct;
    uiInfo.prefixLen = prefixLen;
    uiInfo.suffixLen = suffixLen;
    uiInfo.batchSize = cfg.batchSize;
    uiInfo.historyFile = cfg.historyFile;
    uiInfo.resumeFile = cfg.resumeFile;
    uiInfo.addrPrefixStr = v->GetAddrPrefixStr();
    uiInfo.addrPrefixChars = cfg.addrPrefixLen;
    uiInfo.addrPrefixRangesCount = v->GetAddrPrefixRangesCount();
    uiInfo.prefixOutFile = cfg.prefixOutFile;
    uiInfo.pureRandom = cfg.pureRandom;
    uiInfo.directRange = cfg.directRange;
    uiInfo.rKeyBillion = (rKey > 0) ? rKey : 10ULL;
    uiInfo.globalRangeStartHex = rStartHex;
    uiInfo.globalRangeEndHex = rEndHex;
    uiInfo.globalBits = gEndInt.GetBitLength();
    uiInfo.spanBits = spanBits;
    uiInfo.spanKeysD = gCountInt.ToDouble();
    uiInfo.outputFile = outputFile.empty() ? "Found.txt" : outputFile;
    uiInfo.modeSummary = modeSummary;
    uiInfo.display = display;
    uiInfo.startTimeStr = startTsStr;
    if (history) {
        uiInfo.effRangeStartHex = history->get_eff_min_hex();
        uiInfo.effRangeEndHex = history->get_eff_max_hex();
        uiInfo.varyingBits = history->get_varying_bits();
        uiInfo.minPop = history->get_min_pop();
        uiInfo.maxPop = history->get_max_pop();
        uiInfo.getHistoryStats = [&](uint64_t& intervalsOut, uint64_t& gapsOut, double& globalPctOut) {
            intervalsOut = (uint64_t)history->get_interval_count();
            gapsOut = (uint64_t)history->get_gap_count();
            globalPctOut = history->get_progress();
        };
    }

    if (useGpu) {
        v->RunPersistentGPUAuto(gpuId, gridSize, should_exit, uiInfo, getNextBatch, onBatchDone);
        gAutoDashboardActive = false;
    } else {
        int cpuTh = (nbCPUThread > 0) ? nbCPUThread : std::max(1, Timer::getCoreNumber());
        v->RunPersistentCPUAuto(cpuTh, should_exit, uiInfo, getNextBatch, onBatchDone);
        gAutoDashboardActive = false;
    }

    delete v;
    if (display > 0) {
        if (useSmartAuto && history) {
            history->compact_save();
            printf("\n[*] AutoMode exited cleanly. History safely persisted.\n");
        } else if (cfg.pureRandom) {
            printf("\n[*] Random Mode exited cleanly.\n");
        } else {
            printf("\n[*] Direct Range Scan exited cleanly.\n");
        }
    } else if (useSmartAuto && history) {
        history->compact_save();
    }
    return 0;
}
