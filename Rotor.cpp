#include "Rotor.h"
#include "GmpUtil.h"
#include "Base58.h"
#include "sha256.cpp"
#include "hash/keccak160.h"
#include "IntGroup.h"
#include "Timer.h"
#include "hash/ripemd160.h"
#include <cstring>
#include <cmath>
#include <algorithm>
#include <iostream>
#include <cassert>
#include <sstream>
#include <thread>
#include <atomic>
#include <memory>
#include <mutex>
#include <random>
#include <csignal>
#include <stdlib.h>

extern volatile int gThermalPauseRequested;
extern bool gAutoDashboardActive;
#include <stdio.h>
#include <time.h>
#ifndef WIN64
#include <pthread.h>
#include <unistd.h>
#include <sys/ioctl.h>
#else
#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif
#endif

using namespace std;

Point Gn[CPU_GRP_SIZE / 2];
Point _2Gn;

// ----------------------------------------------------------------------------

Rotor::Rotor(const std::string& inputFile, int compMode, int searchMode, int coinType, bool useGpu,
	const std::string& outputFile, bool useSSE, uint32_t maxFound, uint64_t rKey, int nbit2, int next, int zet, int display,
	const std::string& rangeStart, const std::string& rangeEnd, bool& should_exit)
{
	this->compMode = compMode;
	this->useGpu = useGpu;
	this->outputFile = outputFile;
	this->useSSE = useSSE;
	this->endOfSearch = false;
	this->nbCPUThread = 0;
	this->nbGPUThread = 0;
	this->nbFoundKey = 0;
	this->inputFile = inputFile;
	this->maxFound = maxFound;
	this->rKey = rKey;
	this->nbit2 = nbit2;
	this->next = next;
	this->zet = zet;
	this->display = display;
	this->stroka = stroka;
	this->searchMode = searchMode;
	this->coinType = coinType;
	this->rangeStart.SetBase16(rangeStart.c_str());
	this->rangeStart8.SetBase16(rangeStart.c_str());
	this->rhex.SetBase16(rangeStart.c_str());
	this->rangeEnd.SetBase16(rangeEnd.c_str());
	this->rangeDiff2.Set(&this->rangeEnd);
	this->rangeDiff2.Sub(&this->rangeStart);
	this->rangeDiffbar.Set(&this->rangeDiff2);
	this->rangeDiffcp.Set(&this->rangeDiff2);
	this->lastrKey = 0;

	secp = new Secp256K1();
	secp->Init();
#ifdef WIN64
	ghMutex = CreateMutex(NULL, FALSE, NULL);
#endif

	// load file
	FILE* wfd;
	uint64_t N = 0;

	wfd = fopen(this->inputFile.c_str(), "rb");
	if (!wfd) {
		printf("  %s can not open\n", this->inputFile.c_str());
		exit(1);
	}

#ifdef WIN64
	_fseeki64(wfd, 0, SEEK_END);
	N = _ftelli64(wfd);
#else
	fseek(wfd, 0, SEEK_END);
	N = ftell(wfd);
#endif

	int K_LENGTH = 20;
	if (this->searchMode == (int)SEARCH_MODE_MX)
		K_LENGTH = 32;

	N = N / K_LENGTH;
	rewind(wfd);

	DATA = (uint8_t*)malloc(N * K_LENGTH);
	memset(DATA, 0, N * K_LENGTH);

	uint8_t* buf = (uint8_t*)malloc(K_LENGTH);;

	bloom = new Bloom(2 * N, 0.000001);

	uint64_t percent = (N - 1) / 100;
	uint64_t i = 0;
	if (!gAutoDashboardActive && display > 0) printf("\n");
	while (i < N && !should_exit) {
		memset(buf, 0, K_LENGTH);
		memset(DATA + (i * K_LENGTH), 0, K_LENGTH);
		if (fread(buf, 1, K_LENGTH, wfd) == K_LENGTH) {
			bloom->add(buf, K_LENGTH);
			memcpy(DATA + (i * K_LENGTH), buf, K_LENGTH);
			if (display > 0 && (percent != 0) && i % percent == 0) {
				printf("\r  Loading targets : %llu %%", (unsigned long long)(i / percent));
				fflush(stdout);
			}
		}
		i++;
	}
	fclose(wfd);
	free(buf);

	if (should_exit) {
		delete secp;
		delete bloom;
		if (DATA)
			free(DATA);
		exit(0);
	}

	BLOOM_N = bloom->get_bytes();
	TOTAL_COUNT = N;
	targetCounter = i;
	if (!gAutoDashboardActive && display > 0) {
		if (coinType == COIN_BTC) {
			if (searchMode == (int)SEARCH_MODE_MA)
				printf("\n  Loaded       : %s Bitcoin addresses\n", formatThousands(i).c_str());
			else if (searchMode == (int)SEARCH_MODE_MX)
				printf("\n  Loaded       : %s Bitcoin xpoints\n", formatThousands(i).c_str());
		}
		else {
			printf("\n  Loaded       : %s Ethereum addresses\n", formatThousands(i).c_str());
		}

		printf("\n");
		bloom->print();
		printf("\n");
	}

	InitGenratorTable();

}

// ----------------------------------------------------------------------------

Rotor::Rotor(const std::vector<unsigned char>& hashORxpoint, int compMode, int searchMode, int coinType,
	bool useGpu, const std::string& outputFile, bool useSSE, uint32_t maxFound, uint64_t rKey, int nbit2, int next, int zet, int display,
	const std::string& rangeStart, const std::string& rangeEnd, bool& should_exit)
{
	this->compMode = compMode;
	this->useGpu = useGpu;
	this->outputFile = outputFile;
	this->useSSE = useSSE;
	this->endOfSearch = false;
	this->nbCPUThread = 0;
	this->nbGPUThread = 0;
	this->nbFoundKey = 0;
	this->maxFound = maxFound;
	this->rKey = rKey;
	this->next = next;
	this->zet = zet;
	this->display = display;
	this->stroka = stroka;
	this->searchMode = searchMode;
	this->coinType = coinType;
	this->rangeStart.SetBase16(rangeStart.c_str());
	this->rangeStart8.SetBase16(rangeStart.c_str());
	this->rhex.SetBase16(rangeStart.c_str());
	this->rangeEnd.SetBase16(rangeEnd.c_str());
	this->rangeDiff2.Set(&this->rangeEnd);
	this->rangeDiff2.Sub(&this->rangeStart);
	this->rangeDiffcp.Set(&this->rangeDiff2);
	this->rangeDiffbar.Set(&this->rangeDiff2);
	this->targetCounter = 1;
	this->nbit2 = nbit2;
	secp = new Secp256K1();
	secp->Init();
#ifdef WIN64
	ghMutex = CreateMutex(NULL, FALSE, NULL);
#endif

	if (this->searchMode == (int)SEARCH_MODE_SA) {
		assert(hashORxpoint.size() == 20);
		for (size_t i = 0; i < hashORxpoint.size(); i++) {
			((uint8_t*)hash160Keccak)[i] = hashORxpoint.at(i);
		}
	}
	else if (this->searchMode == (int)SEARCH_MODE_SX) {
		assert(hashORxpoint.size() == 32);
		for (size_t i = 0; i < hashORxpoint.size(); i++) {
			((uint8_t*)xpoint)[i] = hashORxpoint.at(i);
		}
	}
	if (!gAutoDashboardActive) printf("\n");

	InitGenratorTable();
}

// ----------------------------------------------------------------------------

void Rotor::InitGenratorTable()
{
	// Compute Generator table G[n] = (n+1)*G
	Point g = secp->G;
	Gn[0] = g;
	g = secp->DoubleDirect(g);
	Gn[1] = g;
	for (int i = 2; i < CPU_GRP_SIZE / 2; i++) {
		g = secp->AddDirect(g, secp->G);
		Gn[i] = g;
	}
	// _2Gn = CPU_GRP_SIZE*G
	_2Gn = secp->DoubleDirect(Gn[CPU_GRP_SIZE / 2 - 1]);

	if (gAutoDashboardActive) {
		return;
	}

	char* ctimeBuff;
	time_t now = time(NULL);
	ctimeBuff = ctime(&now);
	printf("  Start Time   : %s", ctimeBuff);

	if (rKey < 1) {

		if (next > 0) {
			ifstream file777("Rotor-Cuda_Continue.bat");
			string s777;
			string kogda;

			for (int i = 0; i < 5; i++) {
				getline(file777, s777);

				if (i == 1) {
					stroka = s777;
				}
				if (i == 3) {
					string kogda = s777;
					if (kogda != "") {
						printf("  Rotor        : Continuing search from BAT file. Checkpoint %s \n\n", kogda.c_str());
					}
				}
				if (i == 4) {
					string streek = s777;
					std::istringstream iss(streek);
					iss >> value777;
					uint64_t dobb = value777 / 1;
					rhex.Add(dobb);
				}
			}

			if (kogda == "") {
				ifstream file778("Rotor-Cuda_START.bat");
				string s778;
				string kogda;
				stroka = "";
				for (int i = 0; i < 3; i++) {
					getline(file778, s778);

					if (i == 1) {
						stroka = s778;
					}
				}
			}
		}
	}
	if (display == 0) {

		if (rKey == 0) {
			
			if (nbit2 > 0) {
				Int tThreads77;
				tThreads77.SetInt32(nbit2);
				rangeDiffcp.Div(&tThreads77);

				gir.Set(&rangeDiff2);
				Int reh;
				uint64_t nextt99;
				nextt99 = value777 * 1;
				reh.Add(nextt99);
				gir.Sub(&reh);
				if (value777 > 1) {
					printf("\n  Rotor info   : Continuation... Divide the remaining range %s (%d bit) into CPU %d cores \n", gir.GetBase16().c_str(), gir.GetBitLength(), nbit2);
				}
			}
		}
	}
	else {

		if (rKey == 0) {
			printf("  Global start : %s (%d bit)\n", this->rangeStart.GetBase16().c_str(), this->rangeStart.GetBitLength());
			printf("  Global end   : %s (%d bit)\n", this->rangeEnd.GetBase16().c_str(), this->rangeEnd.GetBitLength());
			printf("  Global range : %s (%d bit)\n", this->rangeDiff2.GetBase16().c_str(), this->rangeDiff2.GetBitLength());

			if (nbit2 > 0) {
				Int tThreads77;
				tThreads77.SetInt32(nbit2);
				rangeDiffcp.Div(&tThreads77);

				gir.Set(&rangeDiff2);
				Int reh;
				uint64_t nextt99;
				nextt99 = value777 * 1;
				reh.Add(nextt99);
				gir.Sub(&reh);
				if (value777 > 1) {
					printf("\n  Rotor info   : Continuation... Divide the remaining range %s (%d bit) into CPU %d cores \n", gir.GetBase16().c_str(), gir.GetBitLength(), nbit2);
				}
				else {
					printf("\n  Rotor info   : Divide the range %s (%d bit) into CPU %d cores for fast parallel search \n", rangeDiff2.GetBase16().c_str(), rangeDiff2.GetBitLength(), nbit2);
				}
			}
		}
	
	}
	
}

// ----------------------------------------------------------------------------

Rotor::~Rotor()
{
	delete secp;
	if (searchMode == (int)SEARCH_MODE_MA || searchMode == (int)SEARCH_MODE_MX)
		delete bloom;
	if (DATA)
		free(DATA);
#ifdef WIN64
	if (ghMutex)
		CloseHandle(ghMutex);
#endif
}

// ----------------------------------------------------------------------------

double log1(double x)
{
	// Use taylor series to approximate log(1-x)
	return -x - (x * x) / 2.0 - (x * x * x) / 3.0 - (x * x * x * x) / 4.0;
}

static void getTerminalSize(int& outCols, int& outRows);
static int dashVisibleWidth(const std::string& s);
static std::string dashClampAnsi(const std::string& s, int maxVisible, int& outVis);
static std::string dashTrunc(const std::string& s, size_t maxLen);

static std::string greenBoxLine(const std::string& margin, const std::string& styledInner, int innerWidth)
{
	int vis = 0;
	std::string clamped = dashClampAnsi(styledInner, innerWidth, vis);
	int pad = (vis < innerWidth) ? (innerWidth - vis) : 0;
	std::string out;
	out.reserve(margin.size() + clamped.size() + pad + 48);
	out += margin;
	out += "\033[1;92m\xE2\x95\x91\033[0m"; // ║ (bright emerald green)
	out += clamped;
	if (pad > 0) out.append((size_t)pad, ' ');
	out += "\033[1;92m\xE2\x95\x91\033[0m\033[K\n";
	return out;
}

static std::string greenRuleLine(const std::string& margin, const char* left, const char* fill, const char* right, int innerWidth)
{
	std::string out;
	out.reserve(margin.size() + innerWidth * 3 + 36);
	out += margin;
	out += "\033[1;92m";
	out += left;
	for (int i = 0; i < innerWidth; ++i) out += fill;
	out += right;
	out += "\033[0m\033[K\n";
	return out;
}

static std::string greenFooterLine(const std::string& margin, const std::string& styledBadge, int badgeVis, int innerWidth)
{
	if (badgeVis + 4 > innerWidth) {
		return greenRuleLine(margin, "\xE2\x95\x9A", "\xE2\x95\x90", "\xE2\x95\x9D", innerWidth);
	}
	int rem = innerWidth - badgeVis;
	int leftEq = rem / 2;
	int rightEq = rem - leftEq;
	std::string out;
	out.reserve(margin.size() + innerWidth * 3 + 96);
	out += margin;
	out += "\033[1;92m\xE2\x95\x9A"; // ╚
	for (int i = 0; i < leftEq; ++i) out += "\xE2\x95\x90";
	out += "\033[0m" + styledBadge + "\033[1;92m";
	for (int i = 0; i < rightEq; ++i) out += "\xE2\x95\x90";
	out += "\xE2\x95\x9D\033[0m\033[K\n"; // ╝
	return out;
}

static std::string buildGreenCelebrationBox(
	const std::string& addr,
	const std::string& pAddr,
	const std::string& pAddrHex,
	const std::string& pubKey,
	int coinType,
	const std::string& outputFile,
	bool useAnsi)
{
	static const char* DEV_BTC_ADDR = "bc1qsca4zt69ny9hc54wqd4neu6eu2shh2cr8ezfn0";
	static const char* DEV_TELEGRAM = "@Dellcmd";

	if (!useAnsi) {
		std::string plain = "\n  +==============================================================================================+\n";
		plain += "  |   * CONGRATULATIONS! PRIVATE KEY SUCCESSFULLY DISCOVERED! *                                  |\n";
		plain += "  +----------------------------------------------------------------------------------------------+\n";
		plain += "  |  PubAddress : " + addr + "\n";
		if (coinType == COIN_BTC) {
			plain += "  |  Priv (WIF) : " + pAddr + "\n";
		}
		plain += "  |  Priv (HEX) : " + pAddrHex + "\n";
		plain += "  |  PubK (HEX) : " + pubKey + "\n";
		if (!outputFile.empty()) {
			plain += "  |  Saved File : " + outputFile + "\n";
		}
		plain += "  +----------------------------------------------------------------------------------------------+\n";
		plain += "  |  Congratulations on your discovery! Support ongoing RotorCuda-PRO development:               |\n";
		plain += std::string("  |  Support BTC: ") + DEV_BTC_ADDR + "   |   Telegram: " + DEV_TELEGRAM + "\n";
		plain += "  +==============================================================================================+\n\n";
		return plain;
	}

	int termCols = 116, termRows = 28;
	getTerminalSize(termCols, termRows);
	int boxW = std::max(78, std::min(120, (termCols >= 84) ? (termCols - 4) : (termCols - 2)));
	int innerW = boxW - 2;
	std::string margin = (termCols >= boxW + 4) ? "  " : "";
	int valW = std::max(40, innerW - 19);
	bool wide = (innerW >= 92);

	std::string box;
	box.reserve(3072);
	box += "\n";

	// Top bright-green border
	box += greenRuleLine(margin, "\xE2\x95\x94", "\xE2\x95\x90", "\xE2\x95\x97", innerW); // ╔═╗

	// Celebratory Title Banner with joyful golden & emerald symbols (★ ✦ ♛)
	{
		std::string left;
		if (wide) {
			left = "  \033[1;93m\xE2\x98\x85 \xE2\x9C\xA6 \xE2\x99\x9B\033[0m   \033[1;92mCONGRATULATIONS! PRIVATE KEY SUCCESSFULLY DISCOVERED!\033[0m   \033[1;93m\xE2\x99\x9B \xE2\x9C\xA6 \xE2\x98\x85\033[0m";
		} else {
			left = "  \033[1;93m\xE2\x98\x85 \xE2\x9C\xA6\033[0m \033[1;92mCONGRATULATIONS! PRIVATE KEY DISCOVERED!\033[0m \033[1;93m\xE2\x9C\xA6 \xE2\x98\x85\033[0m";
		}
		std::string right = "\033[90m[\033[0m \033[1;92m\xE2\x9C\x93 SAVED\033[0m \033[90m]\033[0m  ";
		int gap = innerW - dashVisibleWidth(left) - dashVisibleWidth(right);
		if (gap < 1) gap = 1;
		box += greenBoxLine(margin, left + std::string((size_t)gap, ' ') + right, innerW);
	}

	// Divider
	box += greenRuleLine(margin, "\xE2\x95\xA0", "\xE2\x95\x90", "\xE2\x95\xA3", innerW); // ╠═╣

	// Discovered Result Rows — ALL rendered in vivid bright emerald green!
	box += greenBoxLine(margin,
		"  \033[1;92m\xE2\x98\x85 PubAddress :\033[0m \033[1;92m" + dashTrunc(addr, (size_t)valW) + "\033[0m",
		innerW);
	if (coinType == COIN_BTC) {
		box += greenBoxLine(margin,
			"  \033[1;92m\xE2\x98\x85 Priv (WIF) :\033[0m \033[1;92m" + dashTrunc(pAddr, (size_t)valW) + "\033[0m",
			innerW);
	}
	box += greenBoxLine(margin,
		"  \033[1;92m\xE2\x98\x85 Priv (HEX) :\033[0m \033[1;92m" + dashTrunc(pAddrHex, (size_t)valW) + "\033[0m",
		innerW);
	box += greenBoxLine(margin,
		"  \033[1;92m\xE2\x98\x85 PubK (HEX) :\033[0m \033[1;92m" + dashTrunc(pubKey, (size_t)valW) + "\033[0m",
		innerW);
	if (!outputFile.empty()) {
		box += greenBoxLine(margin,
			"  \033[1;32m\xE2\x9C\x93 Saved File :\033[0m \033[1;92m" + dashTrunc(outputFile, (size_t)valW) + "\033[0m",
			innerW);
	}

	// Divider before Developer Support & Celebration section
	box += greenRuleLine(margin, "\xE2\x95\xA0", "\xE2\x95\x90", "\xE2\x95\xA3", innerW); // ╠═╣

	if (wide) {
		box += greenBoxLine(margin,
			"  \033[1;93m\xE2\x99\xA5 \xE2\x9C\xA6\033[0m \033[1;97mCongratulations on your lucky win! Support the developer to keep RotorCuda-PRO growing:\033[0m",
			innerW);
		box += greenBoxLine(margin,
			std::string("  \033[1;93m\xE2\x97\x86 Support BTC :\033[0m \033[1;92m") + DEV_BTC_ADDR
			+ "\033[0m   \033[90m|\033[0m   \033[1;96mTelegram: " + DEV_TELEGRAM + "\033[0m",
			innerW);
	} else {
		box += greenBoxLine(margin,
			"  \033[1;93m\xE2\x99\xA5\033[0m \033[1;97mCongratulations! Support RotorCuda-PRO developer:\033[0m",
			innerW);
		box += greenBoxLine(margin,
			std::string("  \033[1;93m\xE2\x97\x86 BTC :\033[0m \033[1;92m") + DEV_BTC_ADDR + "\033[0m",
			innerW);
	}

	// Bottom celebratory border
	std::string footStyled = "\033[1;93m [ \xE2\x98\x85 \xE2\x9C\xA6  HAPPY HUNTING & THANK YOU FOR YOUR SUPPORT!  \xE2\x9C\xA6 \xE2\x98\x85 ] \033[0m";
	int footVis = dashVisibleWidth(footStyled);
	box += greenFooterLine(margin, footStyled, footVis, innerW);
	return box;
}

void Rotor::output(std::string addr, std::string pAddr, std::string pAddrHex, std::string pubKey)
{

#ifdef WIN64
	WaitForSingleObject(ghMutex, INFINITE);
#else
	pthread_mutex_lock(&ghMutex);
#endif

	FILE* f = stdout;
	bool needToClose = false;

	if (outputFile.length() > 0) {
		f = fopen(outputFile.c_str(), "a");
		if (f == NULL) {
			printf("  Cannot open %s for writing\n", outputFile.c_str());
			f = stdout;
		}
		else {
			needToClose = true;
		}
	}

	if (needToClose) {
		fprintf(f, "PubAddress: %s\n", addr.c_str());
		if (coinType == COIN_BTC) {
			fprintf(f, "Priv (WIF): %s\n", pAddr.c_str());
		}
		fprintf(f, "Priv (HEX): %s\n", pAddrHex.c_str());
		fprintf(f, "PubK (HEX): %s\n", pubKey.c_str());
		fprintf(f, "======================================================================================\n");
		fflush(f);
		fclose(f);
	}

	bool useAnsiBox = (display > 0) && Rotor::InitConsoleUI();
	std::string block = buildGreenCelebrationBox(addr, pAddr, pAddrHex, pubKey, coinType, outputFile, useAnsiBox);

	lastFoundAddr = addr;
	lastFoundBlock = block;

	if (!gAutoDashboardActive) {
		fwrite(block.data(), 1, block.size(), stdout);
		fflush(stdout);
	}

#ifdef WIN64
	ReleaseMutex(ghMutex);
#else
	pthread_mutex_unlock(&ghMutex);
#endif

}

// ----------------------------------------------------------------------------
// Independent Address-Prefix Capture (--prefix N -> Prefix.txt) via CPU
// ----------------------------------------------------------------------------
static void intToBEHash5(Int& val, uint32_t outW[5])
{
	unsigned char b32[32];
	val.Get32Bytes(b32);
	// Low 20 bytes of big-endian 32-byte buffer are b32[12..31]
	for (int i = 0; i < 5; ++i) {
		const unsigned char* p = b32 + 12 + i * 4;
		outW[i] = ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | (uint32_t)p[3];
	}
}

bool Rotor::ConfigureAddressPrefix(const std::string& fullAddress, int prefixChars, const std::string& prefixFile)
{
	addrPrefixRanges.clear();
	addrPrefixStr.clear();
	addrPrefixLen = 0;
	prefixOutFile = prefixFile.empty() ? "Prefix.txt" : prefixFile;

	if (prefixChars <= 0) return true;

	if (coinType == COIN_ETH) {
		std::string hex = fullAddress;
		if (hex.size() >= 2 && hex[0] == '0' && (hex[1] == 'x' || hex[1] == 'X')) {
			hex = hex.substr(2);
		}
		std::transform(hex.begin(), hex.end(), hex.begin(), ::tolower);
		if (hex.size() != 40 || prefixChars >= 40) return false;

		addrPrefixStr = "0x" + hex.substr(0, (size_t)prefixChars);
		std::string minHex = hex.substr(0, (size_t)prefixChars) + std::string(40 - prefixChars, '0');
		std::string maxHex = hex.substr(0, (size_t)prefixChars) + std::string(40 - prefixChars, 'f');

		PrefixRange pr;
		for (int i = 0; i < 5; ++i) {
			pr.minW[i] = (uint32_t)strtoul(minHex.substr(i * 8, 8).c_str(), nullptr, 16);
			pr.maxW[i] = (uint32_t)strtoul(maxHex.substr(i * 8, 8).c_str(), nullptr, 16);
		}
		addrPrefixRanges.push_back(pr);
		addrPrefixLen = prefixChars;
		if (!gAutoDashboardActive) {
			printf("  [*] Addr Prefix   : \"%s\" (%d hex chars, 1 Keccak160 range) -> %s\n",
				addrPrefixStr.c_str(), prefixChars, prefixOutFile.c_str());
		}
		return true;
	}

	// Bitcoin P2PKH Base58 prefix -> exact 160-bit Hash160 [H_min, H_max] interval(s)
	static const char* B58 = "123456789ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz";
	if (fullAddress.empty() || fullAddress[0] != '1' || prefixChars >= (int)fullAddress.size()) {
		return false;
	}
	addrPrefixStr = fullAddress.substr(0, (size_t)prefixChars);

	int z = 0;
	while (z < prefixChars && addrPrefixStr[z] == '1') z++;

	if (z == prefixChars) {
		// All leading '1's: first (z - 1) bytes of Hash160 are 0x00
		int remBits = 160 - 8 * (z - 1);
		if (remBits < 0) return false;
		Int hMin((uint64_t)0);
		Int hMax((uint64_t)1);
		if (remBits > 0) {
			hMax.ShiftL((uint32_t)remBits);
			hMax.SubOne();
		} else {
			hMax.SetInt32(0);
		}
		PrefixRange pr;
		intToBEHash5(hMin, pr.minW);
		intToBEHash5(hMax, pr.maxW);
		addrPrefixRanges.push_back(pr);
	} else {
		Int valS((uint64_t)0);
		for (int i = z; i < prefixChars; ++i) {
			const char* pos = strchr(B58, addrPrefixStr[i]);
			if (!pos) return false;
			valS.Mult((uint64_t)58);
			valS.Add((uint64_t)(pos - B58));
		}

		int m = 25 - z; // remaining non-zero-led bytes in 25-byte Base58Check payload
		if (m <= 0 || m > 24) return false;

		Int xLo((uint64_t)1);
		xLo.ShiftL((uint32_t)(8 * (m - 1)));
		Int xHi((uint64_t)1);
		xHi.ShiftL((uint32_t)(8 * m));
		xHi.SubOne();

		Int pow58((uint64_t)1);
		for (int L = prefixChars; L <= 35; ++L) {
			Int xMin(&valS);
			xMin.Mult(&pow58);

			if (xMin.IsGreater(&xHi)) break;

			Int xMax(&valS);
			xMax.AddOne();
			xMax.Mult(&pow58);
			xMax.SubOne();

			Int A = xMin.IsGreater(&xLo) ? xMin : xLo;
			Int B = xMax.IsLower(&xHi) ? xMax : xHi;

			if (A.IsLowerOrEqual(&B)) {
				A.ShiftR32Bit(); // floor(A / 2^32) -> Hash160 min
				B.ShiftR32Bit(); // floor(B / 2^32) -> Hash160 max
				PrefixRange pr;
				intToBEHash5(A, pr.minW);
				intToBEHash5(B, pr.maxW);
				if ((int)addrPrefixRanges.size() < MAX_PFX_RANGES) {
					addrPrefixRanges.push_back(pr);
				}
			}

			if (L < 35) pow58.Mult((uint64_t)58);
		}
	}

	if (addrPrefixRanges.empty()) return false;
	addrPrefixLen = prefixChars;
	if (!gAutoDashboardActive) {
		printf("  [*] Addr Prefix   : \"%s\" (%d chars, %zu Hash160 range%s) -> %s\n",
			addrPrefixStr.c_str(), prefixChars, addrPrefixRanges.size(),
			(addrPrefixRanges.size() > 1) ? "s" : "", prefixOutFile.c_str());
	}
	return true;
}

bool Rotor::MatchHashPrefixCPU(const uint8_t* h20) const
{
	if (addrPrefixRanges.empty()) return false;
	uint32_t w[5];
	for (int i = 0; i < 5; ++i) {
		const uint8_t* p = h20 + i * 4;
		w[i] = ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | (uint32_t)p[3];
	}
	for (const auto& pr : addrPrefixRanges) {
		if (w[0] < pr.minW[0] || w[0] > pr.maxW[0]) continue;
		bool geMin = true;
		for (int j = 0; j < 5; ++j) {
			if (w[j] != pr.minW[j]) { geMin = (w[j] > pr.minW[j]); break; }
		}
		if (!geMin) continue;
		bool leMax = true;
		for (int j = 0; j < 5; ++j) {
			if (w[j] != pr.maxW[j]) { leMax = (w[j] < pr.maxW[j]); break; }
		}
		if (leMax) return true;
	}
	return false;
}

void Rotor::outputPrefix(std::string addr, std::string pAddr, std::string pAddrHex, std::string pubKey)
{
#ifdef WIN64
	WaitForSingleObject(ghMutex, INFINITE);
#else
	pthread_mutex_lock(&ghMutex);
#endif

	FILE* f = fopen(prefixOutFile.c_str(), "a");
	if (f != NULL) {
		fprintf(f, "PubAddress: %s\n", addr.c_str());
		if (coinType == COIN_BTC) {
			fprintf(f, "Priv (WIF): %s\n", pAddr.c_str());
		}
		fprintf(f, "Priv (HEX): %s\n", pAddrHex.c_str());
		fprintf(f, "PubK (HEX): %s\n", pubKey.c_str());
		fprintf(f, "======================================================================================\n");
		fflush(f);
		fclose(f);
	}
	uint64_t cnt = nbPrefixFound.fetch_add(1, std::memory_order_relaxed) + 1;
	lastPrefixAddr = addr;

	if (!gAutoDashboardActive) {
		printf("\n  [PREFIX #%llu] %s | Priv: %s -> %s\n",
			(unsigned long long)cnt, addr.c_str(), pAddrHex.c_str(), prefixOutFile.c_str());
		fflush(stdout);
	}

#ifdef WIN64
	ReleaseMutex(ghMutex);
#else
	pthread_mutex_unlock(&ghMutex);
#endif
}

bool Rotor::checkPrefixOnlyBTC(Int& key, int32_t incr, bool mode, std::string* matchedAddrOut)
{
	if (addrPrefixLen <= 0 || addrPrefixStr.empty()) return false;
	Int k(&key);
	k.Add((uint64_t)incr);
	Point p = secp->ComputePublicKey(&k);
	std::string addr = secp->GetAddress(mode, p);
	if (addr.size() >= addrPrefixStr.size() && addr.compare(0, addrPrefixStr.size(), addrPrefixStr) == 0) {
		outputPrefix(addr, secp->GetPrivAddress(mode, k), k.GetBase16(), secp->GetPublicKeyHex(mode, p));
		if (matchedAddrOut) *matchedAddrOut = addr;
		return true;
	}
	return false;
}

bool Rotor::checkPrefixOnlyETH(Int& key, int32_t incr, std::string* matchedAddrOut)
{
	if (addrPrefixLen <= 0 || addrPrefixStr.empty()) return false;
	Int k(&key);
	k.Add((uint64_t)incr);
	Point p = secp->ComputePublicKey(&k);
	std::string addr = secp->GetAddressETH(p);
	if (addr.size() >= addrPrefixStr.size() && addr.compare(0, addrPrefixStr.size(), addrPrefixStr) == 0) {
		outputPrefix(addr, k.GetBase16(), k.GetBase16(), secp->GetPublicKeyHexETH(p));
		if (matchedAddrOut) *matchedAddrOut = addr;
		return true;
	}
	return false;
}

// ----------------------------------------------------------------------------


bool Rotor::checkPrivKey(std::string addr, Int& key, int32_t incr, bool mode)
{
	Int k(&key), k2(&key);
	k.Add((uint64_t)incr);
	k2.Add((uint64_t)incr);
	// Compute public key and output result (do not print warning if address formats differ)
	Point p = secp->ComputePublicKey(&k);
	// Always output/save the key found (caller expects true to increment found count)
	output(addr, secp->GetPrivAddress(mode, k), k.GetBase16(), secp->GetPublicKeyHex(mode, p));
	return true;
}


bool Rotor::checkPrivKeyETH(std::string addr, Int& key, int32_t incr)
{
	Int k(&key), k2(&key);
	k.Add((uint64_t)incr);
	k2.Add((uint64_t)incr);
	// Check addresses
	Point p = secp->ComputePublicKey(&k);
	std::string px = p.x.GetBase16();
	std::string chkAddr = secp->GetAddressETH(p);
	if (chkAddr != addr) {
		//Key may be the opposite one (negative zero or compressed key)
		k.Neg();
		k.Add(&secp->order);
		p = secp->ComputePublicKey(&k);
		std::string chkAddr = secp->GetAddressETH(p);
		if (chkAddr != addr) {
			printf("\n==============================================================================================\n");
			printf("  PivK :%s\n", k2.GetBase16().c_str());
			printf("  Addr :%s\n", addr.c_str());
			printf("  PubX :%s\n", px.c_str());
			printf("  PivK :%s\n", k.GetBase16().c_str());
			printf("  Check:%s\n", chkAddr.c_str());
			printf("  PubX :%s\n", p.x.GetBase16().c_str());
			printf("\n");
			return false;
		}
	}
	output(addr, k.GetBase16()/*secp->GetPrivAddressETH(k)*/, k.GetBase16(), secp->GetPublicKeyHexETH(p));
	return true;
}

bool Rotor::checkPrivKeyX(Int& key, int32_t incr, bool mode)
{
	Int k(&key);
	k.Add((uint64_t)incr);
	Point p = secp->ComputePublicKey(&k);
	std::string addr = secp->GetAddress(mode, p);
	output(addr, secp->GetPrivAddress(mode, k), k.GetBase16(), secp->GetPublicKeyHex(mode, p));
	return true;
}

// ----------------------------------------------------------------------------

#ifdef WIN64
DWORD WINAPI _FindKeyCPU(LPVOID lpParam)
{
#else
void* _FindKeyCPU(void* lpParam)
{
#endif
	TH_PARAM* p = (TH_PARAM*)lpParam;
	p->obj->FindKeyCPU(p);
	return 0;
}

#ifdef WIN64
DWORD WINAPI _FindKeyGPU(LPVOID lpParam)
{
#else
void* _FindKeyGPU(void* lpParam)
{
#endif
	TH_PARAM* p = (TH_PARAM*)lpParam;
	p->obj->FindKeyGPU(p);
	return 0;
}

// ----------------------------------------------------------------------------

void Rotor::checkMultiAddresses(bool compressed, Int key, int i, Point p1)
{
	unsigned char h0[20];

	// Point
	secp->GetHash160(compressed, p1, h0);
	if (CheckBloomBinary(h0, 20) > 0) {
		std::string addr = secp->GetAddress(compressed, h0);
		if (checkPrivKey(addr, key, i, compressed)) {
			nbFoundKey++;
		}
	}
}

// ----------------------------------------------------------------------------

void Rotor::checkMultiAddressesETH(Int key, int i, Point p1)
{
	unsigned char h0[20];

	// Point
	secp->GetHashETH(p1, h0);
	if (CheckBloomBinary(h0, 20) > 0) {
		std::string addr = secp->GetAddressETH(h0);
		if (checkPrivKeyETH(addr, key, i)) {
			nbFoundKey++;
		}
	}
}

// ----------------------------------------------------------------------------

void Rotor::checkSingleAddress(bool compressed, Int key, int i, Point p1)
{
	unsigned char h0[20];

	// Point
	secp->GetHash160(compressed, p1, h0);
	if (MatchHash((uint32_t*)h0)) {
		std::string addr = secp->GetAddress(compressed, h0);
		if (checkPrivKey(addr, key, i, compressed)) {
			nbFoundKey++;
		}
	} else if (addrPrefixLen > 0 && MatchHashPrefixCPU(h0)) {
		checkPrefixOnlyBTC(key, i, compressed);
	}
}

// ----------------------------------------------------------------------------

void Rotor::checkSingleAddressETH(Int key, int i, Point p1)
{
	unsigned char h0[20];

	// Point
	secp->GetHashETH(p1, h0);
	if (MatchHash((uint32_t*)h0)) {
		std::string addr = secp->GetAddressETH(h0);
		if (checkPrivKeyETH(addr, key, i)) {
			nbFoundKey++;
		}
	} else if (addrPrefixLen > 0 && MatchHashPrefixCPU(h0)) {
		checkPrefixOnlyETH(key, i);
	}
}

// ----------------------------------------------------------------------------

void Rotor::checkMultiXPoints(bool compressed, Int key, int i, Point p1)
{
	unsigned char h0[32];

	// Point
	secp->GetXBytes(compressed, p1, h0);
	if (CheckBloomBinary(h0, 32) > 0) {
		if (checkPrivKeyX(key, i, compressed)) {
			nbFoundKey++;
		}
	}
}

// ----------------------------------------------------------------------------

void Rotor::checkSingleXPoint(bool compressed, Int key, int i, Point p1)
{
	unsigned char h0[32];

	// Point
	secp->GetXBytes(compressed, p1, h0);
	if (MatchXPoint((uint32_t*)h0)) {
		if (checkPrivKeyX(key, i, compressed)) {
			nbFoundKey++;
		}
	}
}

// ----------------------------------------------------------------------------

void Rotor::checkMultiAddressesSSE(bool compressed, Int key, int i, Point p1, Point p2, Point p3, Point p4)
{
	unsigned char h0[20];
	unsigned char h1[20];
	unsigned char h2[20];
	unsigned char h3[20];

	// Point -------------------------------------------------------------------------
	secp->GetHash160(compressed, p1, p2, p3, p4, h0, h1, h2, h3);
	if (CheckBloomBinary(h0, 20) > 0) {
		std::string addr = secp->GetAddress(compressed, h0);
		if (checkPrivKey(addr, key, i + 0, compressed)) {
			nbFoundKey++;
		}
	}
	if (CheckBloomBinary(h1, 20) > 0) {
		std::string addr = secp->GetAddress(compressed, h1);
		if (checkPrivKey(addr, key, i + 1, compressed)) {
			nbFoundKey++;
		}
	}
	if (CheckBloomBinary(h2, 20) > 0) {
		std::string addr = secp->GetAddress(compressed, h2);
		if (checkPrivKey(addr, key, i + 2, compressed)) {
			nbFoundKey++;
		}
	}
	if (CheckBloomBinary(h3, 20) > 0) {
		std::string addr = secp->GetAddress(compressed, h3);
		if (checkPrivKey(addr, key, i + 3, compressed)) {
			nbFoundKey++;
		}
	}

}

// ----------------------------------------------------------------------------

void Rotor::checkSingleAddressesSSE(bool compressed, Int key, int i, Point p1, Point p2, Point p3, Point p4)
{
	unsigned char h0[20];
	unsigned char h1[20];
	unsigned char h2[20];
	unsigned char h3[20];

	// Point -------------------------------------------------------------------------
	secp->GetHash160(compressed, p1, p2, p3, p4, h0, h1, h2, h3);
	if (MatchHash((uint32_t*)h0)) {
		std::string addr = secp->GetAddress(compressed, h0);
		if (checkPrivKey(addr, key, i + 0, compressed)) {
			nbFoundKey++;
		}
	} else if (addrPrefixLen > 0 && MatchHashPrefixCPU(h0)) {
		checkPrefixOnlyBTC(key, i + 0, compressed);
	}
	if (MatchHash((uint32_t*)h1)) {
		std::string addr = secp->GetAddress(compressed, h1);
		if (checkPrivKey(addr, key, i + 1, compressed)) {
			nbFoundKey++;
		}
	} else if (addrPrefixLen > 0 && MatchHashPrefixCPU(h1)) {
		checkPrefixOnlyBTC(key, i + 1, compressed);
	}
	if (MatchHash((uint32_t*)h2)) {
		std::string addr = secp->GetAddress(compressed, h2);
		if (checkPrivKey(addr, key, i + 2, compressed)) {
			nbFoundKey++;
		}
	} else if (addrPrefixLen > 0 && MatchHashPrefixCPU(h2)) {
		checkPrefixOnlyBTC(key, i + 2, compressed);
	}
	if (MatchHash((uint32_t*)h3)) {
		std::string addr = secp->GetAddress(compressed, h3);
		if (checkPrivKey(addr, key, i + 3, compressed)) {
			nbFoundKey++;
		}
	} else if (addrPrefixLen > 0 && MatchHashPrefixCPU(h3)) {
		checkPrefixOnlyBTC(key, i + 3, compressed);
	}

}

// ----------------------------------------------------------------------------

void Rotor::getCPUStartingKey(Int & tRangeStart, Int & tRangeEnd, Int & key, Point & startP)
{
	if (rKey <= 0) {

		uint64_t nextt = 0;
		if (value777 > 1) {
			nextt = value777 / nbit2;
			tRangeStart.Add(nextt);
		}
		key.Set(&tRangeStart);
		Int kon;
		kon.Set(&tRangeStart);
		kon.Add(&rangeDiffcp);
		trk = trk + 1;
		if (display > 0) {

			if (trk == nbit2) {
				printf("  CPU Core (%d) : %s -> %s \n\n", trk, key.GetBase16().c_str(), rangeEnd.GetBase16().c_str());
			}
			else {
				printf("  CPU Core (%d) : %s -> %s \n", trk, key.GetBase16().c_str(), kon.GetBase16().c_str());
			}
		}
		
		Int km(&key);
		km.Add((uint64_t)CPU_GRP_SIZE / 2);
		startP = secp->ComputePublicKey(&km);
	}
	else {
		
		if (rangeDiff2.GetBitLength() > 1) {
	
			key.Rand2(&rangeStart8, &rangeEnd);
			rhex = key;
			Int km(&key);
			km.Add((uint64_t)CPU_GRP_SIZE / 2);
			startP = secp->ComputePublicKey(&km);
		}
		else {

			if (next > 256) {
				printf("\n  ROTOR Random : Are you serious %d bit ??? \n", next);
				exit(1);
			}
			if (zet > 256) {
				printf("\n  ROTOR Random : Are you serious -z %d bit ??? \n", zet);
				exit(1);
			}

			if (next == 0) {
				key.Rand(256);
				rhex = key;
				Int km(&key);
				km.Add((uint64_t)CPU_GRP_SIZE / 2);
				startP = secp->ComputePublicKey(&km);
			}
			else {

				if (zet > 1) {

					if (zet <= next) {
						printf("\n  ROTOR Random : Are you serious -n %d (start) -z %d (end) ??? \n  The start must be less than the end \n", next, zet);
						exit(1);
					}
					int dfs = zet - next;
					srand(time(NULL));
					int next3 = next + rand() % dfs;
					int next2 = next3 + rand() % 2;
					key.Rand(next2);
					rhex = key;
					Int km(&key);
					km.Add((uint64_t)CPU_GRP_SIZE / 2);
					startP = secp->ComputePublicKey(&km);
					
				}
				else {

					key.Rand(next);
					rhex = key;
					Int km(&key);
					km.Add((uint64_t)CPU_GRP_SIZE / 2);
					startP = secp->ComputePublicKey(&km);
				}
			}
		}
	}
}

void Rotor::FindKeyCPU(TH_PARAM * ph)
{
	
	// Global init
	int thId = ph->threadId;
	
	Int tRangeStart = ph->rangeStart;
	Int tRangeEnd = ph->rangeEnd;
	counters[thId] = 0;
	if (rKey < 1) {

		if (thId == 0) {
			
			if (display > 0) {
				
				if (next > 0) {
					printf("  Rotor info   : Save checkpoints every %d minutes. For continue range, run the bat file Rotor-Cuda_Continue.bat \n", next);
				}

			}
		}
	}
	
	if (rKey > 0) {

		if (rKeyCount2 == 0) {
			
			if (thId == 0) {

				if (rangeDiff2.GetBitLength() < 1) {

					if (next == 0) {

						if (display > 0) {
							printf("  Rotor Random : Generate Private keys in Ranges 95%% (252-256) bit + 5%% (248-252) bit \n");
						}
					}
					else {

						if (zet > 1) {
						
							if (display > 0) {
								printf("  ROTOR Random : Private keys random %d <~> %d (bit) \n", next, zet);
							}
						}
						else {

							if (display > 0) {
								printf("  ROTOR Random : Private keys random %d (bit)  \n", next); 
								
							}
						}
					}
				}
                else {

				    if (display > 0) {
						printf("  ROTOR Random : Min %d (bit) %s \n", rangeStart8.GetBitLength(), rangeStart8.GetBase16().c_str());
						printf("  ROTOR Random : Max %d (bit) %s \n\n", rangeEnd.GetBitLength(), rangeEnd.GetBase16().c_str());
				    }
                }
				if (display > 0) {
					printf("  Base Key     : Randomly changes %d Private keys every %llu,000,000,000 on the counter\n\n", nbCPUThread, rKey);
				}
			}
		}
	}
	
	
	// CPU Thread
	IntGroup* grp = new IntGroup(CPU_GRP_SIZE / 2 + 1);

	// Group Init
	Int key;// = new Int();
	Point startP;// = new Point();
	getCPUStartingKey(tRangeStart, tRangeEnd, key, startP);

	Int* dx = new Int[CPU_GRP_SIZE / 2 + 1];
	Point* pts = new Point[CPU_GRP_SIZE];

	Int* dy = new Int();
	Int* dyn = new Int();
	Int* _s = new Int();
	Int* _p = new Int();
	Point* pp = new Point();
	Point* pn = new Point();
	grp->Set(dx);

	ph->hasStarted = true;
	ph->rKeyRequest = false;
	
	while (!endOfSearch) {

		if (ph->rKeyRequest) {
			getCPUStartingKey(tRangeStart, tRangeEnd, key, startP);
			ph->rKeyRequest = false;
		}

		// Fill group
		int i;
		int hLength = (CPU_GRP_SIZE / 2 - 1);

		for (i = 0; i < hLength; i++) {
			dx[i].ModSub(&Gn[i].x, &startP.x);
		}
		dx[i].ModSub(&Gn[i].x, &startP.x);  // For the first point
		dx[i + 1].ModSub(&_2Gn.x, &startP.x); // For the next center point

		// Grouped ModInv
		grp->ModInv();

		// We use the fact that P + i*G and P - i*G has the same deltax, so the same inverse
		// We compute key in the positive and negative way from the center of the group

		// center point
		pts[CPU_GRP_SIZE / 2] = startP;

		for (i = 0; i < hLength && !endOfSearch; i++) {

			*pp = startP;
			*pn = startP;

			// P = startP + i*G
			dy->ModSub(&Gn[i].y, &pp->y);

			_s->ModMulK1(dy, &dx[i]);       // s = (p2.y-p1.y)*inverse(p2.x-p1.x);
			_p->ModSquareK1(_s);            // _p = pow2(s)

			pp->x.ModNeg();
			pp->x.ModAdd(_p);
			pp->x.ModSub(&Gn[i].x);           // rx = pow2(s) - p1.x - p2.x;

			pp->y.ModSub(&Gn[i].x, &pp->x);
			pp->y.ModMulK1(_s);
			pp->y.ModSub(&Gn[i].y);           // ry = - p2.y - s*(ret.x-p2.x);

			// P = startP - i*G  , if (x,y) = i*G then (x,-y) = -i*G
			dyn->Set(&Gn[i].y);
			dyn->ModNeg();
			dyn->ModSub(&pn->y);

			_s->ModMulK1(dyn, &dx[i]);      // s = (p2.y-p1.y)*inverse(p2.x-p1.x);
			_p->ModSquareK1(_s);            // _p = pow2(s)

			pn->x.ModNeg();
			pn->x.ModAdd(_p);
			pn->x.ModSub(&Gn[i].x);          // rx = pow2(s) - p1.x - p2.x;

			pn->y.ModSub(&Gn[i].x, &pn->x);
			pn->y.ModMulK1(_s);
			pn->y.ModAdd(&Gn[i].y);          // ry = - p2.y - s*(ret.x-p2.x);

			pts[CPU_GRP_SIZE / 2 + (i + 1)] = *pp;
			pts[CPU_GRP_SIZE / 2 - (i + 1)] = *pn;

		}

		// First point (startP - (GRP_SZIE/2)*G)
		*pn = startP;
		dyn->Set(&Gn[i].y);
		dyn->ModNeg();
		dyn->ModSub(&pn->y);

		_s->ModMulK1(dyn, &dx[i]);
		_p->ModSquareK1(_s);

		pn->x.ModNeg();
		pn->x.ModAdd(_p);
		pn->x.ModSub(&Gn[i].x);

		pn->y.ModSub(&Gn[i].x, &pn->x);
		pn->y.ModMulK1(_s);
		pn->y.ModAdd(&Gn[i].y);

		pts[0] = *pn;

		// Next start point (startP + GRP_SIZE*G)
		*pp = startP;
		dy->ModSub(&_2Gn.y, &pp->y);

		_s->ModMulK1(dy, &dx[i + 1]);
		_p->ModSquareK1(_s);

		pp->x.ModNeg();
		pp->x.ModAdd(_p);
		pp->x.ModSub(&_2Gn.x);

		pp->y.ModSub(&_2Gn.x, &pp->x);
		pp->y.ModMulK1(_s);
		pp->y.ModSub(&_2Gn.y);
		startP = *pp;

		// Check addresses
		if (useSSE) {
			for (int i = 0; i < CPU_GRP_SIZE && !endOfSearch; i += 4) {
				switch (compMode) {
				case SEARCH_COMPRESSED:
					if (searchMode == (int)SEARCH_MODE_MA) {
						checkMultiAddressesSSE(true, key, i, pts[i], pts[i + 1], pts[i + 2], pts[i + 3]);
					}
					else if (searchMode == (int)SEARCH_MODE_SA) {
						checkSingleAddressesSSE(true, key, i, pts[i], pts[i + 1], pts[i + 2], pts[i + 3]);
					}
					break;
				case SEARCH_UNCOMPRESSED:
					if (searchMode == (int)SEARCH_MODE_MA) {
						checkMultiAddressesSSE(false, key, i, pts[i], pts[i + 1], pts[i + 2], pts[i + 3]);
					}
					else if (searchMode == (int)SEARCH_MODE_SA) {
						checkSingleAddressesSSE(false, key, i, pts[i], pts[i + 1], pts[i + 2], pts[i + 3]);
					}
					break;
				case SEARCH_BOTH:
					if (searchMode == (int)SEARCH_MODE_MA) {
						checkMultiAddressesSSE(true, key, i, pts[i], pts[i + 1], pts[i + 2], pts[i + 3]);
						checkMultiAddressesSSE(false, key, i, pts[i], pts[i + 1], pts[i + 2], pts[i + 3]);
					}
					else if (searchMode == (int)SEARCH_MODE_SA) {
						checkSingleAddressesSSE(true, key, i, pts[i], pts[i + 1], pts[i + 2], pts[i + 3]);
						checkSingleAddressesSSE(false, key, i, pts[i], pts[i + 1], pts[i + 2], pts[i + 3]);
					}
					break;
				}
			}
		}
		else {
			if (coinType == COIN_BTC) {
				for (int i = 0; i < CPU_GRP_SIZE && !endOfSearch; i++) {
					switch (compMode) {
					case SEARCH_COMPRESSED:
						switch (searchMode) {
						case (int)SEARCH_MODE_MA:
							checkMultiAddresses(true, key, i, pts[i]);
							break;
						case (int)SEARCH_MODE_SA:
							checkSingleAddress(true, key, i, pts[i]);
							break;
						case (int)SEARCH_MODE_MX:
							checkMultiXPoints(true, key, i, pts[i]);
							break;
						case (int)SEARCH_MODE_SX:
							checkSingleXPoint(true, key, i, pts[i]);
							break;
						default:
							break;
						}
						break;
					case SEARCH_UNCOMPRESSED:
						switch (searchMode) {
						case (int)SEARCH_MODE_MA:
							checkMultiAddresses(false, key, i, pts[i]);
							break;
						case (int)SEARCH_MODE_SA:
							checkSingleAddress(false, key, i, pts[i]);
							break;
						case (int)SEARCH_MODE_MX:
							checkMultiXPoints(false, key, i, pts[i]);
							break;
						case (int)SEARCH_MODE_SX:
							checkSingleXPoint(false, key, i, pts[i]);
							break;
						default:
							break;
						}
						break;
					case SEARCH_BOTH:
						switch (searchMode) {
						case (int)SEARCH_MODE_MA:
							checkMultiAddresses(true, key, i, pts[i]);
							checkMultiAddresses(false, key, i, pts[i]);
							break;
						case (int)SEARCH_MODE_SA:
							checkSingleAddress(true, key, i, pts[i]);
							checkSingleAddress(false, key, i, pts[i]);
							break;
						case (int)SEARCH_MODE_MX:
							checkMultiXPoints(true, key, i, pts[i]);
							checkMultiXPoints(false, key, i, pts[i]);
							break;
						case (int)SEARCH_MODE_SX:
							checkSingleXPoint(true, key, i, pts[i]);
							checkSingleXPoint(false, key, i, pts[i]);
							break;
						default:
							break;
						}
						break;
					}
				}
			}
			else {
				for (int i = 0; i < CPU_GRP_SIZE && !endOfSearch; i++) {
					switch (searchMode) {
					case (int)SEARCH_MODE_MA:
						checkMultiAddressesETH(key, i, pts[i]);
						break;
					case (int)SEARCH_MODE_SA:
						checkSingleAddressETH(key, i, pts[i]);
						break;
					default:
						break;
					}
				}
			}
		}
		key.Add((uint64_t)CPU_GRP_SIZE);
		counters[thId] += CPU_GRP_SIZE; // Point
	}
	ph->isRunning = false;

	delete grp;
	delete[] dx;
	delete[] pts;

	delete dy;
	delete dyn;
	delete _s;
	delete _p;
	delete pp;
	delete pn;
}

// ----------------------------------------------------------------------------

void Rotor::getGPUStartingKeys(Int & tRangeStart, Int & tRangeEnd, int groupSize, int nbThread, Int * keys, Point * p)
{
	if (rKey > 0) {
		
		if (rangeDiff2.GetBitLength() > 1) {
			
			if (rKeyCount2 == 0) {
				if (display > 0) {
					printf("  Base Key     : Randomly changes %d start Private keys every %llu,000,000,000 on the counter\n", nbThread, rKey);
					printf("  ROTOR Random : Min %d (bit) %s \n", rangeStart.GetBitLength(), rangeStart.GetBase16().c_str());
					printf("  ROTOR Random : Max %d (bit) %s \n\n", rangeEnd.GetBitLength(), rangeEnd.GetBase16().c_str());
				}
			}
			
			for (int i = 0; i < nbThread; i++) {
				
				gpucores = i;
				keys[i].Rand2(&rangeStart8, &rangeEnd);;
				rhex = keys[i];
				Int k(keys + i);
				k.Add((uint64_t)(groupSize / 2));
				p[i] = secp->ComputePublicKey(&k);
			}
		}
		else {
			if (next > 0) {

				if (rKeyCount2 == 0) {

					if (next > 256) {
						printf("\n  ROTOR Random : Are you serious %d bit ??? \n", next);
						exit(1);
					}
					if (zet > 256) {
						printf("\n  ROTOR Random : Are you serious -z %d bit ??? \n", zet);
						exit(1);
					}
					if (zet < 1) {

						if (display > 0) {
							printf("  ROTOR Random : Private keys random %d (bit)  \n", next);
						}
					}
					else {

						if (display > 0) {
							printf("  ROTOR Random : Private keys random %d (bit) <~> %d (bit)\n", next, zet);
						}
					}
					if (display > 0) {
						printf("  Base Key     : Randomly changes %d start Private keys every %llu,000,000,000 on the counter\n\n", nbThread, rKey);
					}
				}

				for (int i = 0; i < nbThread; i++) {
					
					gpucores = i;
					int next2 = 0;

					if (zet < 1) {

						keys[i].Rand(next);
						rhex = keys;
						Int k(keys + i);
						k.Add((uint64_t)(groupSize / 2));
						p[i] = secp->ComputePublicKey(&k);
					}
					else {
						if (zet <= next) {
							printf("\n  ROTOR Random : Are you serious -n %d (start) -z %d (end) ??? \n  The start must be less than the end \n", next, zet);
							exit(1);
						}
						int dfs = zet - next;
						srand(time(NULL));
						int next3 = next + rand() % dfs;
						next2 = next3 + rand() % 2;
						keys[i].Rand(next2);
						rhex = keys;
						Int k(keys + i);
						k.Add((uint64_t)(groupSize / 2));
						p[i] = secp->ComputePublicKey(&k);
						
					}
				}
			}
			else {
				if (rKeyCount2 == 0) {
					if (display > 0) {
						printf("  Rotor Random : Private keys random 95%% (252-256) bit + 5%% (248-252) bit\n");
						printf("  Base Key     : Randomly changes %d start Private keys every %llu,000,000,000 on the counter\n\n", nbThread, rKey);
					}
				}

				for (int i = 0; i < nbThread; i++) {
					
					gpucores = i;
					keys[i].Rand(256);
					rhex = keys;
					Int k(keys + i);
					k.Add((uint64_t)(groupSize / 2));
					p[i] = secp->ComputePublicKey(&k);
				}
			}
		}
	}
	else {
		
		Int tThreads;
		tThreads.SetInt32(nbThread);
		Int tRangeDiff(tRangeEnd);
		Int tRangeStart2(tRangeStart);
		Int tRangeEnd2(tRangeStart);

		tRangeDiff.Set(&tRangeEnd);
		tRangeDiff.Sub(&tRangeStart);
		razn = tRangeDiff;

		tRangeDiff.Div(&tThreads);
		
		int rangeShowThreasold = 3;
		int rangeShowCounter = 0;
		uint64_t nextt = 0;
		if (value777 > 1) {
			nextt = value777 / nbThread;
			tRangeStart2.Add(nextt);
		}
		if (next > 0) { 

			if (display > 0) {
				printf("  Rotor info   : Save checkpoints every %d minutes. For continue range, run the bat file Rotor-Cuda_Continue.bat \n", next);
			}
		}
		gir.Set(&rangeDiff2);
		Int reh;
		uint64_t nextt99;
		nextt99 = value777 * 1;
		reh.Add(nextt99);
		gir.Sub(&reh);

		if (display > 0) {
			if (value777 > 1) {
				printf("\n  Rotor info   : Continuation... Divide the remaining range %s (%d bit) into GPU %d threads \n\n", gir.GetBase16().c_str(), gir.GetBitLength(), nbThread);
			}
			else {
				printf("\n  Rotor info   : Divide the range %s (%d bit) into GPU %d threads \n\n", rangeDiff2.GetBase16().c_str(), gir.GetBitLength(), nbThread);
			}
		}
		
		// Fast parallel arithmetic-progression starting keys calculation (< 8 ms for 24,576 threads)
		for (int i = 0; i < nbThread; i++) {
			keys[i].Set(&tRangeStart2);
			if (display > 0) {
				if (i == 0 || i == 1 || i == 2 || i == 3 || i == nbThread - 2 || i == nbThread - 1) {
					Int dobb(&tRangeStart2);
					dobb.Add(&tRangeDiff);
					dobb.Sub(nextt);
					printf("  Thread %05d : %s -> %s \n", i, tRangeStart2.GetBase16().c_str(), dobb.GetBase16().c_str());
				}
			}
			tRangeStart2.Add(&tRangeDiff);
		}
		gpucores = nbThread - 1;

		bool canStep = !tRangeDiff.IsZero();
		Point stepP;
		if (canStep) {
			stepP = secp->ComputePublicKey(&tRangeDiff);
		}

		unsigned int hwThreads = std::thread::hardware_concurrency();
		int numWorkers = (hwThreads > 0) ? (int)std::min<unsigned int>(hwThreads, 16u) : 4;
		if (nbThread < 512) numWorkers = 1;

		auto workerFn = [&](int tid) {
			int startIdx = (nbThread * tid) / numWorkers;
			int endIdx = (nbThread * (tid + 1)) / numWorkers;
			if (startIdx >= endIdx) return;

			Int k(&keys[startIdx]);
			k.Add((uint64_t)(groupSize / 2));
			Point cur = secp->ComputePublicKey(&k);
			p[startIdx] = cur;

			for (int i = startIdx + 1; i < endIdx; i++) {
				if (canStep && !cur.x.IsEqual(&stepP.x)) {
					cur = secp->AddDirect(cur, stepP);
				} else {
					Int ki(&keys[i]);
					ki.Add((uint64_t)(groupSize / 2));
					cur = secp->ComputePublicKey(&ki);
				}
				p[i] = cur;
			}
		};

		if (numWorkers <= 1) {
			workerFn(0);
		} else {
			std::vector<std::thread> workers;
			workers.reserve(numWorkers);
			for (int t = 0; t < numWorkers; t++) {
				workers.emplace_back(workerFn, t);
			}
			for (auto& th : workers) th.join();
		}
	}
}

void Rotor::FindKeyGPU(TH_PARAM * ph)
{

	bool ok = true;

#ifdef WITHGPU

	// Global init
	int thId = ph->threadId;
	Int tRangeStart = ph->rangeStart;
	Int tRangeEnd = ph->rangeEnd;

	GPUEngine* g;
	switch (searchMode) {
	case (int)SEARCH_MODE_MA:
	case (int)SEARCH_MODE_MX:
		g = new GPUEngine(secp, ph->gridSizeX, ph->gridSizeY, ph->gpuId, maxFound, searchMode, compMode, coinType,
			BLOOM_N, bloom->get_bits(), bloom->get_hashes(), bloom->get_bf(), DATA, TOTAL_COUNT, (rKey != 0));
		break;
	case (int)SEARCH_MODE_SA:
		g = new GPUEngine(secp, ph->gridSizeX, ph->gridSizeY, ph->gpuId, maxFound, searchMode, compMode, coinType,
			hash160Keccak, (rKey != 0));
		if (!addrPrefixRanges.empty()) g->SetPrefixRanges(addrPrefixRanges);
		break;
	case (int)SEARCH_MODE_SX:
		g = new GPUEngine(secp, ph->gridSizeX, ph->gridSizeY, ph->gpuId, maxFound, searchMode, compMode, coinType,
			xpoint, (rKey != 0));
		break;
	default:
		printf("  Invalid search mode format!");
		return;
		break;
	}


	int nbThread = g->GetNbThread();
	uint64_t stepSize = (uint64_t)g->GetStepSize();
	Point* p = new Point[nbThread];
	Int* keys = new Int[nbThread];
	std::vector<ITEM> found;

	printf("  GPU Mode     : %s (Grp=%d, Step=%llu)\n", g->deviceName.c_str(), g->GetGroupSize(), (unsigned long long)stepSize);

	counters[thId] = 0;

	getGPUStartingKeys(tRangeStart, tRangeEnd, g->GetGroupSize(), nbThread, keys, p);
	ok = g->SetKeys(p);

	ph->hasStarted = true;
	ph->rKeyRequest = false;

	uint64_t stepOffset = 0;

	// GPU Thread
	while (ok && !endOfSearch) {

		if (ph->rKeyRequest) {
			getGPUStartingKeys(tRangeStart, tRangeEnd, g->GetGroupSize(), nbThread, keys, p);
			ok = g->SetKeys(p);
			stepOffset = 0;
			ph->rKeyRequest = false;
		}

		// Call kernel
		switch (searchMode) {
		case (int)SEARCH_MODE_MA:
			ok = g->LaunchSEARCH_MODE_MA(found, false);
			for (int i = 0; i < (int)found.size() && !endOfSearch; i++) {
				ITEM it = found[i];
				Int matchKey(&keys[it.thId]);
				matchKey.Add(stepOffset);
				if (coinType == COIN_BTC) {
					std::string addr = secp->GetAddress(it.mode, it.hash);
					if (checkPrivKey(addr, matchKey, it.incr, it.mode)) {
						nbFoundKey++;
					}
				}
				else {
					std::string addr = secp->GetAddressETH(it.hash);
					if (checkPrivKeyETH(addr, matchKey, it.incr)) {
						nbFoundKey++;
					}
				}
			}
			break;
		case (int)SEARCH_MODE_MX:
			ok = g->LaunchSEARCH_MODE_MX(found, false);
			for (int i = 0; i < (int)found.size() && !endOfSearch; i++) {
				ITEM it = found[i];
				Int matchKey(&keys[it.thId]);
				matchKey.Add(stepOffset);
				if (checkPrivKeyX(matchKey, it.incr, it.mode)) {
					nbFoundKey++;
				}
			}
			break;
		case (int)SEARCH_MODE_SA:
			ok = g->LaunchSEARCH_MODE_SA(found, false);
			for (int i = 0; i < (int)found.size() && !endOfSearch; i++) {
				ITEM it = found[i];
				Int matchKey(&keys[it.thId]);
				matchKey.Add(stepOffset);
				if (addrPrefixLen > 0 && !MatchHash((uint32_t*)it.hash)) {
					if (coinType == COIN_BTC) checkPrefixOnlyBTC(matchKey, it.incr, it.mode);
					else checkPrefixOnlyETH(matchKey, it.incr);
					continue;
				}
				if (coinType == COIN_BTC) {
					std::string addr = secp->GetAddress(it.mode, it.hash);
					if (checkPrivKey(addr, matchKey, it.incr, it.mode)) {
						nbFoundKey++;
					}
				}
				else {
					std::string addr = secp->GetAddressETH(it.hash);
					if (checkPrivKeyETH(addr, matchKey, it.incr)) {
						nbFoundKey++;
					}
				}
			}
			break;
		case (int)SEARCH_MODE_SX:
			ok = g->LaunchSEARCH_MODE_SX(found, false);
			for (int i = 0; i < (int)found.size() && !endOfSearch; i++) {
				ITEM it = found[i];
				Int matchKey(&keys[it.thId]);
				matchKey.Add(stepOffset);
				if (checkPrivKeyX(matchKey, it.incr, it.mode)) {
					nbFoundKey++;
				}
			}
			break;
		default:
			break;
		}

		if (ok) {
			stepOffset += stepSize;
			counters[thId] += stepSize * (uint64_t)nbThread;
		}

	}

	delete[] keys;
	delete[] p;
	delete g;

#else
	ph->hasStarted = true;
	printf("  GPU code not compiled, use -DWITHGPU when compiling.\n");
#endif

	ph->isRunning = false;

}

// ----------------------------------------------------------------------------
// Fixed-In-Place Full-Screen Colored Console UI Helpers (Linux + Windows 10/11)
// ----------------------------------------------------------------------------
bool Rotor::InitConsoleUI() {
#ifdef WIN64
	SetConsoleOutputCP(CP_UTF8);
	HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
	if (hOut != INVALID_HANDLE_VALUE) {
		DWORD dwMode = 0;
		if (GetConsoleMode(hOut, &dwMode)) {
			if (SetConsoleMode(hOut, dwMode | ENABLE_VIRTUAL_TERMINAL_PROCESSING)) {
				return true;
			}
		}
	}
	return false;
#else
	return (isatty(STDOUT_FILENO) != 0);
#endif
}

static void getTerminalSize(int& outCols, int& outRows) {
	outCols = 116;
	outRows = 28;
#ifdef WIN64
	HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
	if (hOut != INVALID_HANDLE_VALUE) {
		CONSOLE_SCREEN_BUFFER_INFO csbi;
		if (GetConsoleScreenBufferInfo(hOut, &csbi)) {
			int c = (int)(csbi.srWindow.Right - csbi.srWindow.Left + 1);
			int r = (int)(csbi.srWindow.Bottom - csbi.srWindow.Top + 1);
			if (c >= 40) outCols = c;
			if (r >= 10) outRows = r;
		}
	}
#else
	struct winsize ws;
	memset(&ws, 0, sizeof(ws));
	if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0) {
		if (ws.ws_col >= 40) outCols = (int)ws.ws_col;
		if (ws.ws_row >= 10) outRows = (int)ws.ws_row;
	}
#endif
}

static int dashVisibleWidth(const std::string& s) {
	int w = 0;
	bool inEsc = false;
	for (size_t i = 0; i < s.size(); ++i) {
		unsigned char c = (unsigned char)s[i];
		if (inEsc) {
			if (c == 'm' || c == 'K' || c == 'A' || c == 'H' || c == 'J' || c == 'h' || c == 'l') inEsc = false;
			continue;
		}
		if (c == 0x1B && i + 1 < s.size() && s[i + 1] == '[') {
			inEsc = true;
			++i;
			continue;
		}
		// Count UTF-8 codepoint leading bytes (all symbols used are single-column width)
		if ((c & 0xC0) != 0x80) w++;
	}
	return w;
}

static std::string dashClampAnsi(const std::string& s, int maxVisible, int& outVis) {
	std::string out;
	out.reserve(s.size() + 8);
	int vis = 0;
	bool inEsc = false;
	bool truncated = false;
	for (size_t i = 0; i < s.size(); ++i) {
		unsigned char c = (unsigned char)s[i];
		if (inEsc) {
			out.push_back((char)c);
			if (c == 'm' || c == 'K' || c == 'A' || c == 'H' || c == 'J' || c == 'h' || c == 'l') inEsc = false;
			continue;
		}
		if (c == 0x1B && i + 1 < s.size() && s[i + 1] == '[') {
			inEsc = true;
			out.push_back((char)c);
			out.push_back(s[++i]);
			continue;
		}
		if ((c & 0xC0) != 0x80) {
			if (vis >= maxVisible) {
				truncated = true;
				break;
			}
			vis++;
			out.push_back((char)c);
			while (i + 1 < s.size() && (((unsigned char)s[i + 1]) & 0xC0) == 0x80) {
				out.push_back(s[++i]);
			}
		}
	}
	if (truncated) out += "\033[0m";
	outVis = vis;
	return out;
}

static std::string dashTrunc(const std::string& s, size_t maxLen) {
	if (s.size() <= maxLen) return s;
	if (maxLen <= 3) return s.substr(0, maxLen);
	return s.substr(0, maxLen - 3) + "...";
}

static std::string dashFormatRate(double keysPerSec) {
	char buf[48];
	if (keysPerSec >= 1e9) {
		snprintf(buf, sizeof(buf), "%.3f Gk/s", keysPerSec / 1e9);
	} else if (keysPerSec >= 1e6) {
		snprintf(buf, sizeof(buf), "%.1f Mk/s", keysPerSec / 1e6);
	} else {
		snprintf(buf, sizeof(buf), "%.1f k/s", keysPerSec / 1e3);
	}
	return std::string(buf);
}

static std::string dashFormatDuration(double totalSec) {
	if (totalSec < 0.0) totalSec = 0.0;
	uint64_t sec = (uint64_t)totalSec;
	uint64_t days = sec / 86400ULL;
	uint64_t hrs  = (sec % 86400ULL) / 3600ULL;
	uint64_t mins = (sec % 3600ULL) / 60ULL;
	uint64_t secs = sec % 60ULL;
	char buf[48];
	if (days > 0) {
		snprintf(buf, sizeof(buf), "%llud %02llu:%02llu:%02llu",
			(unsigned long long)days, (unsigned long long)hrs,
			(unsigned long long)mins, (unsigned long long)secs);
	} else {
		snprintf(buf, sizeof(buf), "%02llu:%02llu:%02llu",
			(unsigned long long)hrs, (unsigned long long)mins, (unsigned long long)secs);
	}
	return std::string(buf);
}

static std::string dashShortGpuName(const std::string& devName) {
	// Parse "GPU #0 NVIDIA GeForce RTX 5090 (170x128 cores) Grid(680x256)" -> "RTX 5090"
	std::string s = devName;
	size_t paren = s.find(" (");
	if (paren != std::string::npos) s = s.substr(0, paren);
	const char* prefixes[] = { "NVIDIA GeForce ", "NVIDIA ", "GeForce " };
	size_t hashPos = s.find('#');
	if (hashPos != std::string::npos) {
		size_t sp = s.find(' ', hashPos);
		if (sp != std::string::npos) s = s.substr(sp + 1);
	}
	for (const char* pre : prefixes) {
		size_t p = s.find(pre);
		if (p != std::string::npos) {
			s.erase(p, strlen(pre));
			break;
		}
	}
	return s;
}

static std::string dashBoxLine(const std::string& margin, const std::string& styledInner, int innerWidth) {
	int vis = 0;
	std::string clamped = dashClampAnsi(styledInner, innerWidth, vis);
	int pad = (vis < innerWidth) ? (innerWidth - vis) : 0;
	std::string out;
	out.reserve(margin.size() + clamped.size() + pad + 44);
	out += margin;
	out += "\033[1;96m\xE2\x95\x91\033[0m"; // ║
	out += clamped;
	if (pad > 0) out.append((size_t)pad, ' ');
	out += "\033[1;96m\xE2\x95\x91\033[0m\033[K\n"; // ║ + clear EOL
	return out;
}

static std::string dashRuleLine(const std::string& margin, const char* left, const char* fill, const char* right, int innerWidth) {
	std::string out;
	out.reserve(margin.size() + innerWidth * 3 + 36);
	out += margin;
	out += "\033[1;96m";
	out += left;
	for (int i = 0; i < innerWidth; ++i) out += fill;
	out += right;
	out += "\033[0m\033[K\n";
	return out;
}

static std::string dashFooterLine(const std::string& margin, const std::string& hint, int innerWidth) {
	int hintVis = (int)hint.size();
	if (hintVis + 4 > innerWidth) {
		return dashRuleLine(margin, "\xE2\x95\x9A", "\xE2\x95\x90", "\xE2\x95\x9D", innerWidth);
	}
	int rem = innerWidth - hintVis;
	int leftEq = rem / 2;
	int rightEq = rem - leftEq;
	std::string out;
	out.reserve(margin.size() + innerWidth * 3 + 64);
	out += margin;
	out += "\033[1;96m\xE2\x95\x9A"; // ╚
	for (int i = 0; i < leftEq; ++i) out += "\xE2\x95\x90";
	out += "\033[0m\033[90m" + hint + "\033[1;96m";
	for (int i = 0; i < rightEq; ++i) out += "\xE2\x95\x90";
	out += "\xE2\x95\x9D\033[0m\033[K\n"; // ╝
	return out;
}

// ----------------------------------------------------------------------------
// Cryptographically seeded 256-bit uniform random Int inside [lo, hi]
// ----------------------------------------------------------------------------
static Int randIntInRange(std::mt19937_64& rng, const Int& lo, const Int& hi)
{
	Int span(const_cast<Int*>(&hi));
	span.Sub(const_cast<Int*>(&lo));
	if (span.IsZero() || span.IsNegative()) return lo;
	int bits = span.GetBitLength();
	Int r;
	for (int attempt = 0; attempt < 32; ++attempt) {
		r.SetInt32(0);
		int fullWords = bits / 64;
		int remBits = bits % 64;
		for (int w = 0; w < fullWords && w < 4; ++w) r.bits64[w] = rng();
		if (remBits > 0 && fullWords < 4) {
			uint64_t mask = (1ULL << remBits) - 1ULL;
			r.bits64[fullWords] = rng() & mask;
		}
		if (r.IsLowerOrEqual(&span)) break;
	}
	if (r.IsGreater(&span)) {
		Int spanPlusOne(&span);
		spanPlusOne.AddOne();
		r.Mod(&spanPlusOne);
	}
	r.Add(const_cast<Int*>(&lo));
	return r;
}

// ----------------------------------------------------------------------------
// 64x Faster Montgomery-Batched EC Progression Initializer (uses IntGroup)
// Computes outP[idx] = (keys[idx] + groupSize/2) * G for multiple independent
// arithmetic-progression chains using ONE CPU ModInv per step across all lanes!
// ----------------------------------------------------------------------------
static void batchInitClusterChains(
	Secp256K1* secp,
	Point* outP,
	const Int* keys,
	const std::vector<std::pair<int, int>>& chains,
	int groupSize,
	bool canStep,
	Point stepP)
{
	const int numChains = (int)chains.size();
	if (numChains == 0) return;

	if (!canStep) {
		for (int c = 0; c < numChains; ++c) {
			for (int k = 0; k < chains[c].second; ++k) {
				int idx = chains[c].first + k;
				Int ki(const_cast<Int*>(&keys[idx]));
				ki.Add((uint64_t)(groupSize / 2));
				outP[idx] = secp->ComputePublicKey(&ki);
			}
		}
		return;
	}

	std::vector<Point> cur(numChains);
	int maxLen = 0;
	for (int c = 0; c < numChains; ++c) {
		int startIdx = chains[c].first;
		int len = chains[c].second;
		if (len <= 0) continue;
		if (len > maxLen) maxLen = len;
		Int k(const_cast<Int*>(&keys[startIdx]));
		k.Add((uint64_t)(groupSize / 2));
		cur[c] = secp->ComputePublicKey(&k);
		outP[startIdx] = cur[c];
	}
	if (maxLen <= 1) return;

	std::vector<Int> dx(numChains);
	std::vector<int> active(numChains);
	std::vector<uint8_t> degenerate(numChains);
	IntGroup grp(numChains);
	grp.Set(dx.data());

	Int _s, _p, dy;
	Point r;
	r.z.SetInt32(1);

	for (int step = 1; step < maxLen; ++step) {
		int nAct = 0;
		for (int c = 0; c < numChains; ++c) {
			if (step < chains[c].second) {
				active[nAct] = c;
				if (cur[c].x.IsEqual(&stepP.x)) {
					degenerate[nAct] = 1;
					dx[nAct].SetInt32(1);
				} else {
					degenerate[nAct] = 0;
					dx[nAct].ModSub(&stepP.x, &cur[c].x);
				}
				nAct++;
			}
		}
		if (nAct == 0) break;
		for (int j = nAct; j < numChains; ++j) {
			dx[j].SetInt32(1);
		}
		grp.ModInv();

		for (int j = 0; j < nAct; ++j) {
			int c = active[j];
			int idx = chains[c].first + step;
			if (degenerate[j]) {
				Int ki(const_cast<Int*>(&keys[idx]));
				ki.Add((uint64_t)(groupSize / 2));
				cur[c] = secp->ComputePublicKey(&ki);
			} else {
				dy.ModSub(&stepP.y, &cur[c].y);
				_s.ModMulK1(&dy, &dx[j]);
				_p.ModSquareK1(&_s);
				r.x.ModSub(&_p, &cur[c].x);
				r.x.ModSub(&stepP.x);
				r.y.ModSub(&stepP.x, &r.x);
				r.y.ModMulK1(&_s);
				r.y.ModSub(&stepP.y);
				cur[c] = r;
			}
			outP[idx] = cur[c];
		}
	}
}

// ----------------------------------------------------------------------------
// Persistent GPU Auto-Mode: allocates GPUEngine ONCE, balances multiple GPUs
// via Guided Dynamic Work-Stealing, and renders a fixed-in-place colored UI
// ----------------------------------------------------------------------------
bool Rotor::RunPersistentGPUAuto(
	const std::vector<int>& gpuId,
	const std::vector<int>& gridSize,
	bool& should_exit,
	const AutoModeUIInfo& uiInfo,
	std::function<bool(std::string& startHex, std::string& endHex, std::string& prefixLabel, int& prefixCount, uint64_t& skippedWeak, double& globalProgressPct, bool& isResumed)> getNextBatch,
	std::function<void(bool foundKey, double batchKeys, double batchSeconds)> onBatchDone)
{
#ifndef WITHGPU
	printf("  GPU code not compiled, use -DWITHGPU when compiling.\n");
	return false;
#else
	int nbGPU = (int)gpuId.size();
	if (nbGPU <= 0) return false;

	nbFoundKey = 0;
	bool useAnsiDash = (uiInfo.display > 0) && Rotor::InitConsoleUI();

	struct PersistentCtx {
		GPUEngine* g = nullptr;
		Point* p = nullptr;
		Int* keys = nullptr;
		int nbThread = 0;
		uint64_t stepSize = 0;
		int gpuId = 0;
	};

	std::vector<PersistentCtx> ctxs(nbGPU);
	uint64_t totalThreads = 0;
	for (int gi = 0; gi < nbGPU; gi++) {
		int gx = gridSize[2 * gi];
		int gy = gridSize[2 * gi + 1];
		GPUEngine* g = nullptr;
		switch (searchMode) {
		case (int)SEARCH_MODE_MA:
		case (int)SEARCH_MODE_MX:
			g = new GPUEngine(secp, gx, gy, gpuId[gi], maxFound, searchMode, compMode, coinType,
				BLOOM_N, bloom->get_bits(), bloom->get_hashes(), bloom->get_bf(), DATA, TOTAL_COUNT, true);
			break;
		case (int)SEARCH_MODE_SA:
			g = new GPUEngine(secp, gx, gy, gpuId[gi], maxFound, searchMode, compMode, coinType,
				hash160Keccak, true);
			if (!addrPrefixRanges.empty()) g->SetPrefixRanges(addrPrefixRanges);
			break;
		case (int)SEARCH_MODE_SX:
			g = new GPUEngine(secp, gx, gy, gpuId[gi], maxFound, searchMode, compMode, coinType,
				xpoint, true);
			break;
		default:
			gAutoDashboardActive = false;
			printf("  Invalid search mode!\n");
			return false;
		}
		ctxs[gi].g = g;
		ctxs[gi].nbThread = g->GetNbThread();
		ctxs[gi].stepSize = (uint64_t)g->GetStepSize();
		ctxs[gi].p = new Point[ctxs[gi].nbThread];
		ctxs[gi].keys = new Int[ctxs[gi].nbThread];
		ctxs[gi].gpuId = gpuId[gi];
		totalThreads += (uint64_t)ctxs[gi].nbThread;
		if (!useAnsiDash) {
			printf("  [PERSISTENT GPU] %s (Grp=%d, Step=%llu)\n",
				g->deviceName.c_str(), g->GetGroupSize(), (unsigned long long)ctxs[gi].stepSize);
		}
	}
	if (totalThreads == 0) totalThreads = 1;

	// Build full (wide) and concise (compact 80-col) GPU hardware summaries for the unified console UI
	std::string gpuSummaryWide;
	std::string gpuSummaryCompact;
	if (nbGPU == 1) {
		std::string fullDev = ctxs[0].g->deviceName;
		size_t ngPos = fullDev.find("NVIDIA GeForce ");
		if (ngPos != std::string::npos) fullDev.erase(ngPos, 15);
		char wbuf[256];
		snprintf(wbuf, sizeof(wbuf), "%s  |  Grp=%d Step=%llu  |  Persistent",
			fullDev.c_str(), ctxs[0].g->GetGroupSize(), (unsigned long long)ctxs[0].stepSize);
		gpuSummaryWide = wbuf;

		std::string nm = dashShortGpuName(ctxs[0].g->deviceName);
		size_t gp = ctxs[0].g->deviceName.find("Grid(");
		std::string gridStr = (gp != std::string::npos) ? (" " + ctxs[0].g->deviceName.substr(gp)) : "";
		gpuSummaryCompact = "1x " + nm + gridStr + " | Persistent";
	} else {
		// Group duplicate GPU models cleanly (e.g. "RTX 5090 + RTX 5080 + 2x RTX 2060 + 2x GTX 1660 Ti")
		std::vector<std::pair<std::string, int>> grouped;
		for (int gi = 0; gi < nbGPU; ++gi) {
			std::string sn = dashShortGpuName(ctxs[gi].g->deviceName);
			bool merged = false;
			for (auto& kv : grouped) {
				if (kv.first == sn) { kv.second++; merged = true; break; }
			}
			if (!merged) grouped.push_back({sn, 1});
		}
		std::string names;
		for (size_t k = 0; k < grouped.size(); ++k) {
			if (k > 0) names += " + ";
			if (grouped[k].second > 1) {
				char cb[16];
				snprintf(cb, sizeof(cb), "%dx ", grouped[k].second);
				names += cb;
			}
			names += grouped[k].first;
		}
		char wbuf[256];
		snprintf(wbuf, sizeof(wbuf), "%dx GPUs: %s  |  Threads: %s  |  Dynamic",
			nbGPU, names.c_str(), formatThousands(totalThreads).c_str());
		gpuSummaryWide = wbuf;

		if (names.size() > 28) {
			char nbuf[64];
			snprintf(nbuf, sizeof(nbuf), "%dx CUDA GPUs | Balance: Dynamic", nbGPU);
			gpuSummaryCompact = nbuf;
		} else {
			char nbuf[96];
			snprintf(nbuf, sizeof(nbuf), "%dx %s | Dynamic", nbGPU, names.c_str());
			gpuSummaryCompact = nbuf;
		}
	}

	const char* filterDesc = (uiInfo.filterLevel <= 0) ? "Level 0 (Off)" :
	                         (uiInfo.filterLevel == 1) ? "Level 1 (Standard)" :
	                                                     "Level 2 (Strict)";

#ifdef WIN64
	// Named Win32 Event allows supervisor.py on Windows to trigger non-destructive thermal cooldown (0% lost progress)
	char coolEvtName[128];
	snprintf(coolEvtName, sizeof(coolEvtName), "Local\\RotorCudaPRO_Cooldown_%lu", (unsigned long)GetCurrentProcessId());
	HANDLE hCoolEvt = CreateEventA(NULL, FALSE, FALSE, coolEvtName);
#endif

	uint64_t totalSessionKeys = 0;
	std::atomic<uint64_t> batchesCompleted{0};
	uint64_t sessionRateTicks = 0;
	double sessionStart = Timer::get_tick();
	bool sessionTimerPrimed = false;
	bool anyFound = false;

	// Live per-GPU throughput estimator (seeded by CUDA core count so RTX 5090 vs GTX 1660 Ti splits accurately from chunk #1!)
	std::unique_ptr<std::atomic<double>[]> gpuLiveRate(new std::atomic<double>[nbGPU]);
	for (int gi = 0; gi < nbGPU; ++gi) {
		double est = std::max<double>(1e6, (double)ctxs[gi].g->GetCudaCores() * 5e5);
		gpuLiveRate[gi].store(est, std::memory_order_relaxed);
	}

	// Unified full-screen fixed console dashboard state (zero scrolling, zero stray text above box!)
	bool dashDrawn = false;
	bool dashFrozen = false;
	std::string lastBatchSummary = uiInfo.directRange
		? ("Scanning exact range   ->   Output: " + uiInfo.outputFile)
		: "Waiting for first batch to complete...";
	std::string lastPrefixSummary = "Waiting for prefix match...   (Output: " + uiInfo.prefixOutFile + ")";

	std::mutex uiMtx;
	if (useAnsiDash) {
		printf("\033[2J\033[H\033[?25l"); // Clear screen cleanly once + cursor home + hide cursor
		fflush(stdout);
		gAutoDashboardActive = true;
	}

	auto renderDashboardLocked = [&](const std::string& statusBadge,
	                                 const std::string& statusColor,
	                                 const std::string& startHex,
	                                 const std::string& endHex,
	                                 int prefixCount,
	                                 uint64_t skippedWeak,
	                                 double globalPct,
	                                 double liveRate,
	                                 double batchPct,
	                                 uint64_t curBatchKeys,
	                                 double totalBatchKeysD,
	                                 double nowTick,
	                                 int foundOverride = -1,
	                                 bool batchKeysInTotal = false) {
		if (!useAnsiDash || dashFrozen) return;

		int termCols = 116, termRows = 28;
		getTerminalSize(termCols, termRows);
		int boxW = std::max(78, std::min(120, (termCols >= 84) ? (termCols - 4) : (termCols - 2)));
		int innerW = boxW - 2;
		std::string margin = (termCols >= boxW + 4) ? "  " : "";
		int valW = std::max(40, innerW - 20);
		bool wide = (innerW >= 92);

		int dispFound = (foundOverride >= 0) ? foundOverride : nbFoundKey;

		std::string frame;
		frame.reserve(4096);
		frame += "\033[H";
		if (termRows >= 23) {
			frame += "\033[K\n";
		}

		// Top border
		frame += dashRuleLine(margin, "\xE2\x95\x94", "\xE2\x95\x90", "\xE2\x95\x97", innerW); // ╔═╗

		// Spacious 3-line bold Title Banner
		frame += dashBoxLine(margin, "", innerW);
		{
			std::string left;
			if (wide) {
				const char* modeTitle = uiInfo.pureRandom
					? "PERSISTENT GPU RANDOM ENGINE"
					: (uiInfo.directRange ? "PERSISTENT GPU DIRECT SCAN ENGINE" : "PERSISTENT GPU AUTO-MODE ENGINE");
				left = std::string("   \033[1;96m\xE2\x97\x86\033[0m  \033[1;97mROTORCUDA-PRO v2.0.8\033[0m   \033[90m|\033[0m   \033[1;96m")
					+ modeTitle + "\033[0m";
			} else {
				const char* modeTitle = uiInfo.pureRandom
					? "PERSISTENT RANDOM MODE"
					: (uiInfo.directRange ? "DIRECT GPU RANGE SCAN" : "PERSISTENT AUTO-MODE");
				left = std::string("  \033[1;96m\xE2\x97\x86\033[0m \033[1;97mROTORCUDA-PRO v2.0.8\033[0m  \033[90m|\033[0m  \033[1;96m")
					+ modeTitle + "\033[0m";
			}
			std::string right = "\033[90m[\033[0m " + statusColor + statusBadge + "\033[0m \033[90m]\033[0m  ";
			int gap = innerW - dashVisibleWidth(left) - dashVisibleWidth(right);
			if (gap < 1) gap = 1;
			frame += dashBoxLine(margin, left + std::string((size_t)gap, ' ') + right, innerW);
		}
		frame += dashBoxLine(margin, "", innerW);

		// Divider
		frame += dashRuleLine(margin, "\xE2\x95\xA0", "\xE2\x95\x90", "\xE2\x95\xA3", innerW); // ╠═╣

		// Row: Target (+ active Address Prefix details if --prefix N enabled)
		{
			std::string tgtDisp = uiInfo.targetLabel;
			if (!uiInfo.addrPrefixStr.empty()) {
				char ptag[128];
				if (wide) {
					snprintf(ptag, sizeof(ptag), "   [Prefix: %s | %d chars | %d range%s -> %s]",
						uiInfo.addrPrefixStr.c_str(), uiInfo.addrPrefixChars,
						uiInfo.addrPrefixRangesCount, (uiInfo.addrPrefixRangesCount == 1) ? "" : "s",
						uiInfo.prefixOutFile.c_str());
				} else {
					snprintf(ptag, sizeof(ptag), " [Pfx:%s->%s]",
						uiInfo.addrPrefixStr.c_str(), uiInfo.prefixOutFile.c_str());
				}
				std::string tagStr(ptag);
				size_t maxT = ((int)tagStr.size() + 24 <= valW) ? (size_t)(valW - (int)tagStr.size()) : (size_t)std::max(18, valW / 2);
				std::string tShown = dashTrunc(tgtDisp, maxT);
				size_t remTag = (valW > (int)tShown.size()) ? (size_t)(valW - (int)tShown.size()) : 0;
				std::string row = "  \033[1;96m\xE2\x97\x8E\033[0m \033[1;37mTarget      :\033[0m \033[1;93m"
					+ tShown + "\033[0m\033[96m" + dashTrunc(tagStr, remTag) + "\033[0m";
				frame += dashBoxLine(margin, row, innerW);
			} else {
				std::string row = "  \033[1;96m\xE2\x97\x8E\033[0m \033[1;37mTarget      :\033[0m \033[1;93m"
					+ dashTrunc(tgtDisp, (size_t)valW) + "\033[0m";
				frame += dashBoxLine(margin, row, innerW);
			}
		}

		// Row: Hardware (Full GPU Specs merged inside the frame)
		{
			const std::string& hw = wide ? gpuSummaryWide : gpuSummaryCompact;
			std::string row = "  \033[1;96m\xE2\x89\xA1\033[0m \033[1;37mHardware    :\033[0m \033[97m"
				+ dashTrunc(hw, (size_t)valW) + "\033[0m";
			frame += dashBoxLine(margin, row, innerW);
		}

		// Row: Keyspace (Global Range + Bit Length + Mode Details)
		{
			char kbuf[256];
			if (uiInfo.pureRandom) {
				if (wide) {
					snprintf(kbuf, sizeof(kbuf), "%s -> %s (%d-bit)  |  Jump: %lluB keys/GPU",
						uiInfo.globalRangeStartHex.c_str(), uiInfo.globalRangeEndHex.c_str(),
						uiInfo.globalBits, (unsigned long long)uiInfo.rKeyBillion);
				} else {
					snprintf(kbuf, sizeof(kbuf), "%s..%s (%db) | Jump: %lluB",
						dashTrunc(uiInfo.globalRangeStartHex, 14).c_str(),
						dashTrunc(uiInfo.globalRangeEndHex, 14).c_str(),
						uiInfo.globalBits, (unsigned long long)uiInfo.rKeyBillion);
				}
			} else if (uiInfo.directRange) {
				if (wide) {
					if (uiInfo.spanBits <= 62 && uiInfo.spanKeysD >= 1.0 && uiInfo.spanKeysD < 9e18) {
						snprintf(kbuf, sizeof(kbuf), "%s -> %s  |  Span: %d-bit (%s keys)",
							uiInfo.globalRangeStartHex.c_str(), uiInfo.globalRangeEndHex.c_str(),
							uiInfo.spanBits, formatThousands((uint64_t)uiInfo.spanKeysD).c_str());
					} else {
						snprintf(kbuf, sizeof(kbuf), "%s -> %s  |  Span: %d-bit (~2^%d keys)",
							uiInfo.globalRangeStartHex.c_str(), uiInfo.globalRangeEndHex.c_str(),
							uiInfo.spanBits, uiInfo.spanBits);
					}
				} else {
					snprintf(kbuf, sizeof(kbuf), "%s..%s (Span: %d-bit)",
						dashTrunc(uiInfo.globalRangeStartHex, 16).c_str(),
						dashTrunc(uiInfo.globalRangeEndHex, 16).c_str(),
						uiInfo.spanBits);
				}
			} else {
				if (wide) {
					snprintf(kbuf, sizeof(kbuf), "%s -> %s (%d-bit)  |  %d+%d hex (2^%d/pfx)  |  Batch: %d",
						uiInfo.globalRangeStartHex.c_str(), uiInfo.globalRangeEndHex.c_str(),
						uiInfo.globalBits, uiInfo.prefixLen, uiInfo.suffixLen,
						uiInfo.suffixLen * 4, uiInfo.batchSize);
				} else {
					snprintf(kbuf, sizeof(kbuf), "%s -> %s (%db | %d+%d)",
						uiInfo.globalRangeStartHex.c_str(), uiInfo.globalRangeEndHex.c_str(),
						uiInfo.globalBits, uiInfo.prefixLen, uiInfo.suffixLen);
				}
			}
			std::string row = "  \033[1;96m\xE2\x97\x86\033[0m \033[1;37mKeyspace    :\033[0m \033[36m"
				+ dashTrunc(std::string(kbuf), (size_t)valW) + "\033[0m";
			frame += dashBoxLine(margin, row, innerW);
		}

		// Row: SmartFilter / RandomMode / Scan Mode
		{
			char fbuf[256];
			if (uiInfo.pureRandom) {
				if (!uiInfo.addrPrefixStr.empty()) {
					snprintf(fbuf, sizeof(fbuf), "Zero-Barrier Async CSPRNG (128 anchors/GPU)  |  Output: %s  |  Prefix: %s",
						uiInfo.outputFile.c_str(), uiInfo.prefixOutFile.c_str());
				} else {
					snprintf(fbuf, sizeof(fbuf), "Zero-Barrier Async CSPRNG (128 anchors/GPU)  |  Output: %s",
						uiInfo.outputFile.c_str());
				}
				std::string row = "  \033[1;96m\xE2\x9C\xA6\033[0m \033[1;37mRandomMode  :\033[0m \033[36m"
					+ dashTrunc(std::string(fbuf), (size_t)valW) + "\033[0m";
				frame += dashBoxLine(margin, row, innerW);
			} else if (uiInfo.directRange) {
				if (!uiInfo.addrPrefixStr.empty()) {
					snprintf(fbuf, sizeof(fbuf), "Direct Exact-Range Scan  |  %s  |  Output: %s  |  Prefix: %s",
						uiInfo.modeSummary.c_str(), uiInfo.outputFile.c_str(), uiInfo.prefixOutFile.c_str());
				} else {
					snprintf(fbuf, sizeof(fbuf), "Direct Exact-Range Scan  |  %s  |  Output: %s",
						uiInfo.modeSummary.c_str(), uiInfo.outputFile.c_str());
				}
				std::string row = "  \033[1;96m\xE2\x9C\xA6\033[0m \033[1;37mScan Mode   :\033[0m \033[36m"
					+ dashTrunc(std::string(fbuf), (size_t)valW) + "\033[0m";
				frame += dashBoxLine(margin, row, innerW);
			} else {
				if (wide && !uiInfo.effRangeStartHex.empty()) {
					snprintf(fbuf, sizeof(fbuf), "%s  |  Edge: %.2f%%  |  Eff: %s..%s (%db, Ham[%d..%d])  |  Skip: %llu",
						filterDesc, uiInfo.edgeSkipPct,
						uiInfo.effRangeStartHex.c_str(), uiInfo.effRangeEndHex.c_str(),
						uiInfo.varyingBits, uiInfo.minPop, uiInfo.maxPop,
						(unsigned long long)skippedWeak);
				} else {
					snprintf(fbuf, sizeof(fbuf), "%s | Edge: %.2f%% | Ham[%d..%d] | Skip: %llu",
						filterDesc, uiInfo.edgeSkipPct, uiInfo.minPop, uiInfo.maxPop,
						(unsigned long long)skippedWeak);
				}
				std::string row = "  \033[1;96m\xE2\x9C\xA6\033[0m \033[1;37mSmartFilter :\033[0m \033[36m"
					+ dashTrunc(std::string(fbuf), (size_t)valW) + "\033[0m";
				frame += dashBoxLine(margin, row, innerW);
			}
		}

		// Row: History DB (Smart Auto Mode only)
		double liveGlobalPct = globalPct;
		if (!uiInfo.pureRandom && !uiInfo.directRange) {
			uint64_t hIntervals = 0, hGaps = 0;
			if (uiInfo.getHistoryStats) uiInfo.getHistoryStats(hIntervals, hGaps, liveGlobalPct);
			char hbuf[256];
			if (wide) {
				snprintf(hbuf, sizeof(hbuf), "%s (%s merged | %s active gaps)  |  Resume: %s",
					uiInfo.historyFile.c_str(), formatThousands(hIntervals).c_str(),
					formatThousands(hGaps).c_str(), uiInfo.resumeFile.c_str());
			} else {
				snprintf(hbuf, sizeof(hbuf), "%s (%s merged | %s gaps)",
					uiInfo.historyFile.c_str(), formatThousands(hIntervals).c_str(),
					formatThousands(hGaps).c_str());
			}
			std::string row = "  \033[1;96m\xE2\x96\xA0\033[0m \033[1;37mHistory DB  :\033[0m \033[37m"
				+ dashTrunc(std::string(hbuf), (size_t)valW) + "\033[0m";
			frame += dashBoxLine(margin, row, innerW);
		}

		// Divider
		frame += dashRuleLine(margin, "\xE2\x95\xA0", "\xE2\x95\x90", "\xE2\x95\xA3", innerW); // ╠═╣

		// Row: Current Scanning Range
		{
			char pbuf[48];
			if (uiInfo.pureRandom) {
				snprintf(pbuf, sizeof(pbuf), "(Round #%llu)", (unsigned long long)(batchesCompleted.load(std::memory_order_relaxed) + 1));
			} else if (uiInfo.directRange) {
				snprintf(pbuf, sizeof(pbuf), "(Exact Range)");
			} else {
				snprintf(pbuf, sizeof(pbuf), "(%d prefix%s)", prefixCount, (prefixCount > 1) ? "es" : "");
			}
			std::string rng = startHex + " -> " + endHex;
			size_t maxR = (valW > (int)strlen(pbuf) + 4) ? (size_t)(valW - (int)strlen(pbuf) - 3) : 34;
			std::string row = "  \033[1;93m\xE2\x96\xB8\033[0m \033[1;37mScanning    :\033[0m \033[1;93m"
				+ dashTrunc(rng, maxR) + "\033[0m   \033[90m" + std::string(pbuf) + "\033[0m";
			frame += dashBoxLine(margin, row, innerW);
		}

		// Row: Wide Adaptive Progress Bar + Bold % + ETA
		{
			int barW = std::max(24, std::min(62, valW - 24));
			double clamped = std::max(0.0, std::min(100.0, batchPct));
			int filled = (int)std::round((clamped / 100.0) * (double)barW);
			if (filled > barW) filled = barW;
			std::string bar = "\033[90m[\033[0m\033[1;92m";
			for (int i = 0; i < filled; ++i) bar += "\xE2\x96\x88"; // █
			bar += "\033[0m\033[90m";
			for (int i = filled; i < barW; ++i) bar += "\xE2\x96\x91"; // ░
			bar += "]\033[0m";

			std::string etaStr = "--:--";
			if (liveRate > 1e5 && totalBatchKeysD > 0.0) {
				double doneInCycle = uiInfo.pureRandom ? std::fmod((double)curBatchKeys, totalBatchKeysD) : (double)curBatchKeys;
				double remKeys = std::max(0.0, totalBatchKeysD - doneInCycle);
				double etaSec = remKeys / liveRate;
				if (etaSec < 3600.0) {
					char eb[24];
					snprintf(eb, sizeof(eb), "%02d:%02d", (int)etaSec / 60, (int)etaSec % 60);
					etaStr = eb;
				} else {
					etaStr = dashFormatDuration(etaSec);
				}
			}
			char pbuf[64];
			snprintf(pbuf, sizeof(pbuf), "  %5.1f%%   ", clamped);
			std::string row = "  \033[1;92m\xE2\x96\xB8\033[0m \033[1;37mProgress    :\033[0m " + bar
				+ "\033[1;97m" + std::string(pbuf) + "\033[0m\033[1;36mETA " + etaStr + "\033[0m";
			frame += dashBoxLine(margin, row, innerW);
		}

		// Row: Total Speed ONLY (Bold EMA Smoothed) + Session Avg + Batch/Cycle/Scanned Keys
		uint64_t cumSessionKeys = batchKeysInTotal ? totalSessionKeys : (totalSessionKeys + curBatchKeys);
		uint64_t dispKeys = (uiInfo.pureRandom && totalBatchKeysD > 0.0)
			? (uint64_t)std::fmod((double)curBatchKeys, totalBatchKeysD)
			: curBatchKeys;
		const char* keysLabelWide = uiInfo.pureRandom
			? "Cycle Keys: "
			: (uiInfo.directRange ? "Scanned Keys: " : "Batch Keys: ");
		{
			double elapsed = std::max(0.001, nowTick - sessionStart);
			double avgRate = (sessionTimerPrimed && cumSessionKeys > 0) ? ((double)cumSessionKeys / elapsed) : liveRate;
			if (avgRate <= 0.0) avgRate = liveRate;
			std::string row;
			if (wide) {
				row = "  \033[1;92m\xE2\x96\xB2\033[0m \033[1;37mTotal Speed :\033[0m \033[1;92m"
					+ dashFormatRate(liveRate) + "\033[0m   \033[90m(\033[36mSession Avg: " + dashFormatRate(avgRate)
					+ "\033[90m)   |\033[0m   \033[37m" + keysLabelWide + "\033[1;97m" + formatThousands(dispKeys) + "\033[0m";
			} else {
				row = "  \033[1;92m\xE2\x96\xB2\033[0m \033[1;37mTotal Speed :\033[0m \033[1;92m"
					+ dashFormatRate(liveRate) + "\033[0m \033[90m(\033[36mAvg " + dashFormatRate(avgRate)
					+ "\033[90m) |\033[0m \033[37mKeys: \033[97m" + formatThousands(dispKeys) + "\033[0m";
			}
			frame += dashBoxLine(margin, row, innerW);
		}

		// Divider
		frame += dashRuleLine(margin, "\xE2\x95\xA0", "\xE2\x95\x90", "\xE2\x95\xA3", innerW); // ╠═╣

		// Row: Global Coverage / Range Coverage / Random Rounds + Batches + Prefixes + Found
		{
			uint64_t pfxHits = nbPrefixFound.load(std::memory_order_relaxed);
			char bbuf[64];
			snprintf(bbuf, sizeof(bbuf), "%llu", (unsigned long long)batchesCompleted.load(std::memory_order_relaxed));
			char fbuf[32];
			snprintf(fbuf, sizeof(fbuf), "%d", dispFound);
			std::string fCol = (dispFound > 0) ? "\033[1;92m" : "\033[1;97m";
			std::string sep = wide ? "   \033[90m|\033[0m   " : "  \033[90m|\033[0m  ";
			std::string pfxPart;
			if (!uiInfo.addrPrefixStr.empty()) {
				char pfb[48];
				snprintf(pfb, sizeof(pfb), "%llu", (unsigned long long)pfxHits);
				std::string pCol = (pfxHits > 0) ? "\033[1;93m" : "\033[1;97m";
				pfxPart = sep + (wide ? "\033[37mPrefixes: " : "\033[37mPfx: ") + pCol + std::string(pfb) + "\033[0m";
			}
			if (uiInfo.pureRandom) {
				std::string row = "  \033[1;95m\xE2\x97\x86\033[0m \033[1;37mRounds      :\033[0m \033[1;95m"
					+ std::string(bbuf) + " jumps\033[0m" + pfxPart
					+ sep + "\033[37mFound: " + fCol + std::string(fbuf) + "\033[0m";
				frame += dashBoxLine(margin, row, innerW);
			} else if (uiInfo.directRange) {
				double cov = std::max(0.0, std::min(100.0, batchPct));
				char gbuf[128];
				if (wide) {
					snprintf(gbuf, sizeof(gbuf), "%.6f%% of range", cov);
				} else {
					snprintf(gbuf, sizeof(gbuf), "%.4f%%", cov);
				}
				std::string row = "  \033[1;95m\xE2\x97\x86\033[0m \033[1;37mCoverage    :\033[0m \033[1;95m"
					+ std::string(gbuf) + "\033[0m" + pfxPart
					+ sep + "\033[37mFound: " + fCol + std::string(fbuf) + "\033[0m";
				frame += dashBoxLine(margin, row, innerW);
			} else {
				char gbuf[128];
				if (wide || uiInfo.addrPrefixStr.empty()) {
					snprintf(gbuf, sizeof(gbuf), "%.6f%% covered", liveGlobalPct);
				} else {
					snprintf(gbuf, sizeof(gbuf), "%.6f%%", liveGlobalPct);
				}
				std::string row = "  \033[1;95m\xE2\x97\x86\033[0m \033[1;37mGlobal      :\033[0m \033[1;95m"
					+ std::string(gbuf) + "\033[0m" + sep + "\033[37mBatches: \033[1;97m"
					+ std::string(bbuf) + "\033[0m" + pfxPart
					+ sep + "\033[37mFound: " + fCol + std::string(fbuf) + "\033[0m";
				frame += dashBoxLine(margin, row, innerW);
			}
		}

		// Row: Session Uptime + Cumulative Keys + Start Time (merged cleanly in wide mode)
		{
			double elapsed = sessionTimerPrimed ? std::max(0.0, nowTick - sessionStart) : 0.0;
			std::string sep = wide ? "   \033[90m|\033[0m   " : "  \033[90m|\033[0m  ";
			std::string row = "  \033[1;36m\xE2\x97\xB7\033[0m \033[1;37mSession     :\033[0m \033[1;96m"
				+ dashFormatDuration(elapsed) + "\033[0m" + sep + "\033[37mTotal Keys: \033[1;97m"
				+ formatThousands(cumSessionKeys) + "\033[0m";
			if (wide && !uiInfo.startTimeStr.empty()) {
				row += sep + "\033[37mStarted: \033[90m" + uiInfo.startTimeStr + "\033[0m";
			}
			frame += dashBoxLine(margin, row, innerW);
		}

		// Row: Last Batch / Status (PERMANENT — NEVER overwritten by Prefix hits!)
		{
			const char* statusLbl = uiInfo.directRange ? "Status      :" : "Last Batch  :";
			std::string row = std::string("  \033[1;32m\xE2\x9C\x93\033[0m \033[1;37m") + statusLbl + "\033[0m \033[1;32m"
				+ dashTrunc(lastBatchSummary, (size_t)valW) + "\033[0m";
			frame += dashBoxLine(margin, row, innerW);
		}

		// Row: Last Prefix (PERMANENT when --prefix N is enabled — shown alongside Last Batch / Status!)
		if (!uiInfo.addrPrefixStr.empty()) {
			uint64_t pfxHits = nbPrefixFound.load(std::memory_order_relaxed);
			const char* pColor = (pfxHits > 0) ? "\033[1;93m" : "\033[90m";
			std::string row = "  \033[1;93m\xE2\x98\x85\033[0m \033[1;37mLast Prefix :\033[0m " + std::string(pColor)
				+ dashTrunc(lastPrefixSummary, (size_t)valW) + "\033[0m";
			frame += dashBoxLine(margin, row, innerW);
		}

		// Bottom border with embedded centered control hint + clear to bottom of screen
		const char* footerHint = (uiInfo.pureRandom || uiInfo.directRange)
			? " [ Ctrl+C: Safe Stop ] "
			: " [ Ctrl+C: Safe Stop & Save ] ";
		frame += dashFooterLine(margin, footerHint, innerW);
		frame += "\033[J";

		fwrite(frame.data(), 1, frame.size(), stdout);
		fflush(stdout);
		dashDrawn = true;
	};

	double emaRate = 0.0;
	std::string curStartHex, curEndHex;
	int curPrefixCount = 1;
	uint64_t curSkippedWeak = 0;
	double curGlobalPct = 0.0;
	uint64_t lastBatchDoneKeys = 0;

	while (!should_exit && !anyFound) {
		std::string startHex, endHex, prefixLabel;
		int prefixCount = 1;
		uint64_t skippedWeak = 0;
		double globalPct = 0.0;
		bool isResumed = false;
		if (!getNextBatch(startHex, endHex, prefixLabel, prefixCount, skippedWeak, globalPct, isResumed)) {
			break;
		}
		curStartHex = startHex;
		curEndHex = endHex;
		curPrefixCount = prefixCount;
		curSkippedWeak = skippedWeak;
		curGlobalPct = globalPct;
		if (isResumed && batchesCompleted.load(std::memory_order_relaxed) == 0) {
			lastBatchSummary = "Resumed interrupted batch " + prefixLabel;
		}

		Int bStart, bEnd, bSpan, batchEndExcl;
		bStart.SetBase16(startHex.c_str());
		bEnd.SetBase16(endHex.c_str());
		bSpan.Set(&bEnd);
		bSpan.Sub(&bStart);
		bSpan.AddOne();
		batchEndExcl.Set(&bEnd);
		batchEndExcl.AddOne();

		double totalBatchKeysD = uiInfo.pureRandom
			? ((double)uiInfo.rKeyBillion * 1e9 * (double)nbGPU)
			: bSpan.ToDouble();

		// Live Throughput-Weighted Guided Dynamic Work-Stealing Queue across ALL GPUs:
		// Weights every chunk by real-time measured GPU speed (not thread count!) so mixed GPUs
		// like RTX 5090 + RTX 5080 + RTX 2060 + GTX 1660 Ti finish together with <1% tail!
		std::mutex workMtx;
		Int nextCursor(&bStart);

		auto claimNextChunk = [&](int gi, Int& outStart, Int& outEnd) -> bool {
			std::lock_guard<std::mutex> lk(workMtx);
			if (nextCursor.IsGreaterOrEqual(&batchEndExcl)) return false;

			if (nbGPU == 1) {
				outStart.Set(&nextCursor);
				outEnd.Set(&batchEndExcl);
				nextCursor.Set(&batchEndExcl);
				return true;
			}

			Int rem(&batchEndExcl);
			rem.Sub(&nextCursor);

			double myRate = std::max<double>(1e6, gpuLiveRate[gi].load(std::memory_order_relaxed));
			double sumRate = 0.0;
			for (int k = 0; k < nbGPU; ++k) {
				sumRate += std::max<double>(1e6, gpuLiveRate[k].load(std::memory_order_relaxed));
			}
			double share = std::max<double>(0.005, std::min<double>(1.0, myRate / std::max<double>(1e6, sumRate)));
			uint64_t scaledShare = std::max<uint64_t>(50ULL, (uint64_t)std::llround(share * 10000.0));

			// Guided dynamic chunk: take 40% of remaining work weighted by live throughput share
			Int denom;
			denom.SetInt64(25000ULL);
			Int unit(&rem);
			unit.Div(&denom);
			Int chunk(&unit);
			chunk.Mult(scaledShare);

			// Per-GPU minimum chunk floor proportional to GPU throughput (slow GPUs never hold a large tail!)
			Int floorDenom;
			floorDenom.SetInt64(640000ULL);
			Int floorChunk(&bSpan);
			floorChunk.Div(&floorDenom);
			floorChunk.Mult(scaledShare);
			uint64_t minStepsKeys = (uint64_t)ctxs[gi].nbThread * ctxs[gi].stepSize * 2ULL;
			Int minStepsInt;
			minStepsInt.SetInt64(minStepsKeys);
			if (floorChunk.IsLower(&minStepsInt)) {
				floorChunk.Set(&minStepsInt);
			}
			if (chunk.IsLower(&floorChunk)) {
				chunk.Set(&floorChunk);
			}

			// Absorb tiny leftover slivers (< half floor) to prevent micro-chunks
			Int halfFloor(&floorChunk);
			halfFloor.ShiftR(1);
			Int chunkPlusHalf(&chunk);
			chunkPlusHalf.Add(&halfFloor);
			if (rem.IsLowerOrEqual(&chunkPlusHalf)) {
				chunk.Set(&rem);
			}
			if (chunk.IsGreater(&rem)) chunk.Set(&rem);
			if (chunk.IsZero()) chunk.SetInt32(1);

			outStart.Set(&nextCursor);
			nextCursor.Add(&chunk);
			outEnd.Set(&nextCursor);
			return true;
		};

		if (useAnsiDash) {
			std::lock_guard<std::mutex> lk(uiMtx);
			renderDashboardLocked("\xE2\x97\x8F SCANNING", "\033[1;92m",
				startHex, endHex, prefixCount, skippedWeak, globalPct,
				emaRate, 0.0, 0, totalBatchKeysD, Timer::get_tick());
		} else if (uiInfo.display > 0) {
			if (uiInfo.pureRandom) {
				printf("\n[+] Continuous Random Mode | Jump: %lluB keys/GPU | Range %s:%s\n",
					(unsigned long long)uiInfo.rKeyBillion, startHex.c_str(), endHex.c_str());
			} else if (uiInfo.directRange) {
				printf("\n[+] Direct Exact-Range Scan | Range %s:%s\n", startHex.c_str(), endHex.c_str());
			} else {
				printf("\n[+] Global: %.6f%% | Batch: %d prefix | SkippedWeak: %llu | Scanning %s:%s\n",
					globalPct, prefixCount, (unsigned long long)skippedWeak, startHex.c_str(), endHex.c_str());
			}
			fflush(stdout);
		}

		std::atomic<uint64_t> batchKeysDone{0};
		std::atomic<bool> batchFound{false};
		std::atomic<bool> batchError{false};
		std::atomic<bool> timerPrimed{false};
		std::atomic<uint64_t> thermalEpoch{0};
		double batchStartTime = Timer::get_tick();
		double lastPrint = batchStartTime;
		uint64_t lastPrintedKeys = 0;

		unsigned int hwThreads = std::thread::hardware_concurrency();
		int workersPerGpu = (hwThreads > 0) ? (int)std::max<unsigned int>(2u, std::min<unsigned int>(hwThreads, 16u) / (unsigned int)std::max(1, std::min(nbGPU, 4))) : 2;

		auto runOneGpu = [&](int gi) {
			PersistentCtx& c = ctxs[gi];
			// Bind this worker OS thread to its assigned CUDA device (required for multi-GPU streams/kernels!)
			c.g->BindDevice();

			std::vector<ITEM> found;
			uint64_t seenThermalEpoch = thermalEpoch.load(std::memory_order_relaxed);
			Int subStart, subEnd;

			// Seed thread-local CSPRNG once per GPU worker (independent high-entropy stream per GPU)
			std::random_device rd;
			std::seed_seq ss{rd(), rd(), rd(), rd(), (unsigned int)(gi * 2654435761u), (unsigned int)time(nullptr)};
			std::mt19937_64 rng(ss);

			while (!should_exit && !batchFound.load(std::memory_order_relaxed) && !batchError.load(std::memory_order_relaxed))
			{
				uint64_t perThreadTarget = 0;
				int groupSize = c.g->GetGroupSize();
				double jumpStartTick = Timer::get_tick();

				if (uiInfo.pureRandom) {
					// Zero-Barrier Independent Async Random Jump per GPU:
					// Each GPU scans its own rKeyBillion keys continuously without EVER waiting for slower GPUs!
					uint64_t perGpuJumpKeys = uiInfo.rKeyBillion * 1000000000ULL;
					perThreadTarget = std::max<uint64_t>(c.stepSize, (perGpuJumpKeys + (uint64_t)c.nbThread - 1ULL) / (uint64_t)c.nbThread);

					// 128 independent OS-CSPRNG anchors per GPU + 64x faster IntGroup batched EC point init (<5 ms!)
					int numAnchors = std::min(c.nbThread, 128);
					int clusterSize = (c.nbThread + numAnchors - 1) / numAnchors;

					// Safe stride between consecutive threads in a cluster so every thread stays inside [bStart, bEnd]
					Int strideInt;
					strideInt.SetInt64(perThreadTarget);
					Int clusterSpan(&strideInt);
					clusterSpan.Mult((uint64_t)clusterSize);
					Int maxAnchor(&bEnd);
					if (bSpan.IsGreater(&clusterSpan)) {
						maxAnchor.Sub(&clusterSpan);
					} else {
						Int csInt;
						csInt.SetInt32(clusterSize);
						strideInt.Set(&bSpan);
						strideInt.Div(&csInt);
						if (strideInt.IsZero()) strideInt.SetInt32(1);
						clusterSpan.Set(&strideInt);
						clusterSpan.Mult((uint64_t)clusterSize);
						maxAnchor.Set(&bEnd);
						if (bSpan.IsGreater(&clusterSpan)) maxAnchor.Sub(&clusterSpan);
						else maxAnchor.Set(&bStart);
					}

					for (int a = 0; a < numAnchors; ++a) {
						int baseIdx = a * clusterSize;
						int endIdx = std::min(c.nbThread, baseIdx + clusterSize);
						Int curK = randIntInRange(rng, bStart, maxAnchor);
						for (int i = baseIdx; i < endIdx; ++i) {
							c.keys[i].Set(&curK);
							curK.Add(&strideInt);
						}
					}

					bool canStep = !strideInt.IsZero();
					Point stepP;
					if (canStep) stepP = secp->ComputePublicKey(&strideInt);

					int numWorkers = (c.nbThread < 512) ? 1 : workersPerGpu;
					auto initRandWorker = [&](int tid) {
						int aStart = (numAnchors * tid) / numWorkers;
						int aEnd = (numAnchors * (tid + 1)) / numWorkers;
						std::vector<std::pair<int, int>> chains;
						chains.reserve((size_t)std::max(1, aEnd - aStart));
						for (int a = aStart; a < aEnd; ++a) {
							int sIdx = a * clusterSize;
							int eIdx = std::min(c.nbThread, sIdx + clusterSize);
							if (sIdx < eIdx) chains.push_back({sIdx, eIdx - sIdx});
						}
						batchInitClusterChains(secp, c.p, c.keys, chains, groupSize, canStep, stepP);
					};
					if (numWorkers <= 1) {
						initRandWorker(0);
					} else {
						std::vector<std::thread> workers;
						workers.reserve(numWorkers);
						for (int t = 0; t < numWorkers; t++) workers.emplace_back(initRandWorker, t);
						for (auto& th : workers) th.join();
					}
				} else {
					if (!claimNextChunk(gi, subStart, subEnd)) break;

					Int subSpan(&subEnd);
					subSpan.Sub(&subStart);

					Int thInt;
					thInt.SetInt32(c.nbThread);
					Int perThread(&subSpan);
					if (c.nbThread > 1) {
						Int ceilAdd;
						ceilAdd.SetInt32(c.nbThread - 1);
						perThread.Add(&ceilAdd);
					}
					perThread.Div(&thInt);
					if (perThread.IsZero()) perThread.SetInt32(1);

					perThreadTarget = perThread.bits64[0];
					if (perThread.bits64[1] != 0 || perThread.bits64[2] != 0 || perThread.bits64[3] != 0) {
						perThreadTarget = UINT64_MAX;
					}

					Int tRangeStart2(&subStart);
					for (int i = 0; i < c.nbThread; i++) {
						c.keys[i].Set(&tRangeStart2);
						tRangeStart2.Add(&perThread);
					}

					bool canStep = !perThread.IsZero();
					Point stepP;
					if (canStep) {
						stepP = secp->ComputePublicKey(&perThread);
					}

					// Split each worker's threads into 32 parallel chains and batch with IntGroup (32x fewer ModInvs!)
					int numWorkers = (c.nbThread < 512) ? 1 : workersPerGpu;
					auto initWorker = [&](int tid) {
						int startIdx = (c.nbThread * tid) / numWorkers;
						int endIdx = (c.nbThread * (tid + 1)) / numWorkers;
						int len = endIdx - startIdx;
						if (len <= 0) return;
						int nChains = std::min(len, 32);
						std::vector<std::pair<int, int>> chains;
						chains.reserve((size_t)nChains);
						for (int ch = 0; ch < nChains; ++ch) {
							int cStart = startIdx + (len * ch) / nChains;
							int cEnd = startIdx + (len * (ch + 1)) / nChains;
							if (cStart < cEnd) chains.push_back({cStart, cEnd - cStart});
						}
						batchInitClusterChains(secp, c.p, c.keys, chains, groupSize, canStep, stepP);
					};
					if (numWorkers <= 1) {
						initWorker(0);
					} else {
						std::vector<std::thread> workers;
						workers.reserve(numWorkers);
						for (int t = 0; t < numWorkers; t++) workers.emplace_back(initWorker, t);
						for (auto& th : workers) th.join();
					}
				}

				uint64_t numLaunches = (perThreadTarget == UINT64_MAX)
					? 0ULL
					: ((perThreadTarget + c.stepSize - 1ULL) / c.stepSize);
				if (!c.g->ResetKeys(c.p, numLaunches)) {
					batchError.store(true);
					return;
				}

				// Prime live speed timer AFTER CPU EC init + ResetKeys completes (eliminates startup speed dip!)
				if (!timerPrimed.exchange(true, std::memory_order_acq_rel)) {
					std::lock_guard<std::mutex> lk(uiMtx);
					double tNow = Timer::get_tick();
					lastPrint = tNow;
					lastPrintedKeys = batchKeysDone.load(std::memory_order_relaxed);
					if (!sessionTimerPrimed) {
						sessionStart = tNow;
						sessionTimerPrimed = true;
					}
				}

				uint64_t stepOffset = 0;
				double gpuSampleStart = Timer::get_tick();
				uint64_t gpuSampleKeys = 0;

				while (!should_exit && !batchFound.load(std::memory_order_relaxed) && !batchError.load(std::memory_order_relaxed)) {
					bool ok = false;
					switch (searchMode) {
					case (int)SEARCH_MODE_MA: ok = c.g->LaunchSEARCH_MODE_MA(found, false); break;
					case (int)SEARCH_MODE_MX: ok = c.g->LaunchSEARCH_MODE_MX(found, false); break;
					case (int)SEARCH_MODE_SA: ok = c.g->LaunchSEARCH_MODE_SA(found, false); break;
					case (int)SEARCH_MODE_SX: ok = c.g->LaunchSEARCH_MODE_SX(found, false); break;
					default: ok = false; break;
					}
					if (!ok) {
						batchError.store(true);
						break;
					}

					if (!found.empty()) {
						for (size_t i = 0; i < found.size(); i++) {
							ITEM& it = found[i];
							Int matchKey(&c.keys[it.thId]);
							matchKey.Add(stepOffset);

							// If --prefix N is active on single-address mode, distinguish Prefix-Only hits from Exact Target hits!
							if (searchMode == (int)SEARCH_MODE_SA && addrPrefixLen > 0 && !MatchHash((uint32_t*)it.hash)) {
								std::string hitAddr;
								bool pfxMatched = (coinType == COIN_BTC)
									? checkPrefixOnlyBTC(matchKey, it.incr, it.mode, &hitAddr)
									: checkPrefixOnlyETH(matchKey, it.incr, &hitAddr);
								if (pfxMatched) {
									std::lock_guard<std::mutex> lk(uiMtx);
									char pmb[160];
									snprintf(pmb, sizeof(pmb), "#%llu   %s   ->   %s",
										(unsigned long long)nbPrefixFound.load(std::memory_order_relaxed),
										hitAddr.c_str(), prefixOutFile.c_str());
									lastPrefixSummary = pmb;
								}
								continue; // Keep hunting full target address without stopping or overwriting Last Batch!
							}

							// Verify candidate match (output() buffers lastFoundBlock cleanly while dashboard is active)
							bool verified = false;
							if (searchMode == (int)SEARCH_MODE_SA || searchMode == (int)SEARCH_MODE_MA) {
								if (coinType == COIN_BTC) {
									std::string addr = secp->GetAddress(it.mode, it.hash);
									verified = checkPrivKey(addr, matchKey, it.incr, it.mode);
								} else {
									std::string addr = secp->GetAddressETH(it.hash);
									verified = checkPrivKeyETH(addr, matchKey, it.incr);
								}
							} else {
								verified = checkPrivKeyX(matchKey, it.incr, it.mode);
							}
							if (verified) {
								std::lock_guard<std::mutex> lk(uiMtx);
								nbFoundKey++;
								bool stopAll = (targetCounter <= 1) || ((uint64_t)nbFoundKey >= targetCounter);
								if (stopAll) {
									lastBatchSummary = "Target key found -> " + uiInfo.outputFile;
									if (useAnsiDash && !dashFrozen) {
										double tHit = Timer::get_tick();
										uint64_t snapKeys = batchKeysDone.load(std::memory_order_relaxed) + c.stepSize * (uint64_t)c.nbThread;
										double dtHit = std::max(0.001, tHit - sessionStart);
										double hitRate = (emaRate > 0.0) ? emaRate : ((double)(totalSessionKeys + snapKeys) / dtHit);
										double pct = uiInfo.pureRandom
											? ((totalBatchKeysD > 0.0) ? (std::fmod((double)snapKeys, totalBatchKeysD) * 100.0 / totalBatchKeysD) : 0.0)
											: ((totalBatchKeysD > 0.0) ? std::min(100.0, (double)snapKeys * 100.0 / totalBatchKeysD) : 0.0);
										renderDashboardLocked("\xE2\x98\x85 KEY FOUND!", "\033[1;92m",
											startHex, endHex, prefixCount, skippedWeak, globalPct,
											hitRate, pct, snapKeys, totalBatchKeysD, tHit, nbFoundKey);
										printf("\033[?25h\n");
										if (!lastFoundBlock.empty()) {
											fwrite(lastFoundBlock.data(), 1, lastFoundBlock.size(), stdout);
										}
										fflush(stdout);
										dashFrozen = true;
										gAutoDashboardActive = false;
									}
									batchFound.store(true);
									break;
								} else {
									char hbuf[192];
									snprintf(hbuf, sizeof(hbuf), "Hit #%d: %s   ->   %s",
										nbFoundKey, lastFoundAddr.c_str(), uiInfo.outputFile.c_str());
									lastBatchSummary = hbuf;
								}
							}
						}
					}

					stepOffset += c.stepSize;
					uint64_t iterKeys = c.stepSize * (uint64_t)c.nbThread;
					uint64_t curBatchKeys = batchKeysDone.fetch_add(iterKeys, std::memory_order_relaxed) + iterKeys;
					gpuSampleKeys += iterKeys;

					// Update this GPU's live throughput estimate every ~0.4s for proportional work-stealing
					double now = Timer::get_tick();
					double gpuDt = now - gpuSampleStart;
					if (gpuDt >= 0.4) {
						double meas = (double)gpuSampleKeys / gpuDt;
						double prev = gpuLiveRate[gi].load(std::memory_order_relaxed);
						gpuLiveRate[gi].store(0.5 * meas + 0.5 * prev, std::memory_order_relaxed);
						gpuSampleStart = now;
						gpuSampleKeys = 0;
					}

					{
						std::unique_lock<std::mutex> lk(uiMtx, std::try_to_lock);
						if (lk.owns_lock() && timerPrimed.load(std::memory_order_acquire) && (now - lastPrint >= 1.0)) {
							double dt = now - lastPrint;
							double instRate = (double)(curBatchKeys - lastPrintedKeys) / dt;
							sessionRateTicks++;
							if (emaRate <= 0.0 || sessionRateTicks <= 2) {
								emaRate = instRate;
							} else {
								emaRate = 0.35 * instRate + 0.65 * emaRate;
							}

							double pct = uiInfo.pureRandom
								? ((totalBatchKeysD > 0.0) ? (std::fmod((double)curBatchKeys, totalBatchKeysD) * 100.0 / totalBatchKeysD) : 0.0)
								: ((totalBatchKeysD > 0.0) ? std::min(100.0, (double)curBatchKeys * 100.0 / totalBatchKeysD) : 0.0);
							if (useAnsiDash) {
								renderDashboardLocked("\xE2\x97\x8F SCANNING", "\033[1;92m",
									startHex, endHex, prefixCount, skippedWeak, globalPct,
									emaRate, pct, curBatchKeys, totalBatchKeysD, now);
							} else {
								double elapsed = now - sessionStart;
								printf("\r  [GPU: %.3f Gk/s] [Batch: %5.1f%%] [BatchKeys: %s] [Session: %.0fs]   ",
									emaRate / 1e9, pct, formatThousands(curBatchKeys).c_str(), elapsed);
								fflush(stdout);
							}
							lastPrint = now;
							lastPrintedKeys = curBatchKeys;
						}
					}

					if (stepOffset >= perThreadTarget) {
						if (uiInfo.pureRandom) {
							uint64_t rDone = batchesCompleted.fetch_add(1, std::memory_order_relaxed) + 1;
							double jSec = Timer::get_tick() - jumpStartTick;
							uint64_t jKeys = stepOffset * (uint64_t)c.nbThread;
							std::lock_guard<std::mutex> lk(uiMtx);
							char lbuf[160];
							snprintf(lbuf, sizeof(lbuf), "Round #%llu   |   %.2fB keys   |   %.2fs",
								(unsigned long long)rDone, (double)jKeys / 1e9, jSec);
							lastBatchSummary = lbuf;
						}
						break;
					}

					// Non-destructive thermal pause (SIGUSR1 on Linux / Win32 Event on Windows): cools ALL GPUs cleanly without losing progress!
#ifdef WIN64
					if (gi == 0 && hCoolEvt && WaitForSingleObject(hCoolEvt, 0) == WAIT_OBJECT_0) {
						gThermalPauseRequested = 1;
					}
#endif
					if (gThermalPauseRequested && !should_exit) {
						std::lock_guard<std::mutex> lk(uiMtx);
						if (gThermalPauseRequested) {
							gThermalPauseRequested = 0;
							thermalEpoch.fetch_add(1, std::memory_order_release);
							if (!useAnsiDash) {
								double pct = (totalBatchKeysD > 0.0) ? std::min(100.0, (double)curBatchKeys * 100.0 / totalBatchKeysD) : 0.0;
								printf("\n  [THERMAL] GPU cooling pause 25s (preserving progress at %.1f%%)...\n", pct);
								fflush(stdout);
							}
						}
					}
					uint64_t curThermalEp = thermalEpoch.load(std::memory_order_acquire);
					if (curThermalEp > seenThermalEpoch && !should_exit) {
						seenThermalEpoch = curThermalEp;
						c.g->Sync();
						for (int sec = 25; sec > 0 && !should_exit; --sec) {
							if (gi == 0 && useAnsiDash) {
								std::lock_guard<std::mutex> lk(uiMtx);
								char cb[32];
								snprintf(cb, sizeof(cb), "\xE2\x97\x8F COOLING %02ds", sec);
								uint64_t snapKeys = batchKeysDone.load(std::memory_order_relaxed);
								double pct = uiInfo.pureRandom
									? ((totalBatchKeysD > 0.0) ? (std::fmod((double)snapKeys, totalBatchKeysD) * 100.0 / totalBatchKeysD) : 0.0)
									: ((totalBatchKeysD > 0.0) ? std::min(100.0, (double)snapKeys * 100.0 / totalBatchKeysD) : 0.0);
								renderDashboardLocked(std::string(cb), "\033[1;93m",
									startHex, endHex, prefixCount, skippedWeak, globalPct,
									emaRate, pct, snapKeys, totalBatchKeysD, Timer::get_tick());
							}
							Timer::SleepMillis(1000);
						}
						std::lock_guard<std::mutex> lk(uiMtx);
						lastPrint = Timer::get_tick();
						lastPrintedKeys = batchKeysDone.load(std::memory_order_relaxed);
						gpuSampleStart = lastPrint;
						gpuSampleKeys = 0;
					}
				}
			}
		};

		if (nbGPU == 1) {
			runOneGpu(0);
		} else {
			std::vector<std::thread> gThreads;
			for (int gi = 0; gi < nbGPU; gi++) gThreads.emplace_back(runOneGpu, gi);
			for (auto& t : gThreads) t.join();
		}

		double batchSec = Timer::get_tick() - batchStartTime;
		uint64_t doneKeys = batchKeysDone.load();
		lastBatchDoneKeys = doneKeys;
		totalSessionKeys += doneKeys;
		double batchAvgRate = (batchSec > 0.001) ? ((double)doneKeys / batchSec) : 0.0;
		if (emaRate <= 0.0 && batchAvgRate > 0.0) {
			emaRate = batchAvgRate;
		}

		if (batchError.load()) {
			if (useAnsiDash && !dashFrozen) {
				std::lock_guard<std::mutex> lk(uiMtx);
				renderDashboardLocked("\xE2\x9C\x97 GPU ERROR", "\033[1;91m",
					startHex, endHex, prefixCount, skippedWeak, globalPct,
					emaRate, 0.0, doneKeys, totalBatchKeysD, Timer::get_tick(), -1, true);
				printf("\033[?25h\n");
				fflush(stdout);
				dashFrozen = true;
				gAutoDashboardActive = false;
			}
			printf("[!] GPU error encountered - aborting without marking range complete.\n");
			break;
		}
		if (batchFound.load()) {
			anyFound = true;
			onBatchDone(true, (double)doneKeys, batchSec);
			break;
		}
		if (should_exit || uiInfo.pureRandom) {
			// Interrupted mid-batch (or continuous random session ended): do NOT mark range scanned!
			if (useAnsiDash && !dashFrozen) {
				std::lock_guard<std::mutex> lk(uiMtx);
				double pct = uiInfo.pureRandom
					? ((totalBatchKeysD > 0.0) ? (std::fmod((double)doneKeys, totalBatchKeysD) * 100.0 / totalBatchKeysD) : 0.0)
					: ((totalBatchKeysD > 0.0) ? std::min(100.0, (double)doneKeys * 100.0 / totalBatchKeysD) : 0.0);
				renderDashboardLocked("\xE2\x97\x8F STOPPED", "\033[1;91m",
					startHex, endHex, prefixCount, skippedWeak, globalPct,
					emaRate, pct, doneKeys, totalBatchKeysD, Timer::get_tick(), -1, true);
				printf("\033[?25h\n");
				fflush(stdout);
				dashFrozen = true;
				gAutoDashboardActive = false;
			}
			break;
		}

		uint64_t bDone = batchesCompleted.fetch_add(1, std::memory_order_relaxed) + 1;
		{
			char lbuf[160];
			if (uiInfo.directRange) {
				snprintf(lbuf, sizeof(lbuf), "Completed full range in %.2fs   |   Avg: %s",
					batchSec, dashFormatRate(batchAvgRate).c_str());
			} else {
				snprintf(lbuf, sizeof(lbuf), "%s   |   %.2fs   |   %s",
					prefixLabel.c_str(), batchSec, dashFormatRate(batchAvgRate).c_str());
			}
			lastBatchSummary = lbuf;
		}
		if (!useAnsiDash && uiInfo.display > 0) {
			printf("\r  [DONE] Batch: %.2fs | Avg: %s | Keys: %s                      \n",
				batchSec, dashFormatRate(batchAvgRate).c_str(), formatThousands(doneKeys).c_str());
			fflush(stdout);
		}

		onBatchDone(false, (double)doneKeys, batchSec);
		(void)bDone;
	}

	// Always restore cursor cleanly when leaving persistent auto-mode
	if (useAnsiDash && !dashFrozen) {
		std::lock_guard<std::mutex> lk(uiMtx);
		if (dashDrawn) {
			renderDashboardLocked(anyFound ? "\xE2\x98\x85 KEY FOUND!" : "\xE2\x9C\x93 COMPLETE",
				"\033[1;92m", curStartHex, curEndHex, curPrefixCount, curSkippedWeak, curGlobalPct,
				emaRate, 100.0, lastBatchDoneKeys, (double)std::max<uint64_t>(1ULL, lastBatchDoneKeys), Timer::get_tick(), -1, true);
		}
		printf("\033[?25h\n");
		fflush(stdout);
		gAutoDashboardActive = false;
	}

	for (int gi = 0; gi < nbGPU; gi++) {
		delete[] ctxs[gi].keys;
		delete[] ctxs[gi].p;
		delete ctxs[gi].g;
	}
#ifdef WIN64
	if (hCoolEvt) CloseHandle(hCoolEvt);
#endif
	return anyFound;
#endif
}

// ----------------------------------------------------------------------------
// Persistent CPU Engine with Full-Screen Colored Dashboard (Auto / Random / Direct)
// ----------------------------------------------------------------------------
bool Rotor::RunPersistentCPUAuto(
	int numThreads,
	bool& should_exit,
	const AutoModeUIInfo& uiInfo,
	std::function<bool(std::string& startHex, std::string& endHex, std::string& prefixLabel, int& prefixCount, uint64_t& skippedWeak, double& globalProgressPct, bool& isResumed)> getNextBatch,
	std::function<void(bool foundKey, double batchKeys, double batchSeconds)> onBatchDone)
{
	if (numThreads <= 0) numThreads = 1;
	this->nbCPUThread = numThreads;
	this->nbGPUThread = 0;
	this->nbFoundKey = 0;
	this->endOfSearch = false;

	bool useAnsiDash = (uiInfo.display > 0) && Rotor::InitConsoleUI();

	char hwWideBuf[192];
	snprintf(hwWideBuf, sizeof(hwWideBuf), "CPU Multi-Thread Engine  |  %d Threads  |  Grp=%d  |  SSE: %s",
		numThreads, CPU_GRP_SIZE, useSSE ? "Enabled" : "Off");
	std::string cpuSummaryWide = hwWideBuf;

	char hwCompBuf[128];
	snprintf(hwCompBuf, sizeof(hwCompBuf), "CPU Engine (%d threads | SSE: %s)",
		numThreads, useSSE ? "ON" : "OFF");
	std::string cpuSummaryCompact = hwCompBuf;

	const char* filterDesc = (uiInfo.filterLevel <= 0) ? "Level 0 (Off)" :
	                         (uiInfo.filterLevel == 1) ? "Level 1 (Standard)" :
	                                                     "Level 2 (Strict)";

	uint64_t totalSessionKeys = 0;
	std::atomic<uint64_t> batchesCompleted{0};
	uint64_t sessionRateTicks = 0;
	double sessionStart = Timer::get_tick();
	bool sessionTimerPrimed = false;
	bool anyFound = false;

	bool dashDrawn = false;
	bool dashFrozen = false;
	std::string lastBatchSummary = uiInfo.directRange
		? ("Scanning exact range on CPU   ->   Output: " + uiInfo.outputFile)
		: "Waiting for first batch to complete...";
	std::string lastPrefixSummary = "Waiting for prefix match...   (Output: " + uiInfo.prefixOutFile + ")";

	std::mutex uiMtx;
	if (useAnsiDash) {
		printf("\033[2J\033[H\033[?25l");
		fflush(stdout);
		gAutoDashboardActive = true;
	}

	auto renderCpuDashLocked = [&](const std::string& statusBadge,
	                               const std::string& statusColor,
	                               const std::string& startHex,
	                               const std::string& endHex,
	                               int prefixCount,
	                               uint64_t skippedWeak,
	                               double globalPct,
	                               double liveRate,
	                               double batchPct,
	                               uint64_t curBatchKeys,
	                               double totalBatchKeysD,
	                               double nowTick,
	                               int foundOverride = -1,
	                               bool batchKeysInTotal = false) {
		if (!useAnsiDash || dashFrozen) return;

		uint64_t pfxHits = nbPrefixFound.load(std::memory_order_relaxed);
		if (pfxHits > 0 && !lastPrefixAddr.empty()) {
			char pmb[160];
			snprintf(pmb, sizeof(pmb), "#%llu   %s   ->   %s",
				(unsigned long long)pfxHits, lastPrefixAddr.c_str(), prefixOutFile.c_str());
			lastPrefixSummary = pmb;
		}

		int termCols = 116, termRows = 28;
		getTerminalSize(termCols, termRows);
		int boxW = std::max(78, std::min(120, (termCols >= 84) ? (termCols - 4) : (termCols - 2)));
		int innerW = boxW - 2;
		std::string margin = (termCols >= boxW + 4) ? "  " : "";
		int valW = std::max(40, innerW - 20);
		bool wide = (innerW >= 92);

		int dispFound = (foundOverride >= 0) ? foundOverride : nbFoundKey;

		std::string frame;
		frame.reserve(4096);
		frame += "\033[H";
		if (termRows >= 23) frame += "\033[K\n";

		frame += dashRuleLine(margin, "\xE2\x95\x94", "\xE2\x95\x90", "\xE2\x95\x97", innerW);
		frame += dashBoxLine(margin, "", innerW);
		{
			std::string left;
			if (wide) {
				const char* modeTitle = uiInfo.pureRandom
					? "PERSISTENT CPU RANDOM ENGINE"
					: (uiInfo.directRange ? "PERSISTENT CPU DIRECT SCAN ENGINE" : "PERSISTENT CPU AUTO-MODE ENGINE");
				left = std::string("   \033[1;96m\xE2\x97\x86\033[0m  \033[1;97mROTORCUDA-PRO v2.0.8\033[0m   \033[90m|\033[0m   \033[1;96m")
					+ modeTitle + "\033[0m";
			} else {
				const char* modeTitle = uiInfo.pureRandom
					? "CPU RANDOM MODE"
					: (uiInfo.directRange ? "DIRECT CPU RANGE SCAN" : "CPU AUTO-MODE");
				left = std::string("  \033[1;96m\xE2\x97\x86\033[0m \033[1;97mROTORCUDA-PRO v2.0.8\033[0m  \033[90m|\033[0m  \033[1;96m")
					+ modeTitle + "\033[0m";
			}
			std::string right = "\033[90m[\033[0m " + statusColor + statusBadge + "\033[0m \033[90m]\033[0m  ";
			int gap = innerW - dashVisibleWidth(left) - dashVisibleWidth(right);
			if (gap < 1) gap = 1;
			frame += dashBoxLine(margin, left + std::string((size_t)gap, ' ') + right, innerW);
		}
		frame += dashBoxLine(margin, "", innerW);
		frame += dashRuleLine(margin, "\xE2\x95\xA0", "\xE2\x95\x90", "\xE2\x95\xA3", innerW);

		// Target
		{
			std::string tgtDisp = uiInfo.targetLabel;
			if (!uiInfo.addrPrefixStr.empty()) {
				char ptag[128];
				if (wide) {
					snprintf(ptag, sizeof(ptag), "   [Prefix: %s | %d chars | %d range%s -> %s]",
						uiInfo.addrPrefixStr.c_str(), uiInfo.addrPrefixChars,
						uiInfo.addrPrefixRangesCount, (uiInfo.addrPrefixRangesCount == 1) ? "" : "s",
						uiInfo.prefixOutFile.c_str());
				} else {
					snprintf(ptag, sizeof(ptag), " [Pfx:%s->%s]",
						uiInfo.addrPrefixStr.c_str(), uiInfo.prefixOutFile.c_str());
				}
				std::string tagStr(ptag);
				size_t maxT = ((int)tagStr.size() + 24 <= valW) ? (size_t)(valW - (int)tagStr.size()) : (size_t)std::max(18, valW / 2);
				std::string tShown = dashTrunc(tgtDisp, maxT);
				size_t remTag = (valW > (int)tShown.size()) ? (size_t)(valW - (int)tShown.size()) : 0;
				std::string row = "  \033[1;96m\xE2\x97\x8E\033[0m \033[1;37mTarget      :\033[0m \033[1;93m"
					+ tShown + "\033[0m\033[96m" + dashTrunc(tagStr, remTag) + "\033[0m";
				frame += dashBoxLine(margin, row, innerW);
			} else {
				std::string row = "  \033[1;96m\xE2\x97\x8E\033[0m \033[1;37mTarget      :\033[0m \033[1;93m"
					+ dashTrunc(tgtDisp, (size_t)valW) + "\033[0m";
				frame += dashBoxLine(margin, row, innerW);
			}
		}

		// Hardware
		{
			const std::string& hw = wide ? cpuSummaryWide : cpuSummaryCompact;
			std::string row = "  \033[1;96m\xE2\x89\xA1\033[0m \033[1;37mHardware    :\033[0m \033[97m"
				+ dashTrunc(hw, (size_t)valW) + "\033[0m";
			frame += dashBoxLine(margin, row, innerW);
		}

		// Keyspace
		{
			char kbuf[256];
			if (uiInfo.pureRandom) {
				snprintf(kbuf, sizeof(kbuf), "%s -> %s (%d-bit)  |  Jump: %lluB keys/round",
					uiInfo.globalRangeStartHex.c_str(), uiInfo.globalRangeEndHex.c_str(),
					uiInfo.globalBits, (unsigned long long)uiInfo.rKeyBillion);
			} else if (uiInfo.directRange) {
				if (wide && uiInfo.spanBits <= 62 && uiInfo.spanKeysD >= 1.0 && uiInfo.spanKeysD < 9e18) {
					snprintf(kbuf, sizeof(kbuf), "%s -> %s  |  Span: %d-bit (%s keys)",
						uiInfo.globalRangeStartHex.c_str(), uiInfo.globalRangeEndHex.c_str(),
						uiInfo.spanBits, formatThousands((uint64_t)uiInfo.spanKeysD).c_str());
				} else {
					snprintf(kbuf, sizeof(kbuf), "%s -> %s  |  Span: %d-bit (~2^%d keys)",
						uiInfo.globalRangeStartHex.c_str(), uiInfo.globalRangeEndHex.c_str(),
						uiInfo.spanBits, uiInfo.spanBits);
				}
			} else {
				snprintf(kbuf, sizeof(kbuf), "%s -> %s (%d-bit)  |  %d+%d hex (2^%d/pfx)  |  Batch: %d",
					uiInfo.globalRangeStartHex.c_str(), uiInfo.globalRangeEndHex.c_str(),
					uiInfo.globalBits, uiInfo.prefixLen, uiInfo.suffixLen,
					uiInfo.suffixLen * 4, uiInfo.batchSize);
			}
			std::string row = "  \033[1;96m\xE2\x97\x86\033[0m \033[1;37mKeyspace    :\033[0m \033[36m"
				+ dashTrunc(std::string(kbuf), (size_t)valW) + "\033[0m";
			frame += dashBoxLine(margin, row, innerW);
		}

		// Mode / SmartFilter
		{
			char fbuf[256];
			if (uiInfo.pureRandom) {
				snprintf(fbuf, sizeof(fbuf), "CSPRNG Parallel CPU Jumps (%d threads)  |  Output: %s",
					numThreads, uiInfo.outputFile.c_str());
				std::string row = "  \033[1;96m\xE2\x9C\xA6\033[0m \033[1;37mRandomMode  :\033[0m \033[36m"
					+ dashTrunc(std::string(fbuf), (size_t)valW) + "\033[0m";
				frame += dashBoxLine(margin, row, innerW);
			} else if (uiInfo.directRange) {
				snprintf(fbuf, sizeof(fbuf), "Direct Exact-Range Scan  |  %s  |  Output: %s",
					uiInfo.modeSummary.c_str(), uiInfo.outputFile.c_str());
				std::string row = "  \033[1;96m\xE2\x9C\xA6\033[0m \033[1;37mScan Mode   :\033[0m \033[36m"
					+ dashTrunc(std::string(fbuf), (size_t)valW) + "\033[0m";
				frame += dashBoxLine(margin, row, innerW);
			} else {
				snprintf(fbuf, sizeof(fbuf), "%s  |  Edge: %.2f%%  |  Skip: %llu",
					filterDesc, uiInfo.edgeSkipPct, (unsigned long long)skippedWeak);
				std::string row = "  \033[1;96m\xE2\x9C\xA6\033[0m \033[1;37mSmartFilter :\033[0m \033[36m"
					+ dashTrunc(std::string(fbuf), (size_t)valW) + "\033[0m";
				frame += dashBoxLine(margin, row, innerW);
			}
		}

		double liveGlobalPct = globalPct;
		if (!uiInfo.pureRandom && !uiInfo.directRange) {
			uint64_t hIntervals = 0, hGaps = 0;
			if (uiInfo.getHistoryStats) uiInfo.getHistoryStats(hIntervals, hGaps, liveGlobalPct);
			char hbuf[256];
			snprintf(hbuf, sizeof(hbuf), "%s (%s merged | %s active gaps)  |  Resume: %s",
				uiInfo.historyFile.c_str(), formatThousands(hIntervals).c_str(),
				formatThousands(hGaps).c_str(), uiInfo.resumeFile.c_str());
			std::string row = "  \033[1;96m\xE2\x96\xA0\033[0m \033[1;37mHistory DB  :\033[0m \033[37m"
				+ dashTrunc(std::string(hbuf), (size_t)valW) + "\033[0m";
			frame += dashBoxLine(margin, row, innerW);
		}

		frame += dashRuleLine(margin, "\xE2\x95\xA0", "\xE2\x95\x90", "\xE2\x95\xA3", innerW);

		// Scanning
		{
			char pbuf[48];
			if (uiInfo.pureRandom) {
				snprintf(pbuf, sizeof(pbuf), "(Round #%llu)", (unsigned long long)(batchesCompleted.load(std::memory_order_relaxed) + 1));
			} else if (uiInfo.directRange) {
				snprintf(pbuf, sizeof(pbuf), "(Exact Range)");
			} else {
				snprintf(pbuf, sizeof(pbuf), "(%d prefix%s)", prefixCount, (prefixCount > 1) ? "es" : "");
			}
			std::string rng = startHex + " -> " + endHex;
			size_t maxR = (valW > (int)strlen(pbuf) + 4) ? (size_t)(valW - (int)strlen(pbuf) - 3) : 34;
			std::string row = "  \033[1;93m\xE2\x96\xB8\033[0m \033[1;37mScanning    :\033[0m \033[1;93m"
				+ dashTrunc(rng, maxR) + "\033[0m   \033[90m" + std::string(pbuf) + "\033[0m";
			frame += dashBoxLine(margin, row, innerW);
		}

		// Progress
		{
			int barW = std::max(24, std::min(62, valW - 24));
			double clamped = std::max(0.0, std::min(100.0, batchPct));
			int filled = (int)std::round((clamped / 100.0) * (double)barW);
			if (filled > barW) filled = barW;
			std::string bar = "\033[90m[\033[0m\033[1;92m";
			for (int i = 0; i < filled; ++i) bar += "\xE2\x96\x88";
			bar += "\033[0m\033[90m";
			for (int i = filled; i < barW; ++i) bar += "\xE2\x96\x91";
			bar += "]\033[0m";

			std::string etaStr = "--:--";
			if (liveRate > 1e3 && totalBatchKeysD > 0.0) {
				double doneInCycle = uiInfo.pureRandom ? std::fmod((double)curBatchKeys, totalBatchKeysD) : (double)curBatchKeys;
				double remKeys = std::max(0.0, totalBatchKeysD - doneInCycle);
				double etaSec = remKeys / liveRate;
				if (etaSec < 3600.0) {
					char eb[24];
					snprintf(eb, sizeof(eb), "%02d:%02d", (int)etaSec / 60, (int)etaSec % 60);
					etaStr = eb;
				} else {
					etaStr = dashFormatDuration(etaSec);
				}
			}
			char pbuf[64];
			snprintf(pbuf, sizeof(pbuf), "  %5.1f%%   ", clamped);
			std::string row = "  \033[1;92m\xE2\x96\xB8\033[0m \033[1;37mProgress    :\033[0m " + bar
				+ "\033[1;97m" + std::string(pbuf) + "\033[0m\033[1;36mETA " + etaStr + "\033[0m";
			frame += dashBoxLine(margin, row, innerW);
		}

		// Total Speed
		uint64_t cumSessionKeys = batchKeysInTotal ? totalSessionKeys : (totalSessionKeys + curBatchKeys);
		uint64_t dispKeys = (uiInfo.pureRandom && totalBatchKeysD > 0.0)
			? (uint64_t)std::fmod((double)curBatchKeys, totalBatchKeysD)
			: curBatchKeys;
		const char* keysLabelWide = uiInfo.pureRandom
			? "Cycle Keys: "
			: (uiInfo.directRange ? "Scanned Keys: " : "Batch Keys: ");
		{
			double elapsed = std::max(0.001, nowTick - sessionStart);
			double avgRate = (sessionTimerPrimed && cumSessionKeys > 0) ? ((double)cumSessionKeys / elapsed) : liveRate;
			if (avgRate <= 0.0) avgRate = liveRate;
			std::string row;
			if (wide) {
				row = "  \033[1;92m\xE2\x96\xB2\033[0m \033[1;37mTotal Speed :\033[0m \033[1;92m"
					+ dashFormatRate(liveRate) + "\033[0m   \033[90m(\033[36mSession Avg: " + dashFormatRate(avgRate)
					+ "\033[90m)   |\033[0m   \033[37m" + keysLabelWide + "\033[1;97m" + formatThousands(dispKeys) + "\033[0m";
			} else {
				row = "  \033[1;92m\xE2\x96\xB2\033[0m \033[1;37mTotal Speed :\033[0m \033[1;92m"
					+ dashFormatRate(liveRate) + "\033[0m \033[90m(\033[36mAvg " + dashFormatRate(avgRate)
					+ "\033[90m) |\033[0m \033[37mKeys: \033[97m" + formatThousands(dispKeys) + "\033[0m";
			}
			frame += dashBoxLine(margin, row, innerW);
		}

		frame += dashRuleLine(margin, "\xE2\x95\xA0", "\xE2\x95\x90", "\xE2\x95\xA3", innerW);

		// Global / Coverage / Rounds
		{
			char bbuf[64];
			snprintf(bbuf, sizeof(bbuf), "%llu", (unsigned long long)batchesCompleted.load(std::memory_order_relaxed));
			char fbuf[32];
			snprintf(fbuf, sizeof(fbuf), "%d", dispFound);
			std::string fCol = (dispFound > 0) ? "\033[1;92m" : "\033[1;97m";
			std::string sep = wide ? "   \033[90m|\033[0m   " : "  \033[90m|\033[0m  ";
			std::string pfxPart;
			if (!uiInfo.addrPrefixStr.empty()) {
				char pfb[48];
				snprintf(pfb, sizeof(pfb), "%llu", (unsigned long long)pfxHits);
				std::string pCol = (pfxHits > 0) ? "\033[1;93m" : "\033[1;97m";
				pfxPart = sep + (wide ? "\033[37mPrefixes: " : "\033[37mPfx: ") + pCol + std::string(pfb) + "\033[0m";
			}
			if (uiInfo.pureRandom) {
				std::string row = "  \033[1;95m\xE2\x97\x86\033[0m \033[1;37mRounds      :\033[0m \033[1;95m"
					+ std::string(bbuf) + " jumps\033[0m" + pfxPart
					+ sep + "\033[37mFound: " + fCol + std::string(fbuf) + "\033[0m";
				frame += dashBoxLine(margin, row, innerW);
			} else if (uiInfo.directRange) {
				double cov = std::max(0.0, std::min(100.0, batchPct));
				char gbuf[128];
				snprintf(gbuf, sizeof(gbuf), wide ? "%.6f%% of range" : "%.4f%%", cov);
				std::string row = "  \033[1;95m\xE2\x97\x86\033[0m \033[1;37mCoverage    :\033[0m \033[1;95m"
					+ std::string(gbuf) + "\033[0m" + pfxPart
					+ sep + "\033[37mFound: " + fCol + std::string(fbuf) + "\033[0m";
				frame += dashBoxLine(margin, row, innerW);
			} else {
				char gbuf[128];
				snprintf(gbuf, sizeof(gbuf), wide ? "%.6f%% covered" : "%.6f%%", liveGlobalPct);
				std::string row = "  \033[1;95m\xE2\x97\x86\033[0m \033[1;37mGlobal      :\033[0m \033[1;95m"
					+ std::string(gbuf) + "\033[0m" + sep + "\033[37mBatches: \033[1;97m"
					+ std::string(bbuf) + "\033[0m" + pfxPart
					+ sep + "\033[37mFound: " + fCol + std::string(fbuf) + "\033[0m";
				frame += dashBoxLine(margin, row, innerW);
			}
		}

		// Session
		{
			double elapsed = sessionTimerPrimed ? std::max(0.0, nowTick - sessionStart) : 0.0;
			std::string sep = wide ? "   \033[90m|\033[0m   " : "  \033[90m|\033[0m  ";
			std::string row = "  \033[1;36m\xE2\x97\xB7\033[0m \033[1;37mSession     :\033[0m \033[1;96m"
				+ dashFormatDuration(elapsed) + "\033[0m" + sep + "\033[37mTotal Keys: \033[1;97m"
				+ formatThousands(cumSessionKeys) + "\033[0m";
			if (wide && !uiInfo.startTimeStr.empty()) {
				row += sep + "\033[37mStarted: \033[90m" + uiInfo.startTimeStr + "\033[0m";
			}
			frame += dashBoxLine(margin, row, innerW);
		}

		// Status / Last Batch
		{
			const char* statusLbl = uiInfo.directRange ? "Status      :" : "Last Batch  :";
			std::string row = std::string("  \033[1;32m\xE2\x9C\x93\033[0m \033[1;37m") + statusLbl + "\033[0m \033[1;32m"
				+ dashTrunc(lastBatchSummary, (size_t)valW) + "\033[0m";
			frame += dashBoxLine(margin, row, innerW);
		}

		// Last Prefix
		if (!uiInfo.addrPrefixStr.empty()) {
			const char* pColor = (pfxHits > 0) ? "\033[1;93m" : "\033[90m";
			std::string row = "  \033[1;93m\xE2\x98\x85\033[0m \033[1;37mLast Prefix :\033[0m " + std::string(pColor)
				+ dashTrunc(lastPrefixSummary, (size_t)valW) + "\033[0m";
			frame += dashBoxLine(margin, row, innerW);
		}

		const char* footerHint = (uiInfo.pureRandom || uiInfo.directRange)
			? " [ Ctrl+C: Safe Stop ] "
			: " [ Ctrl+C: Safe Stop & Save ] ";
		frame += dashFooterLine(margin, footerHint, innerW);
		frame += "\033[J";

		fwrite(frame.data(), 1, frame.size(), stdout);
		fflush(stdout);
		dashDrawn = true;
	};

	double emaRate = 0.0;
	std::string curStartHex, curEndHex;
	int curPrefixCount = 1;
	uint64_t curSkippedWeak = 0;
	double curGlobalPct = 0.0;
	uint64_t lastBatchDoneKeys = 0;

	while (!should_exit && !anyFound) {
		std::string startHex, endHex, prefixLabel;
		int prefixCount = 1;
		uint64_t skippedWeak = 0;
		double globalPct = 0.0;
		bool isResumed = false;
		if (!getNextBatch(startHex, endHex, prefixLabel, prefixCount, skippedWeak, globalPct, isResumed)) {
			break;
		}
		curStartHex = startHex;
		curEndHex = endHex;
		curPrefixCount = prefixCount;
		curSkippedWeak = skippedWeak;
		curGlobalPct = globalPct;

		Int bStart, bEnd, bSpan;
		bStart.SetBase16(startHex.c_str());
		bEnd.SetBase16(endHex.c_str());
		bSpan.Set(&bEnd);
		bSpan.Sub(&bStart);
		bSpan.AddOne();

		double totalBatchKeysD = uiInfo.pureRandom
			? ((double)uiInfo.rKeyBillion * 1e9)
			: bSpan.ToDouble();

		if (useAnsiDash) {
			std::lock_guard<std::mutex> lk(uiMtx);
			renderCpuDashLocked("\xE2\x97\x8F SCANNING", "\033[1;92m",
				startHex, endHex, prefixCount, skippedWeak, globalPct,
				emaRate, 0.0, 0, totalBatchKeysD, Timer::get_tick());
		}

		std::atomic<uint64_t> batchKeysDone{0};
		std::atomic<bool> batchFound{false};
		double batchStartTime = Timer::get_tick();
		if (!sessionTimerPrimed) {
			sessionStart = batchStartTime;
			sessionTimerPrimed = true;
		}
		double lastPrint = batchStartTime;
		uint64_t lastPrintedKeys = 0;

		Int thInt;
		thInt.SetInt32(numThreads);
		Int perThread(&bSpan);
		if (numThreads > 1) {
			Int ceilAdd;
			ceilAdd.SetInt32(numThreads - 1);
			perThread.Add(&ceilAdd);
		}
		perThread.Div(&thInt);
		if (perThread.IsZero()) perThread.SetInt32(1);

		auto cpuWorker = [&](int tid) {
			std::random_device rd;
			std::seed_seq ss{rd(), rd(), (unsigned int)(tid * 2654435761u), (unsigned int)time(nullptr)};
			std::mt19937_64 rng(ss);

			Int tStart(&bStart);
			Int off(&perThread);
			off.Mult((uint64_t)tid);
			tStart.Add(&off);
			Int tEnd(&tStart);
			tEnd.Add(&perThread);
			tEnd.SubOne();
			if (tEnd.IsGreater(&bEnd)) tEnd.Set(&bEnd);

			if (!uiInfo.pureRandom && tStart.IsGreater(&bEnd)) return;

			std::unique_ptr<IntGroup> grp(new IntGroup(CPU_GRP_SIZE / 2 + 1));
			std::unique_ptr<Int[]> dx(new Int[CPU_GRP_SIZE / 2 + 1]);
			std::unique_ptr<Point[]> pts(new Point[CPU_GRP_SIZE]);
			grp->Set(dx.get());

			Int dy, dyn, _s, _p;
			Point pp, pn, startP;
			Int key;

			uint64_t jumpTarget = (uiInfo.rKeyBillion * 1000000000ULL + (uint64_t)numThreads - 1ULL) / (uint64_t)numThreads;
			uint64_t keysInJump = 0;

			auto resetCpuKey = [&](const Int& kNew) {
				key.Set(const_cast<Int*>(&kNew));
				Int km(&key);
				km.Add((uint64_t)(CPU_GRP_SIZE / 2));
				startP = secp->ComputePublicKey(&km);
			};

			if (uiInfo.pureRandom) {
				resetCpuKey(randIntInRange(rng, bStart, bEnd));
			} else {
				resetCpuKey(tStart);
			}

			while (!should_exit && !batchFound.load(std::memory_order_relaxed)) {
				if (!uiInfo.pureRandom && key.IsGreater(&tEnd)) break;

				int hLength = (CPU_GRP_SIZE / 2 - 1);
				int i = 0;
				for (i = 0; i < hLength; i++) {
					dx[i].ModSub(&Gn[i].x, &startP.x);
				}
				dx[i].ModSub(&Gn[i].x, &startP.x);
				dx[i + 1].ModSub(&_2Gn.x, &startP.x);
				grp->ModInv();

				pts[CPU_GRP_SIZE / 2] = startP;
				for (i = 0; i < hLength; i++) {
					pp = startP;
					pn = startP;

					dy.ModSub(&Gn[i].y, &pp.y);
					_s.ModMulK1(&dy, &dx[i]);
					_p.ModSquareK1(&_s);
					pp.x.ModNeg();
					pp.x.ModAdd(&_p);
					pp.x.ModSub(&Gn[i].x);
					pp.y.ModSub(&Gn[i].x, &pp.x);
					pp.y.ModMulK1(&_s);
					pp.y.ModSub(&Gn[i].y);

					dyn.Set(&Gn[i].y);
					dyn.ModNeg();
					dyn.ModSub(&pn.y);
					_s.ModMulK1(&dyn, &dx[i]);
					_p.ModSquareK1(&_s);
					pn.x.ModNeg();
					pn.x.ModAdd(&_p);
					pn.x.ModSub(&Gn[i].x);
					pn.y.ModSub(&Gn[i].x, &pn.x);
					pn.y.ModMulK1(&_s);
					pn.y.ModAdd(&Gn[i].y);

					pts[CPU_GRP_SIZE / 2 + (i + 1)] = pp;
					pts[CPU_GRP_SIZE / 2 - (i + 1)] = pn;
				}

				pn = startP;
				dyn.Set(&Gn[i].y);
				dyn.ModNeg();
				dyn.ModSub(&pn.y);
				_s.ModMulK1(&dyn, &dx[i]);
				_p.ModSquareK1(&_s);
				pn.x.ModNeg();
				pn.x.ModAdd(&_p);
				pn.x.ModSub(&Gn[i].x);
				pn.y.ModSub(&Gn[i].x, &pn.x);
				pn.y.ModMulK1(&_s);
				pn.y.ModAdd(&Gn[i].y);
				pts[0] = pn;

				pp = startP;
				dy.ModSub(&_2Gn.y, &pp.y);
				_s.ModMulK1(&dy, &dx[i + 1]);
				_p.ModSquareK1(&_s);
				pp.x.ModNeg();
				pp.x.ModAdd(&_p);
				pp.x.ModSub(&_2Gn.x);
				pp.y.ModSub(&_2Gn.x, &pp.x);
				pp.y.ModMulK1(&_s);
				pp.y.ModSub(&_2Gn.y);
				startP = pp;

				int prevFound = nbFoundKey;
				if (useSSE && coinType == COIN_BTC && (searchMode == (int)SEARCH_MODE_SA || searchMode == (int)SEARCH_MODE_MA)) {
					for (int k = 0; k < CPU_GRP_SIZE && !batchFound.load(std::memory_order_relaxed); k += 4) {
						if (compMode == SEARCH_COMPRESSED || compMode == SEARCH_BOTH) {
							if (searchMode == (int)SEARCH_MODE_MA) checkMultiAddressesSSE(true, key, k, pts[k], pts[k + 1], pts[k + 2], pts[k + 3]);
							else checkSingleAddressesSSE(true, key, k, pts[k], pts[k + 1], pts[k + 2], pts[k + 3]);
						}
						if (compMode == SEARCH_UNCOMPRESSED || compMode == SEARCH_BOTH) {
							if (searchMode == (int)SEARCH_MODE_MA) checkMultiAddressesSSE(false, key, k, pts[k], pts[k + 1], pts[k + 2], pts[k + 3]);
							else checkSingleAddressesSSE(false, key, k, pts[k], pts[k + 1], pts[k + 2], pts[k + 3]);
						}
					}
				} else if (coinType == COIN_BTC) {
					for (int k = 0; k < CPU_GRP_SIZE && !batchFound.load(std::memory_order_relaxed); k++) {
						if (compMode == SEARCH_COMPRESSED || compMode == SEARCH_BOTH) {
							if (searchMode == (int)SEARCH_MODE_MA) checkMultiAddresses(true, key, k, pts[k]);
							else if (searchMode == (int)SEARCH_MODE_SA) checkSingleAddress(true, key, k, pts[k]);
							else if (searchMode == (int)SEARCH_MODE_MX) checkMultiXPoints(true, key, k, pts[k]);
							else if (searchMode == (int)SEARCH_MODE_SX) checkSingleXPoint(true, key, k, pts[k]);
						}
						if (compMode == SEARCH_UNCOMPRESSED || compMode == SEARCH_BOTH) {
							if (searchMode == (int)SEARCH_MODE_MA) checkMultiAddresses(false, key, k, pts[k]);
							else if (searchMode == (int)SEARCH_MODE_SA) checkSingleAddress(false, key, k, pts[k]);
							else if (searchMode == (int)SEARCH_MODE_MX) checkMultiXPoints(false, key, k, pts[k]);
							else if (searchMode == (int)SEARCH_MODE_SX) checkSingleXPoint(false, key, k, pts[k]);
						}
					}
				} else {
					for (int k = 0; k < CPU_GRP_SIZE && !batchFound.load(std::memory_order_relaxed); k++) {
						if (searchMode == (int)SEARCH_MODE_MA) checkMultiAddressesETH(key, k, pts[k]);
						else if (searchMode == (int)SEARCH_MODE_SA) checkSingleAddressETH(key, k, pts[k]);
					}
				}

				key.Add((uint64_t)CPU_GRP_SIZE);
				uint64_t curBatchKeys = batchKeysDone.fetch_add((uint64_t)CPU_GRP_SIZE, std::memory_order_relaxed) + (uint64_t)CPU_GRP_SIZE;

				if (nbFoundKey > prevFound) {
					std::lock_guard<std::mutex> lk(uiMtx);
					bool stopAll = (targetCounter <= 1) || ((uint64_t)nbFoundKey >= targetCounter);
					if (stopAll) {
						lastBatchSummary = "Target key found -> " + uiInfo.outputFile;
						if (useAnsiDash && !dashFrozen) {
							double tHit = Timer::get_tick();
							double dtHit = std::max(0.001, tHit - sessionStart);
							double hitRate = (emaRate > 0.0) ? emaRate : ((double)(totalSessionKeys + curBatchKeys) / dtHit);
							double pct = uiInfo.pureRandom
								? ((totalBatchKeysD > 0.0) ? (std::fmod((double)curBatchKeys, totalBatchKeysD) * 100.0 / totalBatchKeysD) : 0.0)
								: ((totalBatchKeysD > 0.0) ? std::min(100.0, (double)curBatchKeys * 100.0 / totalBatchKeysD) : 0.0);
							renderCpuDashLocked("\xE2\x98\x85 KEY FOUND!", "\033[1;92m",
								startHex, endHex, prefixCount, skippedWeak, globalPct,
								hitRate, pct, curBatchKeys, totalBatchKeysD, tHit, nbFoundKey);
							printf("\033[?25h\n");
							if (!lastFoundBlock.empty()) {
								fwrite(lastFoundBlock.data(), 1, lastFoundBlock.size(), stdout);
							}
							fflush(stdout);
							dashFrozen = true;
							gAutoDashboardActive = false;
						}
						batchFound.store(true);
						break;
					} else {
						char hbuf[192];
						snprintf(hbuf, sizeof(hbuf), "Hit #%d: %s   ->   %s",
							nbFoundKey, lastFoundAddr.c_str(), uiInfo.outputFile.c_str());
						lastBatchSummary = hbuf;
					}
				}

				if (uiInfo.pureRandom) {
					keysInJump += (uint64_t)CPU_GRP_SIZE;
					if (keysInJump >= jumpTarget) {
						keysInJump = 0;
						resetCpuKey(randIntInRange(rng, bStart, bEnd));
						if (tid == 0) {
							uint64_t rDone = batchesCompleted.fetch_add(1, std::memory_order_relaxed) + 1;
							std::lock_guard<std::mutex> lk(uiMtx);
							char lbuf[160];
							snprintf(lbuf, sizeof(lbuf), "Round #%llu   |   %lluB keys jumped",
								(unsigned long long)rDone, (unsigned long long)uiInfo.rKeyBillion);
							lastBatchSummary = lbuf;
						}
					}
				}

				double now = Timer::get_tick();
				if (now - lastPrint >= 1.0) {
					std::unique_lock<std::mutex> lk(uiMtx, std::try_to_lock);
					if (lk.owns_lock() && (now - lastPrint >= 1.0)) {
						double dt = now - lastPrint;
						double instRate = (double)(curBatchKeys - lastPrintedKeys) / dt;
						sessionRateTicks++;
						if (emaRate <= 0.0 || sessionRateTicks <= 2) emaRate = instRate;
						else emaRate = 0.35 * instRate + 0.65 * emaRate;

						double pct = uiInfo.pureRandom
							? ((totalBatchKeysD > 0.0) ? (std::fmod((double)curBatchKeys, totalBatchKeysD) * 100.0 / totalBatchKeysD) : 0.0)
							: ((totalBatchKeysD > 0.0) ? std::min(100.0, (double)curBatchKeys * 100.0 / totalBatchKeysD) : 0.0);
						if (useAnsiDash) {
							renderCpuDashLocked("\xE2\x97\x8F SCANNING", "\033[1;92m",
								startHex, endHex, prefixCount, skippedWeak, globalPct,
								emaRate, pct, curBatchKeys, totalBatchKeysD, now);
						} else if (uiInfo.display > 0) {
							printf("\r  [CPU: %.2f Mk/s] [Progress: %5.1f%%] [Keys: %s]   ",
								emaRate / 1e6, pct, formatThousands(curBatchKeys).c_str());
							fflush(stdout);
						}
						lastPrint = now;
						lastPrintedKeys = curBatchKeys;
					}
				}
			}
		};

		std::vector<std::thread> threads;
		threads.reserve((size_t)numThreads);
		for (int t = 0; t < numThreads; ++t) threads.emplace_back(cpuWorker, t);
		for (auto& th : threads) th.join();

		double batchSec = Timer::get_tick() - batchStartTime;
		uint64_t doneKeys = batchKeysDone.load();
		lastBatchDoneKeys = doneKeys;
		totalSessionKeys += doneKeys;
		double batchAvgRate = (batchSec > 0.001) ? ((double)doneKeys / batchSec) : 0.0;
		if (emaRate <= 0.0 && batchAvgRate > 0.0) emaRate = batchAvgRate;

		if (batchFound.load()) {
			anyFound = true;
			onBatchDone(true, (double)doneKeys, batchSec);
			break;
		}
		if (should_exit || uiInfo.pureRandom) {
			if (useAnsiDash && !dashFrozen) {
				std::lock_guard<std::mutex> lk(uiMtx);
				double pct = uiInfo.pureRandom
					? ((totalBatchKeysD > 0.0) ? (std::fmod((double)doneKeys, totalBatchKeysD) * 100.0 / totalBatchKeysD) : 0.0)
					: ((totalBatchKeysD > 0.0) ? std::min(100.0, (double)doneKeys * 100.0 / totalBatchKeysD) : 0.0);
				renderCpuDashLocked("\xE2\x97\x8F STOPPED", "\033[1;91m",
					startHex, endHex, prefixCount, skippedWeak, globalPct,
					emaRate, pct, doneKeys, totalBatchKeysD, Timer::get_tick(), -1, true);
				printf("\033[?25h\n");
				fflush(stdout);
				dashFrozen = true;
				gAutoDashboardActive = false;
			}
			break;
		}

		batchesCompleted.fetch_add(1, std::memory_order_relaxed);
		{
			char lbuf[160];
			if (uiInfo.directRange) {
				snprintf(lbuf, sizeof(lbuf), "Completed full range in %.2fs   |   Avg: %s",
					batchSec, dashFormatRate(batchAvgRate).c_str());
			} else {
				snprintf(lbuf, sizeof(lbuf), "%s   |   %.2fs   |   %s",
					prefixLabel.c_str(), batchSec, dashFormatRate(batchAvgRate).c_str());
			}
			lastBatchSummary = lbuf;
		}
		onBatchDone(false, (double)doneKeys, batchSec);
	}

	if (useAnsiDash && !dashFrozen) {
		std::lock_guard<std::mutex> lk(uiMtx);
		if (dashDrawn) {
			renderCpuDashLocked(anyFound ? "\xE2\x98\x85 KEY FOUND!" : "\xE2\x9C\x93 COMPLETE",
				"\033[1;92m", curStartHex, curEndHex, curPrefixCount, curSkippedWeak, curGlobalPct,
				emaRate, 100.0, lastBatchDoneKeys, (double)std::max<uint64_t>(1ULL, lastBatchDoneKeys), Timer::get_tick(), -1, true);
		}
		printf("\033[?25h\n");
		fflush(stdout);
		gAutoDashboardActive = false;
	}
	return anyFound;
}

// ----------------------------------------------------------------------------

bool Rotor::isAlive(TH_PARAM * p)
{

	bool isAlive = true;
	int total = nbCPUThread + nbGPUThread;
	for (int i = 0; i < total; i++)
		isAlive = isAlive && p[i].isRunning;

	return isAlive;

}

// ----------------------------------------------------------------------------

bool Rotor::hasStarted(TH_PARAM * p)
{

	bool hasStarted = true;
	int total = nbCPUThread + nbGPUThread;
	for (int i = 0; i < total; i++)
		hasStarted = hasStarted && p[i].hasStarted;

	return hasStarted;

}

// ----------------------------------------------------------------------------

uint64_t Rotor::getGPUCount()
{
	uint64_t count = 0;
	if (value777 > 1000000) {
		count = value777;
	}

	for (int i = 0; i < nbGPUThread; i++)
		count += counters[0x80L + i];
	return count;

}

// ----------------------------------------------------------------------------

uint64_t Rotor::getCPUCount()
{

	uint64_t count = 0;
	for (int i = 0; i < nbCPUThread; i++)
		count += counters[i];
	return count;

}

// ----------------------------------------------------------------------------

void Rotor::rKeyRequest(TH_PARAM * p) {

	int total = nbCPUThread + nbGPUThread;
	for (int i = 0; i < total; i++)
		p[i].rKeyRequest = true;

}
// ----------------------------------------------------------------------------

void Rotor::SetupRanges(uint32_t totalThreads)
{
	Int threads;
	threads.SetInt32(totalThreads);
	rangeDiff.Set(&rangeEnd);
	rangeDiff.Sub(&rangeStart);
	rangeDiff.Div(&threads);
}

// ----------------------------------------------------------------------------

void Rotor::Search(int nbThread, std::vector<int> gpuId, std::vector<int> gridSize, bool& should_exit)
{

	double t0;
	double t1;
	endOfSearch = false;
	nbCPUThread = nbThread;
	nbGPUThread = (useGpu ? (int)gpuId.size() : 0);
	nbFoundKey = 0;

	// setup ranges
	SetupRanges(nbCPUThread + nbGPUThread);

	memset(counters, 0, sizeof(counters));

	if (!useGpu)
		printf("\n");

	TH_PARAM* params = (TH_PARAM*)malloc((nbCPUThread + nbGPUThread) * sizeof(TH_PARAM));
	memset(params, 0, (nbCPUThread + nbGPUThread) * sizeof(TH_PARAM));

	// Launch CPU threads
	for (int i = 0; i < nbCPUThread; i++) {
		params[i].obj = this;
		params[i].threadId = i;
		params[i].isRunning = true;
		if (rKey > 0) {
			Int kubik;
			params[i].rangeStart.Set(&kubik);
		}
		else {
			params[i].rangeStart.Set(&rangeStart);
			rangeStart.Add(&rangeDiff);
			params[i].rangeEnd.Set(&rangeStart);
		}
		

#ifdef WIN64
		DWORD thread_id;
		CreateThread(NULL, 0, _FindKeyCPU, (void*)(params + i), 0, &thread_id);
		if (!ghMutex) ghMutex = CreateMutex(NULL, FALSE, NULL);
#else
		pthread_t thread_id;
		pthread_create(&thread_id, NULL, &_FindKeyCPU, (void*)(params + i));
		ghMutex = PTHREAD_MUTEX_INITIALIZER;
#endif
	}

	// Launch GPU threads
	for (int i = 0; i < nbGPUThread; i++) {
		params[nbCPUThread + i].obj = this;
		params[nbCPUThread + i].threadId = 0x80L + i;
		params[nbCPUThread + i].isRunning = true;
		params[nbCPUThread + i].gpuId = gpuId[i];
		params[nbCPUThread + i].gridSizeX = gridSize[2 * i];
		params[nbCPUThread + i].gridSizeY = gridSize[2 * i + 1];
		if (rKey > 0) {
			Int kubik;
			params[nbCPUThread + i].rangeStart.Set(&kubik);
		}
		else {
			params[nbCPUThread + i].rangeStart.Set(&rangeStart);
			rangeStart.Add(&rangeDiff);
			params[nbCPUThread + i].rangeEnd.Set(&rangeStart);
		}
		


#ifdef WIN64
		DWORD thread_id;
		CreateThread(NULL, 0, _FindKeyGPU, (void*)(params + (nbCPUThread + i)), 0, &thread_id);
#else
		pthread_t thread_id;
		pthread_create(&thread_id, NULL, &_FindKeyGPU, (void*)(params + (nbCPUThread + i)));
#endif
	}

#ifndef WIN64
	setvbuf(stdout, NULL, _IONBF, 0);
#endif
	printf("\n");

	uint64_t lastCount = 0;
	uint64_t gpuCount = 0;
	uint64_t lastGPUCount = 0;

	// Key rate smoothing filter
#define FILTER_SIZE 8
	double lastkeyRate[FILTER_SIZE];
	double lastGpukeyRate[FILTER_SIZE];
	uint32_t filterPos = 0;

	double keyRate = 0.0;
	double gpuKeyRate = 0.0;
	char timeStr[256];

	memset(lastkeyRate, 0, sizeof(lastkeyRate));
	memset(lastGpukeyRate, 0, sizeof(lastkeyRate));

	// Wait that all threads have started
	while (!hasStarted(params)) {
		Timer::SleepMillis(500);
	}

	// Reset timer
	Timer::Init();
	t0 = Timer::get_tick();
	startTime = t0;
	Int p100;
	Int ICount;
	p100.SetInt32(100);
	double completedPerc = 0;
	uint64_t rKeyCount = 0;
	while (isAlive(params)) {

		int delay = 1000;
		while (isAlive(params) && delay > 0) {
			Timer::SleepMillis(500);
			delay -= 500;
		}

		gpuCount = getGPUCount();
		uint64_t count = getCPUCount() + gpuCount;
		ICount.SetInt64(count);
		int completedBits = ICount.GetBitLength();
		if (rKey <= 0) {
			completedPerc = CalcPercantage(ICount, rangeStart, rangeDiff2);
			//ICount.Mult(&p100);
			//ICount.Div(&this->rangeDiff2);
			//completedPerc = std::stoi(ICount.GetBase10());
		}
		minuty++;

		if (next > 0) {
			if (rKey < 1) {
				if (minuty > next * 55) {

					char* ctimeBuff;
					time_t now = time(NULL);
					ctimeBuff = ctime(&now);
					FILE* ptrFile = fopen("Rotor-Cuda_Continue.bat", "w+");
					fprintf(ptrFile, ":loop \n");
					fprintf(ptrFile, "%s\n", stroka.c_str());
					fprintf(ptrFile, "goto :loop \n");
					fprintf(ptrFile, "created: %s", ctimeBuff);
					fprintf(ptrFile, "%" PRIu64 "\n", count);
					fprintf(ptrFile, "To continue correctly, DO NOT change the parameters in this file! \n");
					fprintf(ptrFile, "If you no longer need the continuation, DELETE this file! \n");
					fclose(ptrFile);
					minuty = 0;
				}
			}
		}

		t1 = Timer::get_tick();
		keyRate = (double)(count - lastCount) / (t1 - t0);
		gpuKeyRate = (double)(gpuCount - lastGPUCount) / (t1 - t0);
		lastkeyRate[filterPos % FILTER_SIZE] = keyRate;
		lastGpukeyRate[filterPos % FILTER_SIZE] = gpuKeyRate;
		filterPos++;

		// KeyRate smoothing
		double avgKeyRate = 0.0;
		double avgGpuKeyRate = 0.0;
		uint32_t nbSample;
		for (nbSample = 0; (nbSample < FILTER_SIZE) && (nbSample < filterPos); nbSample++) {
			avgKeyRate += lastkeyRate[nbSample];
			avgGpuKeyRate += lastGpukeyRate[nbSample];
		}
		avgKeyRate /= (double)(nbSample);
		avgGpuKeyRate /= (double)(nbSample);

		zhdat++;

		unsigned long long int years88, days88, hours88, minutes88, seconds88;

		if (nbit2 > 0) {
			
			if (rKey < 1) {

				if (value777 > 1000000) {

					if (zhdat > 10) {
						double avgKeyRate2 = avgKeyRate * 1;
						rhex.Add(avgKeyRate2);
						double avgKeyRate5 = avgKeyRate * 1;
						unsigned long long int input88;
						unsigned long long int input55;
						unsigned long long int minnn;
						string streek77 = rangeDiffbar.GetBase10().c_str();
						std::istringstream iss(streek77);
						iss >> input55;
						minnn = input55 - count;
						input88 = minnn / avgKeyRate5;
						years88 = input88 / 60 / 60 / 24 / 365;
						days88 = (input88 / 60 / 60 / 24) % 365;
						hours88 = (input88 / 60 / 60) % 24;
						minutes88 = (input88 / 60) % 60;
						seconds88 = input88 % 60;
					}
				}
				else {
					double avgKeyRate2 = avgKeyRate * 1;
					rhex.Add(avgKeyRate2);
					double avgKeyRate5 = avgKeyRate * 1;
					unsigned long long int input88;
					unsigned long long int input55;
					unsigned long long int minnn;
					string streek77 = rangeDiffbar.GetBase10().c_str();
					std::istringstream iss(streek77);
					iss >> input55;
					minnn = input55 - count;
					input88 = minnn / avgKeyRate5;
					years88 = input88 / 60 / 60 / 24 / 365;
					days88 = (input88 / 60 / 60 / 24) % 365;
					hours88 = (input88 / 60 / 60) % 24;
					minutes88 = (input88 / 60) % 60;
					seconds88 = input88 % 60;
				}
			}
			else {

				double avgKeyRate2 = avgKeyRate * 1;
				double avgKeyRate3 = avgKeyRate2 / nbit2;
				rhex.Add(avgKeyRate3);

			}
		}
		else {

			if (rKey < 1) {

				if (value777 > 1000000) {

					if (zhdat > 10) {
						double avgKeyRate2 = avgKeyRate * 1;
						rhex.Add(avgKeyRate2);
						double avgKeyRate5 = avgKeyRate * 1;
						unsigned long long int input88;
						unsigned long long int input55;
						unsigned long long int minnn;
						string streek77 = rangeDiffbar.GetBase10().c_str();
						std::istringstream iss(streek77);
						iss >> input55;
						minnn = input55 - count;
						input88 = minnn / avgKeyRate5;
						years88 = input88 / 60 / 60 / 24 / 365;
						days88 = (input88 / 60 / 60 / 24) % 365;
						hours88 = (input88 / 60 / 60) % 24;
						minutes88 = (input88 / 60) % 60;
						seconds88 = input88 % 60;
					}
				}
				else {
					double avgKeyRate2 = avgKeyRate * 1;
					rhex.Add(avgKeyRate2);
					double avgKeyRate5 = avgKeyRate * 1;
					unsigned long long int input88;
					unsigned long long int input55;
					unsigned long long int minnn;
					string streek77 = rangeDiffbar.GetBase10().c_str();
					std::istringstream iss(streek77);
					iss >> input55;
					minnn = input55 - count;
					input88 = minnn / avgKeyRate5;
					years88 = input88 / 60 / 60 / 24 / 365;
					days88 = (input88 / 60 / 60 / 24) % 365;
					hours88 = (input88 / 60 / 60) % 24;
					minutes88 = (input88 / 60) % 60;
					seconds88 = input88 % 60;
				}
			}
			else {

				double avgKeyRate2 = avgKeyRate * 1;
				double avgKeyRate3 = avgKeyRate2 / gpucores;
				rhex.Add(avgKeyRate3);

			}
		}
		
		if (years88 > 300) {

			if (display > 0) {

				if (years88 > 0) {

					if (nbit2 < 1) {

						if (rKey > 0) {

							if (isAlive(params)) {

								if (avgGpuKeyRate > 1000000000) {
									memset(timeStr, '\0', 256);
									printf("\r  |%s| R : %llu | %s | F : %d | GPU: %.2f Gk/s | T: %s |  ",
										toTimeStr(t1, timeStr),
										rKeyCount,
										rhex.GetBase16().c_str(),
										nbFoundKey,
										avgGpuKeyRate / 1000000000.0,
										formatThousands(count).c_str());
								}
								else {
									memset(timeStr, '\0', 256);
									printf("\r  |%s| R : %llu | %s | F : %d | GPU: %.2f Mk/s | T: %s |  ",
										toTimeStr(t1, timeStr),
										rKeyCount,
										rhex.GetBase16().c_str(),
										nbFoundKey,
										avgGpuKeyRate / 1000000.0,
										formatThousands(count).c_str());
								}
							}
						}
						else {

							string skoka = "";
							if (avgGpuKeyRate > 1000000000) {

								if (isAlive(params)) {
									memset(timeStr, '\0', 256);
									printf("\r  [%s] [%s] [F: %d] [C: %lf %%] [GPU: %.2f Gk/s] [T: %s]  ",
										toTimeStr(t1, timeStr),
										rhex.GetBase16().c_str(),
										nbFoundKey,
										completedPerc,
										avgGpuKeyRate / 1000000000.0,
										formatThousands(count).c_str());
								}
							}
							else {

								if (isAlive(params)) {
									memset(timeStr, '\0', 256);
									printf("\r  [%s] [%s] [F: %d] [C: %lf %%] [GPU: %.2f Mk/s] [T: %s]  ",
										toTimeStr(t1, timeStr),
										rhex.GetBase16().c_str(),
										nbFoundKey,
										completedPerc,
										avgGpuKeyRate / 1000000.0,
										formatThousands(count).c_str());
								}
							}
						}
					}
					else {

						if (rKey > 0) {
							if (isAlive(params)) {

								if (avgGpuKeyRate > 1000000000) {
									memset(timeStr, '\0', 256);
									printf("\r  [%s] [R: %llu] [%s] [F: %d] [CPU %d: %.2f Gk/s] [T: %s]  ",
										toTimeStr(t1, timeStr),
										rKeyCount,
										rhex.GetBase16().c_str(),
										nbFoundKey,
										nbit2,
										avgKeyRate / 1000000000.0,
										formatThousands(count).c_str());
								}
								else {
									memset(timeStr, '\0', 256);
									printf("\r  [%s] [R: %llu] [%s] [F: %d] [CPU %d: %.2f Mk/s] [T: %s]  ",
										toTimeStr(t1, timeStr),
										rKeyCount,
										rhex.GetBase16().c_str(),
										nbFoundKey,
										nbit2,
										avgKeyRate / 1000000.0,
										formatThousands(count).c_str());
								}
							}
						}
						else {

							if (avgGpuKeyRate > 1000000000) {
								if (isAlive(params)) {
									memset(timeStr, '\0', 256);
									printf("\r  [%s] [%s] [F: %d] [C: %lf %%] [CPU %d: %.2f Gk/s] [T: %s]  ",
										toTimeStr(t1, timeStr),
										rhex.GetBase16().c_str(),
										nbFoundKey,
										completedPerc,
										nbit2,
										avgKeyRate / 1000000000.0,
										formatThousands(count).c_str());
								}
							}
							else {
								if (isAlive(params)) {
									memset(timeStr, '\0', 256);
									printf("\r  [%s] [%s] [F: %d] [C: %lf %%] [CPU %d: %.2f Mk/s] [T: %s]  ",
										toTimeStr(t1, timeStr),
										rhex.GetBase16().c_str(),
										nbFoundKey,
										completedPerc,
										nbit2,
										avgKeyRate / 1000000.0,
										formatThousands(count).c_str());
								}
							}
						}
					}
				}
				else {

					if (days88 > 0) {

						if (nbit2 < 1) {

							if (rKey > 0) {

								if (isAlive(params)) {

									if (avgGpuKeyRate > 1000000000) {
										memset(timeStr, '\0', 256);
										printf("\r  |%s| R : %llu | %s | F : %d | GPU: %.2f Gk/s | T: %s |  ",
											toTimeStr(t1, timeStr),
											rKeyCount,
											rhex.GetBase16().c_str(),
											nbFoundKey,
											avgGpuKeyRate / 1000000000.0,
											formatThousands(count).c_str());
									}
									else {
										memset(timeStr, '\0', 256);
										printf("\r  |%s| R : %llu | %s | F : %d | GPU: %.2f Mk/s | T: %s |  ",
											toTimeStr(t1, timeStr),
											rKeyCount,
											rhex.GetBase16().c_str(),
											nbFoundKey,
											avgGpuKeyRate / 1000000.0,
											formatThousands(count).c_str());
									}
								}
							}
							else {

								string skoka = "";
								if (avgGpuKeyRate > 1000000000) {

									if (isAlive(params)) {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [%s] [F: %d] [C: %lf %%] [GPU: %.2f Gk/s] [T: %s]  ",
											toTimeStr(t1, timeStr),
											rhex.GetBase16().c_str(),
											nbFoundKey,
											completedPerc,
											avgGpuKeyRate / 1000000000.0,
											formatThousands(count).c_str());
									}
								}
								else {

									if (isAlive(params)) {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [%s] [F: %d] [C: %lf %%] [GPU: %.2f Mk/s] [T: %s]  ",
											toTimeStr(t1, timeStr),
											rhex.GetBase16().c_str(),
											nbFoundKey,
											completedPerc,
											avgGpuKeyRate / 1000000.0,
											formatThousands(count).c_str());
									}
								}
							}
						}
						else {

							if (rKey > 0) {
								if (isAlive(params)) {

									if (avgGpuKeyRate > 1000000000) {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [R: %llu] [%s] [F: %d] [CPU %d: %.2f Gk/s] [T: %s]  ",
											toTimeStr(t1, timeStr),
											rKeyCount,
											rhex.GetBase16().c_str(),
											nbFoundKey,
											nbit2,
											avgKeyRate / 1000000000.0,
											formatThousands(count).c_str());
									}
									else {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [R: %llu] [%s] [F: %d] [CPU %d: %.2f Mk/s] [T: %s]  ",
											toTimeStr(t1, timeStr),
											rKeyCount,
											rhex.GetBase16().c_str(),
											nbFoundKey,
											nbit2,
											avgKeyRate / 1000000.0,
											formatThousands(count).c_str());
									}
								}
							}
							else {

								if (avgGpuKeyRate > 1000000000) {
									if (isAlive(params)) {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [%s] [F: %d] [C: %lf %%] [CPU %d: %.2f Gk/s] [T: %s]  ",
											toTimeStr(t1, timeStr),
											rhex.GetBase16().c_str(),
											nbFoundKey,
											completedPerc,
											nbit2,
											avgKeyRate / 1000000000.0,
											formatThousands(count).c_str());
									}
								}
								else {
									if (isAlive(params)) {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [%s] [F: %d] [C: %lf %%] [CPU %d: %.2f Mk/s] [T: %s]  ",
											toTimeStr(t1, timeStr),
											rhex.GetBase16().c_str(),
											nbFoundKey,
											completedPerc,
											nbit2,
											avgKeyRate / 1000000.0,
											formatThousands(count).c_str());
									}
								}
							}
						}
					}
					else {
						if (nbit2 < 1) {

							if (rKey > 0) {

								if (isAlive(params)) {

									if (avgGpuKeyRate > 1000000000) {
										memset(timeStr, '\0', 256);
										printf("\r  |%s| R : %llu | %s | F : %d | GPU: %.2f Gk/s | T: %s |  ",
											toTimeStr(t1, timeStr),
											rKeyCount,
											rhex.GetBase16().c_str(),
											nbFoundKey,
											avgGpuKeyRate / 1000000000.0,
											formatThousands(count).c_str());
									}
									else {
										memset(timeStr, '\0', 256);
										printf("\r  |%s| R : %llu | %s | F : %d | GPU: %.2f Mk/s | T: %s |  ",
											toTimeStr(t1, timeStr),
											rKeyCount,
											rhex.GetBase16().c_str(),
											nbFoundKey,
											avgGpuKeyRate / 1000000.0,
											formatThousands(count).c_str());
									}
								}
							}
							else {

								string skoka = "";
								if (avgGpuKeyRate > 1000000000) {

									if (isAlive(params)) {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [%s] [F: %d] [C: %lf %%] [GPU: %.2f Gk/s] [T: %s]  ",
											toTimeStr(t1, timeStr),
											rhex.GetBase16().c_str(),
											nbFoundKey,
											hours88,
											minutes88,
											seconds88,
											completedPerc,
											avgGpuKeyRate / 1000000000.0,
											formatThousands(count).c_str());
									}
								}
								else {

									if (isAlive(params)) {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [%s] [F: %d] [C: %lf %%] [GPU: %.2f Mk/s] [T: %s]  ",
											toTimeStr(t1, timeStr),
											rhex.GetBase16().c_str(),
											nbFoundKey,
											completedPerc,
											avgGpuKeyRate / 1000000.0,
											formatThousands(count).c_str());
									}
								}
							}
						}
						else {

							if (rKey > 0) {
								if (isAlive(params)) {

									if (avgGpuKeyRate > 1000000000) {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [R: %llu] [%s] [F: %d] [CPU %d: %.2f Gk/s] [T: %s]    ",
											toTimeStr(t1, timeStr),
											rKeyCount,
											rhex.GetBase16().c_str(),
											nbFoundKey,
											nbit2,
											avgKeyRate / 1000000000.0,
											formatThousands(count).c_str());
									}
									else {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [R: %llu] [%s] [F: %d] [CPU %d: %.2f Mk/s] [T: %s]    ",
											toTimeStr(t1, timeStr),
											rKeyCount,
											rhex.GetBase16().c_str(),
											nbFoundKey,
											nbit2,
											avgKeyRate / 1000000.0,
											formatThousands(count).c_str());
									}
								}
							}
							else {

								if (avgGpuKeyRate > 1000000000) {
									if (isAlive(params)) {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [%s] [F: %d] [C: %lf %%] [CPU %d: %.2f Gk/s] [T: %s]  ",
											toTimeStr(t1, timeStr),
											rhex.GetBase16().c_str(),
											nbFoundKey,
											completedPerc,
											nbit2,
											avgKeyRate / 1000000000.0,
											formatThousands(count).c_str());
									}
								}
								else {
									if (isAlive(params)) {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [%s] [F: %d] [C: %lf %%] [CPU %d: %.2f Mk/s] [T: %s]  ",
											toTimeStr(t1, timeStr),
											rhex.GetBase16().c_str(),
											nbFoundKey,
											completedPerc,
											nbit2,
											avgKeyRate / 1000000.0,
											formatThousands(count).c_str());
									}
								}
							}
						}
					}
				}
			}
			else {

				if (years88 > 0) {

					if (nbit2 < 1) {

						if (rKey > 0) {

							if (isAlive(params)) {

								if (avgGpuKeyRate > 1000000000) {
									memset(timeStr, '\0', 256);
									printf("\r  [%s] [R: %llu] [F: %d] [GPU: %.2f Gk/s] [T: %s]    ",
										toTimeStr(t1, timeStr),
										rKeyCount,
										nbFoundKey,
										avgGpuKeyRate / 1000000000.0,
										formatThousands(count).c_str());
								}
								else {
									memset(timeStr, '\0', 256);
									printf("\r  [%s] [R: %llu] [F: %d] [GPU: %.2f Mk/s] [T: %s]    ",
										toTimeStr(t1, timeStr),
										rKeyCount,
										nbFoundKey,
										avgGpuKeyRate / 1000000.0,
										formatThousands(count).c_str());
								}
							}
						}
						else {

							string skoka = "";
							if (avgGpuKeyRate > 1000000000) {

								if (isAlive(params)) {
									memset(timeStr, '\0', 256);
									printf("\r  [%s] [F: %d] [C: %lf %%] [GPU: %.2f Gk/s] [T: %s]  ",
										toTimeStr(t1, timeStr),
										nbFoundKey,
										completedPerc,
										avgGpuKeyRate / 1000000000.0,
										formatThousands(count).c_str());
								}
							}
							else {

								if (isAlive(params)) {
									memset(timeStr, '\0', 256);
									printf("\r  [%s] [F: %d] [C: %lf %%] [GPU: %.2f Mk/s] [T: %s]  ",
										toTimeStr(t1, timeStr),
										nbFoundKey,
										completedPerc,
										avgGpuKeyRate / 1000000.0,
										formatThousands(count).c_str());
								}
							}
						}
					}
					else {

						if (rKey > 0) {
							if (isAlive(params)) {

								if (avgGpuKeyRate > 1000000000) {
									memset(timeStr, '\0', 256);
									printf("\r  [%s] [R: %llu] [F: %d] [CPU %d: %.2f Gk/s] [T: %s]   ",
										toTimeStr(t1, timeStr),
										rKeyCount,
										nbFoundKey,
										nbit2,
										avgKeyRate / 1000000000.0,
										formatThousands(count).c_str());
								}
								else {
									memset(timeStr, '\0', 256);
									printf("\r  [%s] [R: %llu] [F: %d] [CPU %d: %.2f Mk/s] [T: %s]   ",
										toTimeStr(t1, timeStr),
										rKeyCount,
										nbFoundKey,
										nbit2,
										avgKeyRate / 1000000.0,
										formatThousands(count).c_str());
								}
							}
						}
						else {

							if (avgGpuKeyRate > 1000000000) {
								if (isAlive(params)) {
									memset(timeStr, '\0', 256);
									printf("\r  [%s] [F: %d] [C: %lf %%] [CPU %d: %.2f Gk/s] [T: %s]  ",
										toTimeStr(t1, timeStr),
										nbFoundKey,
										completedPerc,
										nbit2,
										avgKeyRate / 1000000000.0,
										formatThousands(count).c_str());
								}
							}
							else {
								if (isAlive(params)) {
									memset(timeStr, '\0', 256);
									printf("\r  [%s] [F: %d] [C: %lf %%] [CPU %d: %.2f Mk/s] [T: %s]  ",
										toTimeStr(t1, timeStr),
										nbFoundKey,
										completedPerc,
										nbit2,
										avgKeyRate / 1000000.0,
										formatThousands(count).c_str());
								}
							}
						}
					}
				}
				else {

					if (days88 > 0) {

						if (nbit2 < 1) {

							if (rKey > 0) {

								if (isAlive(params)) {

									if (avgGpuKeyRate > 1000000000) {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [R: %llu] [F: %d] [GPU: %.2f Gk/s] [T: %s]    ",
											toTimeStr(t1, timeStr),
											rKeyCount,
											nbFoundKey,
											avgGpuKeyRate / 1000000000.0,
											formatThousands(count).c_str());
									}
									else {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [R: %llu] [F: %d] [GPU: %.2f Mk/s] [T: %s]    ",
											toTimeStr(t1, timeStr),
											rKeyCount,
											nbFoundKey,
											avgGpuKeyRate / 1000000.0,
											formatThousands(count).c_str());
									}
								}
							}
							else {

								string skoka = "";
								if (avgGpuKeyRate > 1000000000) {

									if (isAlive(params)) {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [F: %d] [C: %lf %%] [GPU: %.2f Gk/s] [T: %s]  ",
											toTimeStr(t1, timeStr),
											nbFoundKey,
											completedPerc,
											avgGpuKeyRate / 1000000000.0,
											formatThousands(count).c_str());
									}
								}
								else {

									if (isAlive(params)) {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [F: %d] [C: %lf %%] [GPU: %.2f Mk/s] [T: %s]   ",
											toTimeStr(t1, timeStr),
											nbFoundKey,
											completedPerc,
											avgGpuKeyRate / 1000000.0,
											formatThousands(count).c_str());
									}
								}
							}
						}
						else {

							if (rKey > 0) {
								if (isAlive(params)) {

									if (avgGpuKeyRate > 1000000000) {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [R: %llu] [F: %d] [CPU %d: %.2f Gk/s] [T: %s]    ",
											toTimeStr(t1, timeStr),
											rKeyCount,
											nbFoundKey,
											nbit2,
											avgKeyRate / 1000000000.0,
											formatThousands(count).c_str());
									}
									else {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [R: %llu] [F: %d] [CPU %d: %.2f Mk/s] [T: %s]    ",
											toTimeStr(t1, timeStr),
											rKeyCount,
											nbFoundKey,
											nbit2,
											avgKeyRate / 1000000.0,
											formatThousands(count).c_str());
									}
								}
							}
							else {

								if (avgGpuKeyRate > 1000000000) {
									if (isAlive(params)) {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [F: %d] [C: %lf %%] [CPU %d: %.2f Gk/s] [T: %s]   ",
											toTimeStr(t1, timeStr),
											nbFoundKey,
											completedPerc,
											nbit2,
											avgKeyRate / 1000000000.0,
											formatThousands(count).c_str());
									}
								}
								else {
									if (isAlive(params)) {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [F: %d] [C: %lf %%] [CPU %d: %.2f Mk/s] [T: %s]   ",
											toTimeStr(t1, timeStr),
											nbFoundKey,
											completedPerc,
											nbit2,
											avgKeyRate / 1000000.0,
											formatThousands(count).c_str());
									}
								}
							}
						}
					}
					else {
						if (nbit2 < 1) {

							if (rKey > 0) {

								if (isAlive(params)) {

									if (avgGpuKeyRate > 1000000000) {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [R: %llu] [F: %d] [GPU: %.2f Gk/s] [T: %s]    ",
											toTimeStr(t1, timeStr),
											rKeyCount,
											nbFoundKey,
											avgGpuKeyRate / 1000000000.0,
											formatThousands(count).c_str());
									}
									else {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [R: %llu] [F: %d] [GPU: %.2f Mk/s] [T: %s]    ",
											toTimeStr(t1, timeStr),
											rKeyCount,
											nbFoundKey,
											avgGpuKeyRate / 1000000.0,
											formatThousands(count).c_str());
									}
								}
							}
							else {

								string skoka = "";
								if (avgGpuKeyRate > 1000000000) {

									if (isAlive(params)) {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [F: %d] [C: %lf %%] [GPU: %.2f Gk/s] [T: %s]   ",
											toTimeStr(t1, timeStr),
											nbFoundKey,
											completedPerc,
											avgGpuKeyRate / 1000000000.0,
											formatThousands(count).c_str());
									}
								}
								else {

									if (isAlive(params)) {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [F: %d] [C: %lf %%] [GPU: %.2f Mk/s] [T: %s]   ",
											toTimeStr(t1, timeStr),
											nbFoundKey,
											completedPerc,
											avgGpuKeyRate / 1000000.0,
											formatThousands(count).c_str());
									}
								}
							}
						}
						else {

							if (rKey > 0) {
								if (isAlive(params)) {

									if (avgGpuKeyRate > 1000000000) {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [R: %llu] [F: %d] [CPU %d: %.2f Gk/s] [T: %s]    ",
											toTimeStr(t1, timeStr),
											rKeyCount,
											nbFoundKey,
											nbit2,
											avgKeyRate / 1000000000.0,
											formatThousands(count).c_str());
									}
									else {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [R: %llu] [F: %d] [CPU %d: %.2f Mk/s] [T: %s]    ",
											toTimeStr(t1, timeStr),
											rKeyCount,
											nbFoundKey,
											nbit2,
											avgKeyRate / 1000000.0,
											formatThousands(count).c_str());
									}
								}
							}
							else {

								if (avgGpuKeyRate > 1000000000) {
									if (isAlive(params)) {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [F: %d] [C: %lf %%] [CPU %d: %.2f Gk/s] [T: %s]   ",
											toTimeStr(t1, timeStr),
											nbFoundKey,
											completedPerc,
											nbit2,
											avgKeyRate / 1000000000.0,
											formatThousands(count).c_str());
									}
								}
								else {
									if (isAlive(params)) {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [F: %d] [C: %lf %%] [CPU %d: %.2f Mk/s] [T: %s]   ",
											toTimeStr(t1, timeStr),
											nbFoundKey,
											completedPerc,
											nbit2,
											avgKeyRate / 1000000.0,
											formatThousands(count).c_str());
									}
								}
							}
						}
					}
				}
			}

		}
		else {
			if (display > 0) {

				if (years88 > 0) {

					if (nbit2 < 1) {

						if (rKey > 0) {

							if (isAlive(params)) {

								if (avgGpuKeyRate > 1000000000) {
									memset(timeStr, '\0', 256);
									printf("\r  [%s] [R: %llu] [%s] [F: %d] [GPU: %.2f Gk/s] [T: %s]   ",
										toTimeStr(t1, timeStr),
										rKeyCount,
										rhex.GetBase16().c_str(),
										nbFoundKey,
										avgGpuKeyRate / 1000000000.0,
										formatThousands(count).c_str());
								}
								else {
									memset(timeStr, '\0', 256);
									printf("\r  [%s] [R: %llu] [%s] [F: %d] [GPU: %.2f Mk/s] [T: %s]   ",
										toTimeStr(t1, timeStr),
										rKeyCount,
										rhex.GetBase16().c_str(),
										nbFoundKey,
										avgGpuKeyRate / 1000000.0,
										formatThousands(count).c_str());
								}
							}
						}
						else {

							string skoka = "";
							if (avgGpuKeyRate > 1000000000) {

								if (isAlive(params)) {
									memset(timeStr, '\0', 256);
									printf("\r  [%s] [%s] [F: %d] [Y:%03llu D:%03llu] [C: %lf %%] [GPU: %.2f Gk/s] [T: %s]  ",
										toTimeStr(t1, timeStr),
										rhex.GetBase16().c_str(),
										nbFoundKey,
										years88,
										days88,
										completedPerc,
										avgGpuKeyRate / 1000000000.0,
										formatThousands(count).c_str());
								}
							}
							else {

								if (isAlive(params)) {
									memset(timeStr, '\0', 256);
									printf("\r  [%s] [%s] [F: %d] [Y:%03llu D:%03llu] [C: %lf %%] [GPU: %.2f Mk/s] [T: %s]  ",
										toTimeStr(t1, timeStr),
										rhex.GetBase16().c_str(),
										nbFoundKey,
										years88,
										days88,
										completedPerc,
										avgGpuKeyRate / 1000000.0,
										formatThousands(count).c_str());
								}
							}
						}
					}
					else {

						if (rKey > 0) {
							if (isAlive(params)) {

								if (avgGpuKeyRate > 1000000000) {
									memset(timeStr, '\0', 256);
									printf("\r  [%s] [R: %llu] [%s] [F: %d] [CPU %d: %.2f Gk/s] [T: %s]  ",
										toTimeStr(t1, timeStr),
										rKeyCount,
										rhex.GetBase16().c_str(),
										nbFoundKey,
										nbit2,
										avgKeyRate / 1000000000.0,
										formatThousands(count).c_str());
								}
								else {
									memset(timeStr, '\0', 256);
									printf("\r  [%s] [R: %llu] [%s] [F: %d] [CPU %d: %.2f Mk/s] [T: %s]  ",
										toTimeStr(t1, timeStr),
										rKeyCount,
										rhex.GetBase16().c_str(),
										nbFoundKey,
										nbit2,
										avgKeyRate / 1000000.0,
										formatThousands(count).c_str());
								}
							}
						}
						else {

							if (avgGpuKeyRate > 1000000000) {
								if (isAlive(params)) {
									memset(timeStr, '\0', 256);
									printf("\r  [%s] [%s] [F: %d] [Y:%03llu D:%03llu] [C: %lf %%] [CPU %d: %.2f Gk/s] [T: %s]  ",
										toTimeStr(t1, timeStr),
										rhex.GetBase16().c_str(),
										nbFoundKey,
										years88,
										days88,
										completedPerc,
										nbit2,
										avgKeyRate / 1000000000.0,
										formatThousands(count).c_str());
								}
							}
							else {
								if (isAlive(params)) {
									memset(timeStr, '\0', 256);
									printf("\r  [%s] [%s] [F: %d] [Y:%03llu D:%03llu] [C: %lf %%] [CPU %d: %.2f Mk/s] [T: %s]  ",
										toTimeStr(t1, timeStr),
										rhex.GetBase16().c_str(),
										nbFoundKey,
										years88,
										days88,
										completedPerc,
										nbit2,
										avgKeyRate / 1000000.0,
										formatThousands(count).c_str());
								}
							}
						}
					}
				}
				else {

					if (days88 > 0) {

						if (nbit2 < 1) {

							if (rKey > 0) {

								if (isAlive(params)) {

									if (avgGpuKeyRate > 1000000000) {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [R: %llu] [%s] [F: %d] [GPU: %.2f Gk/s] [T: %s]  ",
											toTimeStr(t1, timeStr),
											rKeyCount,
											rhex.GetBase16().c_str(),
											nbFoundKey,
											avgGpuKeyRate / 1000000000.0,
											formatThousands(count).c_str());
									}
									else {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [R: %llu] [%s] [F: %d] [GPU: %.2f Mk/s] [T: %s]  ",
											toTimeStr(t1, timeStr),
											rKeyCount,
											rhex.GetBase16().c_str(),
											nbFoundKey,
											avgGpuKeyRate / 1000000.0,
											formatThousands(count).c_str());
									}
								}
							}
							else {

								string skoka = "";
								if (avgGpuKeyRate > 1000000000) {

									if (isAlive(params)) {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [%s] [F: %d] [D:%03llu %02llu:%02llu:%02llu] [C: %lf %%] [GPU: %.2f Gk/s] [T: %s]  ",
											toTimeStr(t1, timeStr),
											rhex.GetBase16().c_str(),
											nbFoundKey,
											days88,
											hours88,
											minutes88,
											seconds88,
											completedPerc,
											avgGpuKeyRate / 1000000000.0,
											formatThousands(count).c_str());
									}
								}
								else {

									if (isAlive(params)) {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [%s] [F: %d] [D:%03llu %02llu:%02llu:%02llu] [C: %lf %%] [GPU: %.2f Mk/s] [T: %s]  ",
											toTimeStr(t1, timeStr),
											rhex.GetBase16().c_str(),
											nbFoundKey,
											days88,
											hours88,
											minutes88,
											seconds88,
											completedPerc,
											avgGpuKeyRate / 1000000.0,
											formatThousands(count).c_str());
									}
								}
							}
						}
						else {

							if (rKey > 0) {
								if (isAlive(params)) {

									if (avgGpuKeyRate > 1000000000) {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [R: %llu] [%s] [F: %d] [CPU %d: %.2f Gk/s] [T: %s]  ",
											toTimeStr(t1, timeStr),
											rKeyCount,
											rhex.GetBase16().c_str(),
											nbFoundKey,
											nbit2,
											avgKeyRate / 1000000000.0,
											formatThousands(count).c_str());
									}
									else {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [R: %llu] [%s] [F: %d] [CPU %d: %.2f Mk/s] [T: %s]  ",
											toTimeStr(t1, timeStr),
											rKeyCount,
											rhex.GetBase16().c_str(),
											nbFoundKey,
											nbit2,
											avgKeyRate / 1000000.0,
											formatThousands(count).c_str());
									}
								}
							}
							else {

								if (avgGpuKeyRate > 1000000000) {
									if (isAlive(params)) {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [%s] [F: %d] [D:%03llu %02llu:%02llu:%02llu] [C: %lf %%] [CPU %d: %.2f Gk/s] [T: %s]  ",
											toTimeStr(t1, timeStr),
											rhex.GetBase16().c_str(),
											nbFoundKey,
											days88,
											hours88,
											minutes88,
											seconds88,
											completedPerc,
											nbit2,
											avgKeyRate / 1000000000.0,
											formatThousands(count).c_str());
									}
								}
								else {
									if (isAlive(params)) {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [%s] [F: %d] [D:%03llu %02llu:%02llu:%02llu] [C: %lf %%] [CPU %d: %.2f Mk/s] [T: %s]  ",
											toTimeStr(t1, timeStr),
											rhex.GetBase16().c_str(),
											nbFoundKey,
											days88,
											hours88,
											minutes88,
											seconds88,
											completedPerc,
											nbit2,
											avgKeyRate / 1000000.0,
											formatThousands(count).c_str());
									}
								}
							}
						}
					}
					else {
						if (nbit2 < 1) {

							if (rKey > 0) {

								if (isAlive(params)) {

									if (avgGpuKeyRate > 1000000000) {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [R: %llu] [%s] [F: %d] [GPU: %.2f Gk/s] [T: %s]  ",
											toTimeStr(t1, timeStr),
											rKeyCount,
											rhex.GetBase16().c_str(),
											nbFoundKey,
											avgGpuKeyRate / 1000000000.0,
											formatThousands(count).c_str());
									}
									else {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [R: %llu] [%s] [F: %d] [GPU: %.2f Mk/s] [T: %s]  ",
											toTimeStr(t1, timeStr),
											rKeyCount,
											rhex.GetBase16().c_str(),
											nbFoundKey,
											avgGpuKeyRate / 1000000.0,
											formatThousands(count).c_str());
									}
								}
							}
							else {

								string skoka = "";
								if (avgGpuKeyRate > 1000000000) {

									if (isAlive(params)) {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [%s] [F: %d] [%02llu:%02llu:%02llu] [C: %lf %%] [GPU: %.2f Gk/s] [T: %s]  ",
											toTimeStr(t1, timeStr),
											rhex.GetBase16().c_str(),
											nbFoundKey,
											hours88,
											minutes88,
											seconds88,
											completedPerc,
											avgGpuKeyRate / 1000000000.0,
											formatThousands(count).c_str());
									}
								}
								else {

									if (isAlive(params)) {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [%s] [F: %d] [%02llu:%02llu:%02llu] [C: %lf %%] [GPU: %.2f Mk/s] [T: %s]  ",
											toTimeStr(t1, timeStr),
											rhex.GetBase16().c_str(),
											nbFoundKey,
											hours88,
											minutes88,
											seconds88,
											completedPerc,
											avgGpuKeyRate / 1000000.0,
											formatThousands(count).c_str());
									}
								}
							}
						}
						else {

							if (rKey > 0) {
								if (isAlive(params)) {

									if (avgGpuKeyRate > 1000000000) {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [R: %llu] [%s] [F: %d] [CPU %d: %.2f Gk/s] [T: %s]    ",
											toTimeStr(t1, timeStr),
											rKeyCount,
											rhex.GetBase16().c_str(),
											nbFoundKey,
											nbit2,
											avgKeyRate / 1000000000.0,
											formatThousands(count).c_str());
									}
									else {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [R: %llu] [%s] [F: %d] [CPU %d: %.2f Mk/s] [T: %s]    ",
											toTimeStr(t1, timeStr),
											rKeyCount,
											rhex.GetBase16().c_str(),
											nbFoundKey,
											nbit2,
											avgKeyRate / 1000000.0,
											formatThousands(count).c_str());
									}
								}
							}
							else {

								if (avgGpuKeyRate > 1000000000) {
									if (isAlive(params)) {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [%s] [F: %d] [%02llu:%02llu:%02llu] [C: %lf %%] [CPU %d: %.2f Gk/s] [T: %s]  ",
											toTimeStr(t1, timeStr),
											rhex.GetBase16().c_str(),
											nbFoundKey,
											hours88,
											minutes88,
											seconds88,
											completedPerc,
											nbit2,
											avgKeyRate / 1000000000.0,
											formatThousands(count).c_str());
									}
								}
								else {
									if (isAlive(params)) {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [%s] [F: %d] [%02llu:%02llu:%02llu] [C: %lf %%] [CPU %d: %.2f Mk/s] [T: %s]  ",
											toTimeStr(t1, timeStr),
											rhex.GetBase16().c_str(),
											nbFoundKey,
											hours88,
											minutes88,
											seconds88,
											completedPerc,
											nbit2,
											avgKeyRate / 1000000.0,
											formatThousands(count).c_str());
									}
								}
							}
						}
					}
				}
			}
			else {

				if (years88 > 0) {

					if (nbit2 < 1) {

						if (rKey > 0) {

							if (isAlive(params)) {

								if (avgGpuKeyRate > 1000000000) {
									memset(timeStr, '\0', 256);
									printf("\r  [%s] [R: %llu] [F: %d] [GPU: %.2f Gk/s] [T: %s]    ",
										toTimeStr(t1, timeStr),
										rKeyCount,
										nbFoundKey,
										avgGpuKeyRate / 1000000000.0,
										formatThousands(count).c_str());
								}
								else {
									memset(timeStr, '\0', 256);
									printf("\r  [%s] [R: %llu] [F: %d] [GPU: %.2f Mk/s] [T: %s]    ",
										toTimeStr(t1, timeStr),
										rKeyCount,
										nbFoundKey,
										avgGpuKeyRate / 1000000.0,
										formatThousands(count).c_str());
								}
							}
						}
						else {

							string skoka = "";
							if (avgGpuKeyRate > 1000000000) {

								if (isAlive(params)) {
									memset(timeStr, '\0', 256);
									printf("\r  [%s] [F: %d] [Y:%03llu D:%03llu] [C: %lf %%] [GPU: %.2f Gk/s] [T: %s]  ",
										toTimeStr(t1, timeStr),
										nbFoundKey,
										years88,
										days88,
										completedPerc,
										avgGpuKeyRate / 1000000000.0,
										formatThousands(count).c_str());
								}
							}
							else {

								if (isAlive(params)) {
									memset(timeStr, '\0', 256);
									printf("\r  [%s] [F: %d] [Y:%03llu D:%03llu] [C: %lf %%] [GPU: %.2f Mk/s] [T: %s]  ",
										toTimeStr(t1, timeStr),
										nbFoundKey,
										years88,
										days88,
										completedPerc,
										avgGpuKeyRate / 1000000.0,
										formatThousands(count).c_str());
								}
							}
						}
					}
					else {

						if (rKey > 0) {
							if (isAlive(params)) {

								if (avgGpuKeyRate > 1000000000) {
									memset(timeStr, '\0', 256);
									printf("\r  [%s] [R: %llu] [F: %d] [CPU %d: %.2f Gk/s] [T: %s]   ",
										toTimeStr(t1, timeStr),
										rKeyCount,
										nbFoundKey,
										nbit2,
										avgKeyRate / 1000000000.0,
										formatThousands(count).c_str());
								}
								else {
									memset(timeStr, '\0', 256);
									printf("\r  [%s] [R: %llu] [F: %d] [CPU %d: %.2f Mk/s] [T: %s]   ",
										toTimeStr(t1, timeStr),
										rKeyCount,
										nbFoundKey,
										nbit2,
										avgKeyRate / 1000000.0,
										formatThousands(count).c_str());
								}
							}
						}
						else {

							if (avgGpuKeyRate > 1000000000) {
								if (isAlive(params)) {
									memset(timeStr, '\0', 256);
									printf("\r  [%s] [F: %d] [Y:%03llu D:%03llu] [C: %lf %%] [CPU %d: %.2f Gk/s] [T: %s]  ",
										toTimeStr(t1, timeStr),
										nbFoundKey,
										years88,
										days88,
										completedPerc,
										nbit2,
										avgKeyRate / 1000000000.0,
										formatThousands(count).c_str());
								}
							}
							else {
								if (isAlive(params)) {
									memset(timeStr, '\0', 256);
									printf("\r  [%s] [F: %d] [Y:%03llu D:%03llu] [C: %lf %%] [CPU %d: %.2f Mk/s] [T: %s]  ",
										toTimeStr(t1, timeStr),
										nbFoundKey,
										years88,
										days88,
										completedPerc,
										nbit2,
										avgKeyRate / 1000000.0,
										formatThousands(count).c_str());
								}
							}
						}
					}
				}
				else {

					if (days88 > 0) {

						if (nbit2 < 1) {

							if (rKey > 0) {

								if (isAlive(params)) {

									if (avgGpuKeyRate > 1000000000) {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [R: %llu] [F: %d] [GPU: %.2f Gk/s] [T: %s]    ",
											toTimeStr(t1, timeStr),
											rKeyCount,
											nbFoundKey,
											avgGpuKeyRate / 1000000000.0,
											formatThousands(count).c_str());
									}
									else {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [R: %llu] [F: %d] [GPU: %.2f Mk/s] [T: %s]    ",
											toTimeStr(t1, timeStr),
											rKeyCount,
											nbFoundKey,
											avgGpuKeyRate / 1000000.0,
											formatThousands(count).c_str());
									}
								}
							}
							else {

								string skoka = "";
								if (avgGpuKeyRate > 1000000000) {

									if (isAlive(params)) {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [F: %d] [D:%03llu %02llu:%02llu:%02llu] [C: %lf %%] [GPU: %.2f Gk/s] [T: %s]  ",
											toTimeStr(t1, timeStr),
											nbFoundKey,
											days88,
											hours88,
											minutes88,
											seconds88,
											completedPerc,
											avgGpuKeyRate / 1000000000.0,
											formatThousands(count).c_str());
									}
								}
								else {

									if (isAlive(params)) {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [F: %d] [D:%03llu %02llu:%02llu:%02llu] [C: %lf %%] [GPU: %.2f Mk/s] [T: %s]   ",
											toTimeStr(t1, timeStr),
											nbFoundKey,
											days88,
											hours88,
											minutes88,
											seconds88,
											completedPerc,
											avgGpuKeyRate / 1000000.0,
											formatThousands(count).c_str());
									}
								}
							}
						}
						else {

							if (rKey > 0) {
								if (isAlive(params)) {

									if (avgGpuKeyRate > 1000000000) {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [R: %llu] [F: %d] [CPU %d: %.2f Gk/s] [T: %s]    ",
											toTimeStr(t1, timeStr),
											rKeyCount,
											nbFoundKey,
											nbit2,
											avgKeyRate / 1000000000.0,
											formatThousands(count).c_str());
									}
									else {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [R: %llu] [F: %d] [CPU %d: %.2f Mk/s] [T: %s]    ",
											toTimeStr(t1, timeStr),
											rKeyCount,
											nbFoundKey,
											nbit2,
											avgKeyRate / 1000000.0,
											formatThousands(count).c_str());
									}
								}
							}
							else {

								if (avgGpuKeyRate > 1000000000) {
									if (isAlive(params)) {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [F: %d] [D:%03llu %02llu:%02llu:%02llu] [C: %lf %%] [CPU %d: %.2f Gk/s] [T: %s]   ",
											toTimeStr(t1, timeStr),
											nbFoundKey,
											days88,
											hours88,
											minutes88,
											seconds88,
											completedPerc,
											nbit2,
											avgKeyRate / 1000000000.0,
											formatThousands(count).c_str());
									}
								}
								else {
									if (isAlive(params)) {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [F: %d] [D:%03llu %02llu:%02llu:%02llu] [C: %lf %%] [CPU %d: %.2f Mk/s] [T: %s]   ",
											toTimeStr(t1, timeStr),
											nbFoundKey,
											days88,
											hours88,
											minutes88,
											seconds88,
											completedPerc,
											nbit2,
											avgKeyRate / 1000000.0,
											formatThousands(count).c_str());
									}
								}
							}
						}
					}
					else {
						if (nbit2 < 1) {

							if (rKey > 0) {

								if (isAlive(params)) {

									if (avgGpuKeyRate > 1000000000) {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [R: %llu] [F: %d] [GPU: %.2f Gk/s] [T: %s]    ",
											toTimeStr(t1, timeStr),
											rKeyCount,
											nbFoundKey,
											avgGpuKeyRate / 1000000000.0,
											formatThousands(count).c_str());
									}
									else {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [R: %llu] [F: %d] [GPU: %.2f Mk/s] [T: %s]    ",
											toTimeStr(t1, timeStr),
											rKeyCount,
											nbFoundKey,
											avgGpuKeyRate / 1000000.0,
											formatThousands(count).c_str());
									}
								}
							}
							else {

								string skoka = "";
								if (avgGpuKeyRate > 1000000000) {

									if (isAlive(params)) {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [F: %d] [%02llu:%02llu:%02llu] [C: %lf %%] [GPU: %.2f Gk/s] [T: %s]   ",
											toTimeStr(t1, timeStr),
											nbFoundKey,
											hours88,
											minutes88,
											seconds88,
											completedPerc,
											avgGpuKeyRate / 1000000000.0,
											formatThousands(count).c_str());
									}
								}
								else {

									if (isAlive(params)) {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [F: %d] [%02llu:%02llu:%02llu] [C: %lf %%] [GPU: %.2f Mk/s] [T: %s]   ",
											toTimeStr(t1, timeStr),
											nbFoundKey,
											hours88,
											minutes88,
											seconds88,
											completedPerc,
											avgGpuKeyRate / 1000000.0,
											formatThousands(count).c_str());
									}
								}
							}
						}
						else {

							if (rKey > 0) {
								if (isAlive(params)) {

									if (avgGpuKeyRate > 1000000000) {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [R: %llu] [F: %d] [CPU %d: %.2f Gk/s] [T: %s]    ",
											toTimeStr(t1, timeStr),
											rKeyCount,
											nbFoundKey,
											nbit2,
											avgKeyRate / 1000000000.0,
											formatThousands(count).c_str());
									}
									else {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [R: %llu] [F: %d] [CPU %d: %.2f Mk/s] [T: %s]    ",
											toTimeStr(t1, timeStr),
											rKeyCount,
											nbFoundKey,
											nbit2,
											avgKeyRate / 1000000.0,
											formatThousands(count).c_str());
									}
								}
							}
							else {

								if (avgGpuKeyRate > 1000000000) {
									if (isAlive(params)) {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [F: %d] [%02llu:%02llu:%02llu] [C: %lf %%] [CPU %d: %.2f Gk/s] [T: %s]  ",
											toTimeStr(t1, timeStr),
											nbFoundKey,
											hours88,
											minutes88,
											seconds88,
											completedPerc,
											nbit2,
											avgKeyRate / 1000000000.0,
											formatThousands(count).c_str());
									}
								}
								else {
									if (isAlive(params)) {
										memset(timeStr, '\0', 256);
										printf("\r  [%s] [F: %d] [%02llu:%02llu:%02llu] [C: %lf %%] [CPU %d: %.2f Mk/s] [T: %s]  ",
											toTimeStr(t1, timeStr),
											nbFoundKey,
											hours88,
											minutes88,
											seconds88,
											completedPerc,
											nbit2,
											avgKeyRate / 1000000.0,
											formatThousands(count).c_str());
									}
								}
							}
						}
					}
				}
			}
		}
		
		if (rKey > 0) {
			if ((count - lastrKey) > (1000000000 * rKey)) {
				// rKey request
				rKeyRequest(params);
				lastrKey = count;
				rKeyCount++;
				rKeyCount2 += rKeyCount;
			}
		}

		lastCount = count;
		lastGPUCount = gpuCount;
		t0 = t1;
		if (should_exit || nbFoundKey >= targetCounter || completedPerc > 100.5)
			endOfSearch = true;
	}

	free(params);

	}

// ----------------------------------------------------------------------------

std::string Rotor::GetHex(std::vector<unsigned char> &buffer)
{
	std::string ret;

	char tmp[128];
	for (int i = 0; i < (int)buffer.size(); i++) {
		sprintf(tmp, "%02X", buffer[i]);
		ret.append(tmp);
	}
	return ret;
}

// ----------------------------------------------------------------------------
// ----------------------------------------------------------------------------
// ----------------------------------------------------------------------------

int Rotor::CheckBloomBinary(const uint8_t * _xx, uint32_t K_LENGTH)
{
	if (bloom->check(_xx, K_LENGTH) > 0) {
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
			rcmp = memcmp(_xx, temp_read, K_LENGTH);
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
	return 0;
}

// ----------------------------------------------------------------------------

bool Rotor::MatchHash(uint32_t * _h)
{
	if (_h[0] == hash160Keccak[0] &&
		_h[1] == hash160Keccak[1] &&
		_h[2] == hash160Keccak[2] &&
		_h[3] == hash160Keccak[3] &&
		_h[4] == hash160Keccak[4]) {
		return true;
	}
	else {
		return false;
	}
}

// ----------------------------------------------------------------------------

bool Rotor::MatchXPoint(uint32_t * _h)
{
	if (_h[0] == xpoint[0] &&
		_h[1] == xpoint[1] &&
		_h[2] == xpoint[2] &&
		_h[3] == xpoint[3] &&
		_h[4] == xpoint[4] &&
		_h[5] == xpoint[5] &&
		_h[6] == xpoint[6] &&
		_h[7] == xpoint[7]) {
		return true;
	}
	else {
		return false;
	}
}

// ----------------------------------------------------------------------------

std::string Rotor::formatThousands(uint64_t x)
{
	char buf[32] = "";

	sprintf(buf, "%llu", x);

	std::string s(buf);

	int len = (int)s.length();

	int numCommas = (len - 1) / 3;

	if (numCommas == 0) {
		return s;
	}

	std::string result = "";

	int count = ((len % 3) == 0) ? 0 : (3 - (len % 3));

	for (int i = 0; i < len; i++) {
		result += s[i];

		if (count++ == 2 && i < len - 1) {
			result += ",";
			count = 0;
		}
	}
	return result;
}


// ----------------------------------------------------------------------------

char* Rotor::toTimeStr(int sec, char* timeStr)
{
	int h, m, s;
	h = (sec / 3600);
	m = (sec - (3600 * h)) / 60;
	s = (sec - (3600 * h) - (m * 60));
	sprintf(timeStr, "%0*d:%0*d:%0*d", 2, h, 2, m, 2, s);
	return (char*)timeStr;
}

// ----------------------------------------------------------------------------

//#include <gmp.h>
//#include <gmpxx.h>
// ((input - min) * 100) / (max - min)
//double Rotor::GetPercantage(uint64_t v)
//{
//	//Int val(v);
//	//mpz_class x(val.GetBase16().c_str(), 16);
//	//mpz_class r(rangeStart.GetBase16().c_str(), 16);
//	//x = x - mpz_class(rangeEnd.GetBase16().c_str(), 16);
//	//x = x * 100;
//	//mpf_class y(x);
//	//y = y / mpf_class(r);
//	return 0;// y.get_d();
//}
