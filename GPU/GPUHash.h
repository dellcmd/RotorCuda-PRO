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

// ---------------------------------------------------------------------------------
// SHA256
// ---------------------------------------------------------------------------------

__device__ __constant__ uint32_t K[] = {
	0x428A2F98, 0x71374491, 0xB5C0FBCF, 0xE9B5DBA5,
	0x3956C25B, 0x59F111F1, 0x923F82A4, 0xAB1C5ED5,
	0xD807AA98, 0x12835B01, 0x243185BE, 0x550C7DC3,
	0x72BE5D74, 0x80DEB1FE, 0x9BDC06A7, 0xC19BF174,
	0xE49B69C1, 0xEFBE4786, 0x0FC19DC6, 0x240CA1CC,
	0x2DE92C6F, 0x4A7484AA, 0x5CB0A9DC, 0x76F988DA,
	0x983E5152, 0xA831C66D, 0xB00327C8, 0xBF597FC7,
	0xC6E00BF3, 0xD5A79147, 0x06CA6351, 0x14292967,
	0x27B70A85, 0x2E1B2138, 0x4D2C6DFC, 0x53380D13,
	0x650A7354, 0x766A0ABB, 0x81C2C92E, 0x92722C85,
	0xA2BFE8A1, 0xA81A664B, 0xC24B8B70, 0xC76C51A3,
	0xD192E819, 0xD6990624, 0xF40E3585, 0x106AA070,
	0x19A4C116, 0x1E376C08, 0x2748774C, 0x34B0BCB5,
	0x391C0CB3, 0x4ED8AA4A, 0x5B9CCA4F, 0x682E6FF3,
	0x748F82EE, 0x78A5636F, 0x84C87814, 0x8CC70208,
	0x90BEFFFA, 0xA4506CEB, 0xBEF9A3F7, 0xC67178F2,
};

__device__ __constant__ uint32_t I[] = {
	0x6a09e667ul,
	0xbb67ae85ul,
	0x3c6ef372ul,
	0xa54ff53aul,
	0x510e527ful,
	0x9b05688cul,
	0x1f83d9abul,
	0x5be0cd19ul,
};

//#define ASSEMBLY_SIGMA
#ifdef ASSEMBLY_SIGMA

__device__ __forceinline__ uint32_t S0(uint32_t x)
{

	uint32_t y;
	asm("{\n\t"
		" .reg .u64 r1,r2,r3;\n\t"
		" cvt.u64.u32 r1, %1;\n\t"
		" mov.u64 r2, r1;\n\t"
		" shl.b64 r2, r2,32;\n\t"
		" or.b64  r1, r1,r2;\n\t"
		" shr.b64 r3, r1, 2;\n\t"
		" mov.u64 r2, r3;\n\t"
		" shr.b64 r3, r1, 13;\n\t"
		" xor.b64 r2, r2, r3;\n\t"
		" shr.b64 r3, r1, 22;\n\t"
		" xor.b64 r2, r2, r3;\n\t"
		" cvt.u32.u64 %0,r2;\n\t"
		"}\n\t"
		: "=r"(y) : "r"(x));
	return y;

}

__device__ __forceinline__ uint32_t S1(uint32_t x)
{

	uint32_t y;
	asm("{\n\t"
		" .reg .u64 r1,r2,r3;\n\t"
		" cvt.u64.u32 r1, %1;\n\t"
		" mov.u64 r2, r1;\n\t"
		" shl.b64 r2, r2,32;\n\t"
		" or.b64  r1, r1,r2;\n\t"
		" shr.b64 r3, r1, 6;\n\t"
		" mov.u64 r2, r3;\n\t"
		" shr.b64 r3, r1, 11;\n\t"
		" xor.b64 r2, r2, r3;\n\t"
		" shr.b64 r3, r1, 25;\n\t"
		" xor.b64 r2, r2, r3;\n\t"
		" cvt.u32.u64 %0,r2;\n\t"
		"}\n\t"
		: "=r"(y) : "r"(x));
	return y;

}

__device__ __forceinline__ uint32_t s0(uint32_t x)
{

	uint32_t y;
	asm("{\n\t"
		" .reg .u64 r1,r2,r3;\n\t"
		" cvt.u64.u32 r1, %1;\n\t"
		" mov.u64 r2, r1;\n\t"
		" shl.b64 r2, r2,32;\n\t"
		" or.b64  r1, r1,r2;\n\t"
		" shr.b64 r2, r2, 35;\n\t"
		" shr.b64 r3, r1, 18;\n\t"
		" xor.b64 r2, r2, r3;\n\t"
		" shr.b64 r3, r1, 7;\n\t"
		" xor.b64 r2, r2, r3;\n\t"
		" cvt.u32.u64 %0,r2;\n\t"
		"}\n\t"
		: "=r"(y) : "r"(x));
	return y;

}

__device__ __forceinline__ uint32_t s1(uint32_t x)
{

	uint32_t y;
	asm("{\n\t"
		" .reg .u64 r1,r2,r3;\n\t"
		" cvt.u64.u32 r1, %1;\n\t"
		" mov.u64 r2, r1;\n\t"
		" shl.b64 r2, r2,32;\n\t"
		" or.b64  r1, r1,r2;\n\t"
		" shr.b64 r2, r2, 42;\n\t"
		" shr.b64 r3, r1, 19;\n\t"
		" xor.b64 r2, r2, r3;\n\t"
		" shr.b64 r3, r1, 17;\n\t"
		" xor.b64 r2, r2, r3;\n\t"
		" cvt.u32.u64 %0,r2;\n\t"
		"}\n\t"
		: "=r"(y) : "r"(x));
	return y;

}

#else

#define ROR(x,n) __funnelshift_r(x, x, n)
#define S0(x) (ROR(x,2) ^ ROR(x,13) ^ ROR(x,22))
#define S1(x) (ROR(x,6) ^ ROR(x,11) ^ ROR(x,25))
#define s0(x) (ROR(x,7) ^ ROR(x,18) ^ (x >> 3))
#define s1(x) (ROR(x,17) ^ ROR(x,19) ^ (x >> 10))

#endif

//#define Maj(x,y,z) ((x&y)^(x&z)^(y&z))
//#define Ch(x,y,z)  ((x&y)^(~x&z))

// The following functions are equivalent to the above
#define Maj(x,y,z) ((x & y) | (z & (x | y)))
#define Ch(x,y,z) (z ^ (x & (y ^ z)))

// SHA-256 inner round
#define S2Round(a, b, c, d, e, f, g, h, k, w) \
    t1 = h + S1(e) + Ch(e,f,g) + k + (w); \
    t2 = S0(a) + Maj(a,b,c); \
    d += t1; \
    h = t1 + t2;

// WMIX
#define WMIX() { \
w[0] += s1(w[14]) + w[9] + s0(w[1]);\
w[1] += s1(w[15]) + w[10] + s0(w[2]);\
w[2] += s1(w[0]) + w[11] + s0(w[3]);\
w[3] += s1(w[1]) + w[12] + s0(w[4]);\
w[4] += s1(w[2]) + w[13] + s0(w[5]);\
w[5] += s1(w[3]) + w[14] + s0(w[6]);\
w[6] += s1(w[4]) + w[15] + s0(w[7]);\
w[7] += s1(w[5]) + w[0] + s0(w[8]);\
w[8] += s1(w[6]) + w[1] + s0(w[9]);\
w[9] += s1(w[7]) + w[2] + s0(w[10]);\
w[10] += s1(w[8]) + w[3] + s0(w[11]);\
w[11] += s1(w[9]) + w[4] + s0(w[12]);\
w[12] += s1(w[10]) + w[5] + s0(w[13]);\
w[13] += s1(w[11]) + w[6] + s0(w[14]);\
w[14] += s1(w[12]) + w[7] + s0(w[15]);\
w[15] += s1(w[13]) + w[8] + s0(w[0]);\
}

// ROUND
#define SHA256_RND(k) {\
S2Round(a, b, c, d, e, f, g, h, K[k], w[0]);\
S2Round(h, a, b, c, d, e, f, g, K[k + 1], w[1]);\
S2Round(g, h, a, b, c, d, e, f, K[k + 2], w[2]);\
S2Round(f, g, h, a, b, c, d, e, K[k + 3], w[3]);\
S2Round(e, f, g, h, a, b, c, d, K[k + 4], w[4]);\
S2Round(d, e, f, g, h, a, b, c, K[k + 5], w[5]);\
S2Round(c, d, e, f, g, h, a, b, K[k + 6], w[6]);\
S2Round(b, c, d, e, f, g, h, a, K[k + 7], w[7]);\
S2Round(a, b, c, d, e, f, g, h, K[k + 8], w[8]);\
S2Round(h, a, b, c, d, e, f, g, K[k + 9], w[9]);\
S2Round(g, h, a, b, c, d, e, f, K[k + 10], w[10]);\
S2Round(f, g, h, a, b, c, d, e, K[k + 11], w[11]);\
S2Round(e, f, g, h, a, b, c, d, K[k + 12], w[12]);\
S2Round(d, e, f, g, h, a, b, c, K[k + 13], w[13]);\
S2Round(c, d, e, f, g, h, a, b, K[k + 14], w[14]);\
S2Round(b, c, d, e, f, g, h, a, K[k + 15], w[15]);\
}

//#define bswap32(v) (((v) >> 24) | (((v) >> 8) & 0xff00) | (((v) << 8) & 0xff0000) | ((v) << 24))
#define bswap32(v) __byte_perm(v, 0, 0x0123)

// Initialise state
__device__ void SHA256Initialize(uint32_t s[8])
{
#pragma unroll 8
	for (int i = 0; i < 8; i++)
		s[i] = I[i];
}

#define DEF(x,y) uint32_t x = s[y]

// Perform SHA-256 transformations, process 64-byte chunks
__device__ void SHA256Transform(uint32_t s[8], uint32_t* w)
{

	uint32_t t1;
	uint32_t t2;

	DEF(a, 0);
	DEF(b, 1);
	DEF(c, 2);
	DEF(d, 3);
	DEF(e, 4);
	DEF(f, 5);
	DEF(g, 6);
	DEF(h, 7);

	SHA256_RND(0);
	WMIX();
	SHA256_RND(16);
	WMIX();
	SHA256_RND(32);
	WMIX();
	SHA256_RND(48);

	s[0] += a;
	s[1] += b;
	s[2] += c;
	s[3] += d;
	s[4] += e;
	s[5] += f;
	s[6] += g;
	s[7] += h;

}


// ---------------------------------------------------------------------------------
// RIPEMD160
// ---------------------------------------------------------------------------------
__device__ __constant__ uint64_t ripemd160_sizedesc_32 = 32 << 3;

__device__ void RIPEMD160Initialize(uint32_t s[5])
{

	s[0] = 0x67452301ul;
	s[1] = 0xEFCDAB89ul;
	s[2] = 0x98BADCFEul;
	s[3] = 0x10325476ul;
	s[4] = 0xC3D2E1F0ul;

}

#define ROL(x,n) __funnelshift_l(x, x, n)
#define f1(x, y, z) (x ^ y ^ z)
#define f2(x, y, z) ((x & y) | (~x & z))
#define f3(x, y, z) ((x | ~y) ^ z)
#define f4(x, y, z) ((x & z) | (~z & y))
#define f5(x, y, z) (x ^ (y | ~z))

#define RPRound(a,b,c,d,e,f,x,k,r) \
  u = a + f + x + k; \
  a = ROL(u, r) + e; \
  c = ROL(c, 10);

#define R11(a,b,c,d,e,x,r) RPRound(a, b, c, d, e, f1(b, c, d), x, 0, r)
#define R21(a,b,c,d,e,x,r) RPRound(a, b, c, d, e, f2(b, c, d), x, 0x5A827999ul, r)
#define R31(a,b,c,d,e,x,r) RPRound(a, b, c, d, e, f3(b, c, d), x, 0x6ED9EBA1ul, r)
#define R41(a,b,c,d,e,x,r) RPRound(a, b, c, d, e, f4(b, c, d), x, 0x8F1BBCDCul, r)
#define R51(a,b,c,d,e,x,r) RPRound(a, b, c, d, e, f5(b, c, d), x, 0xA953FD4Eul, r)
#define R12(a,b,c,d,e,x,r) RPRound(a, b, c, d, e, f5(b, c, d), x, 0x50A28BE6ul, r)
#define R22(a,b,c,d,e,x,r) RPRound(a, b, c, d, e, f4(b, c, d), x, 0x5C4DD124ul, r)
#define R32(a,b,c,d,e,x,r) RPRound(a, b, c, d, e, f3(b, c, d), x, 0x6D703EF3ul, r)
#define R42(a,b,c,d,e,x,r) RPRound(a, b, c, d, e, f2(b, c, d), x, 0x7A6D76E9ul, r)
#define R52(a,b,c,d,e,x,r) RPRound(a, b, c, d, e, f1(b, c, d), x, 0, r)

/** Perform a RIPEMD-160 transformation, processing a 64-byte chunk. */
__device__ void RIPEMD160Transform(uint32_t s[5], uint32_t* w)
{

	uint32_t u;
	uint32_t a1 = s[0], b1 = s[1], c1 = s[2], d1 = s[3], e1 = s[4];
	uint32_t a2 = a1, b2 = b1, c2 = c1, d2 = d1, e2 = e1;

	R11(a1, b1, c1, d1, e1, w[0], 11);
	R12(a2, b2, c2, d2, e2, w[5], 8);
	R11(e1, a1, b1, c1, d1, w[1], 14);
	R12(e2, a2, b2, c2, d2, w[14], 9);
	R11(d1, e1, a1, b1, c1, w[2], 15);
	R12(d2, e2, a2, b2, c2, w[7], 9);
	R11(c1, d1, e1, a1, b1, w[3], 12);
	R12(c2, d2, e2, a2, b2, w[0], 11);
	R11(b1, c1, d1, e1, a1, w[4], 5);
	R12(b2, c2, d2, e2, a2, w[9], 13);
	R11(a1, b1, c1, d1, e1, w[5], 8);
	R12(a2, b2, c2, d2, e2, w[2], 15);
	R11(e1, a1, b1, c1, d1, w[6], 7);
	R12(e2, a2, b2, c2, d2, w[11], 15);
	R11(d1, e1, a1, b1, c1, w[7], 9);
	R12(d2, e2, a2, b2, c2, w[4], 5);
	R11(c1, d1, e1, a1, b1, w[8], 11);
	R12(c2, d2, e2, a2, b2, w[13], 7);
	R11(b1, c1, d1, e1, a1, w[9], 13);
	R12(b2, c2, d2, e2, a2, w[6], 7);
	R11(a1, b1, c1, d1, e1, w[10], 14);
	R12(a2, b2, c2, d2, e2, w[15], 8);
	R11(e1, a1, b1, c1, d1, w[11], 15);
	R12(e2, a2, b2, c2, d2, w[8], 11);
	R11(d1, e1, a1, b1, c1, w[12], 6);
	R12(d2, e2, a2, b2, c2, w[1], 14);
	R11(c1, d1, e1, a1, b1, w[13], 7);
	R12(c2, d2, e2, a2, b2, w[10], 14);
	R11(b1, c1, d1, e1, a1, w[14], 9);
	R12(b2, c2, d2, e2, a2, w[3], 12);
	R11(a1, b1, c1, d1, e1, w[15], 8);
	R12(a2, b2, c2, d2, e2, w[12], 6);

	R21(e1, a1, b1, c1, d1, w[7], 7);
	R22(e2, a2, b2, c2, d2, w[6], 9);
	R21(d1, e1, a1, b1, c1, w[4], 6);
	R22(d2, e2, a2, b2, c2, w[11], 13);
	R21(c1, d1, e1, a1, b1, w[13], 8);
	R22(c2, d2, e2, a2, b2, w[3], 15);
	R21(b1, c1, d1, e1, a1, w[1], 13);
	R22(b2, c2, d2, e2, a2, w[7], 7);
	R21(a1, b1, c1, d1, e1, w[10], 11);
	R22(a2, b2, c2, d2, e2, w[0], 12);
	R21(e1, a1, b1, c1, d1, w[6], 9);
	R22(e2, a2, b2, c2, d2, w[13], 8);
	R21(d1, e1, a1, b1, c1, w[15], 7);
	R22(d2, e2, a2, b2, c2, w[5], 9);
	R21(c1, d1, e1, a1, b1, w[3], 15);
	R22(c2, d2, e2, a2, b2, w[10], 11);
	R21(b1, c1, d1, e1, a1, w[12], 7);
	R22(b2, c2, d2, e2, a2, w[14], 7);
	R21(a1, b1, c1, d1, e1, w[0], 12);
	R22(a2, b2, c2, d2, e2, w[15], 7);
	R21(e1, a1, b1, c1, d1, w[9], 15);
	R22(e2, a2, b2, c2, d2, w[8], 12);
	R21(d1, e1, a1, b1, c1, w[5], 9);
	R22(d2, e2, a2, b2, c2, w[12], 7);
	R21(c1, d1, e1, a1, b1, w[2], 11);
	R22(c2, d2, e2, a2, b2, w[4], 6);
	R21(b1, c1, d1, e1, a1, w[14], 7);
	R22(b2, c2, d2, e2, a2, w[9], 15);
	R21(a1, b1, c1, d1, e1, w[11], 13);
	R22(a2, b2, c2, d2, e2, w[1], 13);
	R21(e1, a1, b1, c1, d1, w[8], 12);
	R22(e2, a2, b2, c2, d2, w[2], 11);

	R31(d1, e1, a1, b1, c1, w[3], 11);
	R32(d2, e2, a2, b2, c2, w[15], 9);
	R31(c1, d1, e1, a1, b1, w[10], 13);
	R32(c2, d2, e2, a2, b2, w[5], 7);
	R31(b1, c1, d1, e1, a1, w[14], 6);
	R32(b2, c2, d2, e2, a2, w[1], 15);
	R31(a1, b1, c1, d1, e1, w[4], 7);
	R32(a2, b2, c2, d2, e2, w[3], 11);
	R31(e1, a1, b1, c1, d1, w[9], 14);
	R32(e2, a2, b2, c2, d2, w[7], 8);
	R31(d1, e1, a1, b1, c1, w[15], 9);
	R32(d2, e2, a2, b2, c2, w[14], 6);
	R31(c1, d1, e1, a1, b1, w[8], 13);
	R32(c2, d2, e2, a2, b2, w[6], 6);
	R31(b1, c1, d1, e1, a1, w[1], 15);
	R32(b2, c2, d2, e2, a2, w[9], 14);
	R31(a1, b1, c1, d1, e1, w[2], 14);
	R32(a2, b2, c2, d2, e2, w[11], 12);
	R31(e1, a1, b1, c1, d1, w[7], 8);
	R32(e2, a2, b2, c2, d2, w[8], 13);
	R31(d1, e1, a1, b1, c1, w[0], 13);
	R32(d2, e2, a2, b2, c2, w[12], 5);
	R31(c1, d1, e1, a1, b1, w[6], 6);
	R32(c2, d2, e2, a2, b2, w[2], 14);
	R31(b1, c1, d1, e1, a1, w[13], 5);
	R32(b2, c2, d2, e2, a2, w[10], 13);
	R31(a1, b1, c1, d1, e1, w[11], 12);
	R32(a2, b2, c2, d2, e2, w[0], 13);
	R31(e1, a1, b1, c1, d1, w[5], 7);
	R32(e2, a2, b2, c2, d2, w[4], 7);
	R31(d1, e1, a1, b1, c1, w[12], 5);
	R32(d2, e2, a2, b2, c2, w[13], 5);

	R41(c1, d1, e1, a1, b1, w[1], 11);
	R42(c2, d2, e2, a2, b2, w[8], 15);
	R41(b1, c1, d1, e1, a1, w[9], 12);
	R42(b2, c2, d2, e2, a2, w[6], 5);
	R41(a1, b1, c1, d1, e1, w[11], 14);
	R42(a2, b2, c2, d2, e2, w[4], 8);
	R41(e1, a1, b1, c1, d1, w[10], 15);
	R42(e2, a2, b2, c2, d2, w[1], 11);
	R41(d1, e1, a1, b1, c1, w[0], 14);
	R42(d2, e2, a2, b2, c2, w[3], 14);
	R41(c1, d1, e1, a1, b1, w[8], 15);
	R42(c2, d2, e2, a2, b2, w[11], 14);
	R41(b1, c1, d1, e1, a1, w[12], 9);
	R42(b2, c2, d2, e2, a2, w[15], 6);
	R41(a1, b1, c1, d1, e1, w[4], 8);
	R42(a2, b2, c2, d2, e2, w[0], 14);
	R41(e1, a1, b1, c1, d1, w[13], 9);
	R42(e2, a2, b2, c2, d2, w[5], 6);
	R41(d1, e1, a1, b1, c1, w[3], 14);
	R42(d2, e2, a2, b2, c2, w[12], 9);
	R41(c1, d1, e1, a1, b1, w[7], 5);
	R42(c2, d2, e2, a2, b2, w[2], 12);
	R41(b1, c1, d1, e1, a1, w[15], 6);
	R42(b2, c2, d2, e2, a2, w[13], 9);
	R41(a1, b1, c1, d1, e1, w[14], 8);
	R42(a2, b2, c2, d2, e2, w[9], 12);
	R41(e1, a1, b1, c1, d1, w[5], 6);
	R42(e2, a2, b2, c2, d2, w[7], 5);
	R41(d1, e1, a1, b1, c1, w[6], 5);
	R42(d2, e2, a2, b2, c2, w[10], 15);
	R41(c1, d1, e1, a1, b1, w[2], 12);
	R42(c2, d2, e2, a2, b2, w[14], 8);

	R51(b1, c1, d1, e1, a1, w[4], 9);
	R52(b2, c2, d2, e2, a2, w[12], 8);
	R51(a1, b1, c1, d1, e1, w[0], 15);
	R52(a2, b2, c2, d2, e2, w[15], 5);
	R51(e1, a1, b1, c1, d1, w[5], 5);
	R52(e2, a2, b2, c2, d2, w[10], 12);
	R51(d1, e1, a1, b1, c1, w[9], 11);
	R52(d2, e2, a2, b2, c2, w[4], 9);
	R51(c1, d1, e1, a1, b1, w[7], 6);
	R52(c2, d2, e2, a2, b2, w[1], 12);
	R51(b1, c1, d1, e1, a1, w[12], 8);
	R52(b2, c2, d2, e2, a2, w[5], 5);
	R51(a1, b1, c1, d1, e1, w[2], 13);
	R52(a2, b2, c2, d2, e2, w[8], 14);
	R51(e1, a1, b1, c1, d1, w[10], 12);
	R52(e2, a2, b2, c2, d2, w[7], 6);
	R51(d1, e1, a1, b1, c1, w[14], 5);
	R52(d2, e2, a2, b2, c2, w[6], 8);
	R51(c1, d1, e1, a1, b1, w[1], 12);
	R52(c2, d2, e2, a2, b2, w[2], 13);
	R51(b1, c1, d1, e1, a1, w[3], 13);
	R52(b2, c2, d2, e2, a2, w[13], 6);
	R51(a1, b1, c1, d1, e1, w[8], 14);
	R52(a2, b2, c2, d2, e2, w[14], 5);
	R51(e1, a1, b1, c1, d1, w[11], 11);
	R52(e2, a2, b2, c2, d2, w[0], 15);
	R51(d1, e1, a1, b1, c1, w[6], 8);
	R52(d2, e2, a2, b2, c2, w[3], 13);
	R51(c1, d1, e1, a1, b1, w[15], 5);
	R52(c2, d2, e2, a2, b2, w[9], 11);
	R51(b1, c1, d1, e1, a1, w[13], 6);
	R52(b2, c2, d2, e2, a2, w[11], 11);

	uint32_t t = s[0];
	s[0] = s[1] + c1 + d2;
	s[1] = s[2] + d1 + e2;
	s[2] = s[3] + e1 + a2;
	s[3] = s[4] + a1 + b2;
	s[4] = t + b1 + c2;
}

// ---------------------------------------------------------------------------------
// Key encoding
// ---------------------------------------------------------------------------------

__device__ __constant__ uint32_t c_targetHash[5];
__device__ __constant__ uint32_t c_pfxCount = 0;
__device__ __constant__ uint32_t c_pfxMin[MAX_PFX_RANGES][5];
__device__ __constant__ uint32_t c_pfxMax[MAX_PFX_RANGES][5];
__device__ __constant__ uint32_t c_pfxTargetSum0[MAX_PFX_RANGES]; // bswap32(minW[0]) - 0xEFCDAB89ul for exact-w0 fast exit

__device__ __forceinline__ bool _MatchHashPrefixBE(const uint32_t w[5])
{
	const uint32_t cnt = c_pfxCount;
	for (uint32_t r = 0; r < cnt; ++r) {
		if (w[0] < c_pfxMin[r][0] || w[0] > c_pfxMax[r][0]) continue;
		bool geMin = true;
		if (w[0] == c_pfxMin[r][0]) {
			if (w[1] != c_pfxMin[r][1]) geMin = (w[1] > c_pfxMin[r][1]);
			else if (w[2] != c_pfxMin[r][2]) geMin = (w[2] > c_pfxMin[r][2]);
			else if (w[3] != c_pfxMin[r][3]) geMin = (w[3] > c_pfxMin[r][3]);
			else geMin = (w[4] >= c_pfxMin[r][4]);
		}
		if (!geMin) continue;
		bool leMax = true;
		if (w[0] == c_pfxMax[r][0]) {
			if (w[1] != c_pfxMax[r][1]) leMax = (w[1] < c_pfxMax[r][1]);
			else if (w[2] != c_pfxMax[r][2]) leMax = (w[2] < c_pfxMax[r][2]);
			else if (w[3] != c_pfxMax[r][3]) leMax = (w[3] < c_pfxMax[r][3]);
			else leMax = (w[4] <= c_pfxMax[r][4]);
		}
		if (leMax) return true;
	}
	return false;
}

__device__ __forceinline__ bool _MatchHashPrefixLE(const uint32_t h[5])
{
	uint32_t w[5];
	w[0] = bswap32(h[0]);
	bool maybeHit = (w[0] >= c_pfxMin[0][0] && w[0] <= c_pfxMax[0][0]);
	if (!maybeHit && c_pfxCount > 1) {
		for (uint32_t r = 1; r < c_pfxCount; ++r) {
			if (w[0] >= c_pfxMin[r][0] && w[0] <= c_pfxMax[r][0]) { maybeHit = true; break; }
		}
	}
	if (!maybeHit) return false;
	w[1] = bswap32(h[1]);
	w[2] = bswap32(h[2]);
	w[3] = bswap32(h[3]);
	w[4] = bswap32(h[4]);
	return _MatchHashPrefixBE(w);
}

// Specialized register-only SHA256(33 bytes) + RIPEMD160(32 bytes) with earliest-possible early exit:
// - PFX_MODE=0: Exact target h2 early exit after Round 77L/76R (skips 7 rounds on 99.99999998% of keys)
// - PFX_MODE=1: 1 exact-w0 prefix range (skips 3 rounds + 2 ROLs + bswap + 0xEFCDAB89 add, 1 single compare!)
// - PFX_MODE=2: 2 exact-w0 prefix ranges (e.g. L=33 & L=34 for 7-char BTC, 2 compares, ZERO loop/bswap!)
// - PFX_MODE=3: General range check for short prefixes (--prefix 4..6) where minW[0] != maxW[0]
template <int PFX_MODE>
__device__ __forceinline__ bool _CheckHash160CompSA_Core(const uint64_t* x, uint8_t isOdd, uint32_t outHash[5])
{
	static constexpr uint32_t KC[64] = {
		0x428A2F98u, 0x71374491u, 0xB5C0FBCFu, 0xE9B5DBA5u,
		0x3956C25Bu, 0x59F111F1u, 0x923F82A4u, 0xAB1C5ED5u,
		0xD807AA98u, 0x12835B01u, 0x243185BEu, 0x550C7DC3u,
		0x72BE5D74u, 0x80DEB1FEu, 0x9BDC06A7u, 0xC19BF174u,
		0xE49B69C1u, 0xEFBE4786u, 0x0FC19DC6u, 0x240CA1CCu,
		0x2DE92C6Fu, 0x4A7484AAu, 0x5CB0A9DCu, 0x76F988DAu,
		0x983E5152u, 0xA831C66Du, 0xB00327C8u, 0xBF597FC7u,
		0xC6E00BF3u, 0xD5A79147u, 0x06CA6351u, 0x14292967u,
		0x27B70A85u, 0x2E1B2138u, 0x4D2C6DFCu, 0x53380D13u,
		0x650A7354u, 0x766A0ABBu, 0x81C2C92Eu, 0x92722C85u,
		0xA2BFE8A1u, 0xA81A664Bu, 0xC24B8B70u, 0xC76C51A3u,
		0xD192E819u, 0xD6990624u, 0xF40E3585u, 0x106AA070u,
		0x19A4C116u, 0x1E376C08u, 0x2748774Cu, 0x34B0BCB5u,
		0x391C0CB3u, 0x4ED8AA4Au, 0x5B9CCA4Fu, 0x682E6FF3u,
		0x748F82EEu, 0x78A5636Fu, 0x84C87814u, 0x8CC70208u,
		0x90BEFFFAu, 0xA4506CEBu, 0xBEF9A3F7u, 0xC67178F2u,
	};

	const uint32_t* x32 = (const uint32_t*)(x);

	uint32_t w0  = __byte_perm(x32[7], 0x2u + isOdd, 0x4321);
	uint32_t w1  = __byte_perm(x32[7], x32[6], 0x0765);
	uint32_t w2  = __byte_perm(x32[6], x32[5], 0x0765);
	uint32_t w3  = __byte_perm(x32[5], x32[4], 0x0765);
	uint32_t w4  = __byte_perm(x32[4], x32[3], 0x0765);
	uint32_t w5  = __byte_perm(x32[3], x32[2], 0x0765);
	uint32_t w6  = __byte_perm(x32[2], x32[1], 0x0765);
	uint32_t w7  = __byte_perm(x32[1], x32[0], 0x0765);
	uint32_t w8  = __byte_perm(x32[0], 0x80u, 0x0456);
	uint32_t w9  = 0u, w10 = 0u, w11 = 0u, w12 = 0u, w13 = 0u, w14 = 0u, w15 = 0x108u;

	uint32_t a = 0x6a09e667ul, b = 0xbb67ae85ul, c = 0x3c6ef372ul, d = 0xa54ff53aul;
	uint32_t e = 0x510e527ful, f = 0x9b05688cul, g = 0x1f83d9abul, h = 0x5be0cd19ul;
	uint32_t t1, t2;

	#define _S2_RND16(k) \
		S2Round(a, b, c, d, e, f, g, h, KC[(k)+0],  w0);  \
		S2Round(h, a, b, c, d, e, f, g, KC[(k)+1],  w1);  \
		S2Round(g, h, a, b, c, d, e, f, KC[(k)+2],  w2);  \
		S2Round(f, g, h, a, b, c, d, e, KC[(k)+3],  w3);  \
		S2Round(e, f, g, h, a, b, c, d, KC[(k)+4],  w4);  \
		S2Round(d, e, f, g, h, a, b, c, KC[(k)+5],  w5);  \
		S2Round(c, d, e, f, g, h, a, b, KC[(k)+6],  w6);  \
		S2Round(b, c, d, e, f, g, h, a, KC[(k)+7],  w7);  \
		S2Round(a, b, c, d, e, f, g, h, KC[(k)+8],  w8);  \
		S2Round(h, a, b, c, d, e, f, g, KC[(k)+9],  w9);  \
		S2Round(g, h, a, b, c, d, e, f, KC[(k)+10], w10); \
		S2Round(f, g, h, a, b, c, d, e, KC[(k)+11], w11); \
		S2Round(e, f, g, h, a, b, c, d, KC[(k)+12], w12); \
		S2Round(d, e, f, g, h, a, b, c, KC[(k)+13], w13); \
		S2Round(c, d, e, f, g, h, a, b, KC[(k)+14], w14); \
		S2Round(b, c, d, e, f, g, h, a, KC[(k)+15], w15);

	#define _WMIX_SCALAR() \
		w0  += s1(w14) + w9  + s0(w1);  \
		w1  += s1(w15) + w10 + s0(w2);  \
		w2  += s1(w0)  + w11 + s0(w3);  \
		w3  += s1(w1)  + w12 + s0(w4);  \
		w4  += s1(w2)  + w13 + s0(w5);  \
		w5  += s1(w3)  + w14 + s0(w6);  \
		w6  += s1(w4)  + w15 + s0(w7);  \
		w7  += s1(w5)  + w0  + s0(w8);  \
		w8  += s1(w6)  + w1  + s0(w9);  \
		w9  += s1(w7)  + w2  + s0(w10); \
		w10 += s1(w8)  + w3  + s0(w11); \
		w11 += s1(w9)  + w4  + s0(w12); \
		w12 += s1(w10) + w5  + s0(w13); \
		w13 += s1(w11) + w6  + s0(w14); \
		w14 += s1(w12) + w7  + s0(w15); \
		w15 += s1(w13) + w8  + s0(w0);

	_S2_RND16(0);
	_WMIX_SCALAR();
	_S2_RND16(16);
	_WMIX_SCALAR();
	_S2_RND16(32);
	_WMIX_SCALAR();
	_S2_RND16(48);

	#undef _S2_RND16
	#undef _WMIX_SCALAR

	uint32_t r0 = bswap32(a + 0x6a09e667ul);
	uint32_t r1 = bswap32(b + 0xbb67ae85ul);
	uint32_t r2 = bswap32(c + 0x3c6ef372ul);
	uint32_t r3 = bswap32(d + 0xa54ff53aul);
	uint32_t r4 = bswap32(e + 0x510e527ful);
	uint32_t r5 = bswap32(f + 0x9b05688cul);
	uint32_t r6 = bswap32(g + 0x1f83d9abul);
	uint32_t r7 = bswap32(h + 0x5be0cd19ul);

	// RIPEMD160 on 32-byte digest: w[8]=0x80, w[9..13]=0, w[14]=0x100, w[15]=0
	uint32_t u;
	uint32_t a1 = 0x67452301ul, b1 = 0xEFCDAB89ul, c1 = 0x98BADCFEul, d1 = 0x10325476ul, e1 = 0xC3D2E1F0ul;
	uint32_t a2 = 0x67452301ul, b2 = 0xEFCDAB89ul, c2 = 0x98BADCFEul, d2 = 0x10325476ul, e2 = 0xC3D2E1F0ul;

	R11(a1, b1, c1, d1, e1, r0, 11);
	R12(a2, b2, c2, d2, e2, r5, 8);
	R11(e1, a1, b1, c1, d1, r1, 14);
	R12(e2, a2, b2, c2, d2, 0x100u, 9);
	R11(d1, e1, a1, b1, c1, r2, 15);
	R12(d2, e2, a2, b2, c2, r7, 9);
	R11(c1, d1, e1, a1, b1, r3, 12);
	R12(c2, d2, e2, a2, b2, r0, 11);
	R11(b1, c1, d1, e1, a1, r4, 5);
	R12(b2, c2, d2, e2, a2, 0u, 13);
	R11(a1, b1, c1, d1, e1, r5, 8);
	R12(a2, b2, c2, d2, e2, r2, 15);
	R11(e1, a1, b1, c1, d1, r6, 7);
	R12(e2, a2, b2, c2, d2, 0u, 15);
	R11(d1, e1, a1, b1, c1, r7, 9);
	R12(d2, e2, a2, b2, c2, r4, 5);
	R11(c1, d1, e1, a1, b1, 0x80u, 11);
	R12(c2, d2, e2, a2, b2, 0u, 7);
	R11(b1, c1, d1, e1, a1, 0u, 13);
	R12(b2, c2, d2, e2, a2, r6, 7);
	R11(a1, b1, c1, d1, e1, 0u, 14);
	R12(a2, b2, c2, d2, e2, 0u, 8);
	R11(e1, a1, b1, c1, d1, 0u, 15);
	R12(e2, a2, b2, c2, d2, 0x80u, 11);
	R11(d1, e1, a1, b1, c1, 0u, 6);
	R12(d2, e2, a2, b2, c2, r1, 14);
	R11(c1, d1, e1, a1, b1, 0u, 7);
	R12(c2, d2, e2, a2, b2, 0u, 14);
	R11(b1, c1, d1, e1, a1, 0x100u, 9);
	R12(b2, c2, d2, e2, a2, r3, 12);
	R11(a1, b1, c1, d1, e1, 0u, 8);
	R12(a2, b2, c2, d2, e2, 0u, 6);

	R21(e1, a1, b1, c1, d1, r7, 7);
	R22(e2, a2, b2, c2, d2, r6, 9);
	R21(d1, e1, a1, b1, c1, r4, 6);
	R22(d2, e2, a2, b2, c2, 0u, 13);
	R21(c1, d1, e1, a1, b1, 0u, 8);
	R22(c2, d2, e2, a2, b2, r3, 15);
	R21(b1, c1, d1, e1, a1, r1, 13);
	R22(b2, c2, d2, e2, a2, r7, 7);
	R21(a1, b1, c1, d1, e1, 0u, 11);
	R22(a2, b2, c2, d2, e2, r0, 12);
	R21(e1, a1, b1, c1, d1, r6, 9);
	R22(e2, a2, b2, c2, d2, 0u, 8);
	R21(d1, e1, a1, b1, c1, 0u, 7);
	R22(d2, e2, a2, b2, c2, r5, 9);
	R21(c1, d1, e1, a1, b1, r3, 15);
	R22(c2, d2, e2, a2, b2, 0u, 11);
	R21(b1, c1, d1, e1, a1, 0u, 7);
	R22(b2, c2, d2, e2, a2, 0x100u, 7);
	R21(a1, b1, c1, d1, e1, r0, 12);
	R22(a2, b2, c2, d2, e2, 0u, 7);
	R21(e1, a1, b1, c1, d1, 0u, 15);
	R22(e2, a2, b2, c2, d2, 0x80u, 12);
	R21(d1, e1, a1, b1, c1, r5, 9);
	R22(d2, e2, a2, b2, c2, 0u, 7);
	R21(c1, d1, e1, a1, b1, r2, 11);
	R22(c2, d2, e2, a2, b2, r4, 6);
	R21(b1, c1, d1, e1, a1, 0x100u, 7);
	R22(b2, c2, d2, e2, a2, 0u, 15);
	R21(a1, b1, c1, d1, e1, 0u, 13);
	R22(a2, b2, c2, d2, e2, r1, 13);
	R21(e1, a1, b1, c1, d1, 0x80u, 12);
	R22(e2, a2, b2, c2, d2, r2, 11);

	R31(d1, e1, a1, b1, c1, r3, 11);
	R32(d2, e2, a2, b2, c2, 0u, 9);
	R31(c1, d1, e1, a1, b1, 0u, 13);
	R32(c2, d2, e2, a2, b2, r5, 7);
	R31(b1, c1, d1, e1, a1, 0x100u, 6);
	R32(b2, c2, d2, e2, a2, r1, 15);
	R31(a1, b1, c1, d1, e1, r4, 7);
	R32(a2, b2, c2, d2, e2, r3, 11);
	R31(e1, a1, b1, c1, d1, 0u, 14);
	R32(e2, a2, b2, c2, d2, r7, 8);
	R31(d1, e1, a1, b1, c1, 0u, 9);
	R32(d2, e2, a2, b2, c2, 0x100u, 6);
	R31(c1, d1, e1, a1, b1, 0x80u, 13);
	R32(c2, d2, e2, a2, b2, r6, 6);
	R31(b1, c1, d1, e1, a1, r1, 15);
	R32(b2, c2, d2, e2, a2, 0u, 14);
	R31(a1, b1, c1, d1, e1, r2, 14);
	R32(a2, b2, c2, d2, e2, 0u, 12);
	R31(e1, a1, b1, c1, d1, r7, 8);
	R32(e2, a2, b2, c2, d2, 0x80u, 13);
	R31(d1, e1, a1, b1, c1, r0, 13);
	R32(d2, e2, a2, b2, c2, 0u, 5);
	R31(c1, d1, e1, a1, b1, r6, 6);
	R32(c2, d2, e2, a2, b2, r2, 14);
	R31(b1, c1, d1, e1, a1, 0u, 5);
	R32(b2, c2, d2, e2, a2, 0u, 13);
	R31(a1, b1, c1, d1, e1, 0u, 12);
	R32(a2, b2, c2, d2, e2, r0, 13);
	R31(e1, a1, b1, c1, d1, r5, 7);
	R32(e2, a2, b2, c2, d2, r4, 7);
	R31(d1, e1, a1, b1, c1, 0u, 5);
	R32(d2, e2, a2, b2, c2, 0u, 5);

	R41(c1, d1, e1, a1, b1, r1, 11);
	R42(c2, d2, e2, a2, b2, 0x80u, 15);
	R41(b1, c1, d1, e1, a1, 0u, 12);
	R42(b2, c2, d2, e2, a2, r6, 5);
	R41(a1, b1, c1, d1, e1, 0u, 14);
	R42(a2, b2, c2, d2, e2, r4, 8);
	R41(e1, a1, b1, c1, d1, 0u, 15);
	R42(e2, a2, b2, c2, d2, r1, 11);
	R41(d1, e1, a1, b1, c1, r0, 14);
	R42(d2, e2, a2, b2, c2, r3, 14);
	R41(c1, d1, e1, a1, b1, 0x80u, 15);
	R42(c2, d2, e2, a2, b2, 0u, 14);
	R41(b1, c1, d1, e1, a1, 0u, 9);
	R42(b2, c2, d2, e2, a2, 0u, 6);
	R41(a1, b1, c1, d1, e1, r4, 8);
	R42(a2, b2, c2, d2, e2, r0, 14);
	R41(e1, a1, b1, c1, d1, 0u, 9);
	R42(e2, a2, b2, c2, d2, r5, 6);
	R41(d1, e1, a1, b1, c1, r3, 14);
	R42(d2, e2, a2, b2, c2, 0u, 9);
	R41(c1, d1, e1, a1, b1, r7, 5);
	R42(c2, d2, e2, a2, b2, r2, 12);
	R41(b1, c1, d1, e1, a1, 0u, 6);
	R42(b2, c2, d2, e2, a2, 0u, 9);
	R41(a1, b1, c1, d1, e1, 0x100u, 8);
	R42(a2, b2, c2, d2, e2, 0u, 12);
	R41(e1, a1, b1, c1, d1, r5, 6);
	R42(e2, a2, b2, c2, d2, r7, 5);
	R41(d1, e1, a1, b1, c1, r6, 5);
	R42(d2, e2, a2, b2, c2, 0u, 15);
	R41(c1, d1, e1, a1, b1, r2, 12);
	R42(c2, d2, e2, a2, b2, 0x100u, 8);

	R51(b1, c1, d1, e1, a1, r4, 9);
	R52(b2, c2, d2, e2, a2, 0u, 8);
	R51(a1, b1, c1, d1, e1, r0, 15);
	R52(a2, b2, c2, d2, e2, 0u, 5);
	R51(e1, a1, b1, c1, d1, r5, 5);
	R52(e2, a2, b2, c2, d2, 0u, 12);
	R51(d1, e1, a1, b1, c1, 0u, 11);
	R52(d2, e2, a2, b2, c2, r4, 9);
	R51(c1, d1, e1, a1, b1, r7, 6);
	R52(c2, d2, e2, a2, b2, r1, 12);
	R51(b1, c1, d1, e1, a1, 0u, 8);
	R52(b2, c2, d2, e2, a2, r5, 5);
	R51(a1, b1, c1, d1, e1, r2, 13);
	R52(a2, b2, c2, d2, e2, 0x80u, 14);
	R51(e1, a1, b1, c1, d1, 0u, 12);
	R52(e2, a2, b2, c2, d2, r7, 6);
	R51(d1, e1, a1, b1, c1, 0x100u, 5);
	R52(d2, e2, a2, b2, c2, r6, 8);
	R51(c1, d1, e1, a1, b1, r1, 12);
	R52(c2, d2, e2, a2, b2, r2, 13);
	R51(b1, c1, d1, e1, a1, r3, 13);
	R52(b2, c2, d2, e2, a2, 0u, 6);
	R51(a1, b1, c1, d1, e1, 0x80u, 14);
	// Round 76 Right (a2 finalized except final ROL 10) & Round 77 Left (e1 finalized except final ROL 10)
	u = a2 + f1(b2, c2, d2) + 0x100u;
	a2 = ROL(u, 5) + e2;
	u = e1 + f5(a1, b1, c1) + 0xA953FD4Eul;
	e1 = ROL(u, 11) + d1;

	// Earliest-possible RIPEMD-160 early exit on h2 (exact mode: skips 7 rounds + 2 ROLs on 99.99999998% of keys!)
	uint32_t h2 = 0;
	if (PFX_MODE == 0) {
		h2 = 0x10325476ul + ROL(e1, 10) + ROL(a2, 10);
		if (h2 != c_targetHash[2]) return false;
	}

	c2 = ROL(c2, 10);
	b1 = ROL(b1, 10);
	R52(e2, a2, b2, c2, d2, r0, 15);
	R51(d1, e1, a1, b1, c1, r6, 8);

	if (PFX_MODE != 0) {
		// Defer a2 = ROL(a2, 10), e1 = ROL(e1, 10), and h2 until cold hit path (saves 4 ROLs + 2 ADDs on 99.999999%+ of keys!)
		u = d2 + f1(e2, a2, b2) + r3;
		d2 = ROL(u, 13) + c2;
		u = c1 + f5(d1, e1, a1) + 0xA953FD4Eul;
		c1 = ROL(u, 5) + b1;

		uint32_t sum0 = c1 + ROL(d2, 10);
		if (PFX_MODE == 1) {
			if (sum0 != c_pfxTargetSum0[0]) return false;
		} else if (PFX_MODE == 2) {
			if (sum0 != c_pfxTargetSum0[0] && sum0 != c_pfxTargetSum0[1]) return false;
		} else {
			uint32_t w0_fast = bswap32(0xEFCDAB89ul + sum0);
			bool maybeHit = (w0_fast >= c_pfxMin[0][0] && w0_fast <= c_pfxMax[0][0]);
			if (!maybeHit && c_pfxCount > 1) {
				for (uint32_t r = 1; r < c_pfxCount; ++r) {
					if (w0_fast >= c_pfxMin[r][0] && w0_fast <= c_pfxMax[r][0]) { maybeHit = true; break; }
				}
			}
			if (!maybeHit) return false;
		}
		// Cold candidate path: complete deferred rotations before final 3 rounds
		a2 = ROL(a2, 10);
		e1 = ROL(e1, 10);
		h2 = 0x10325476ul + e1 + a2;
	} else {
		R52(d2, e2, a2, b2, c2, r3, 13);
		R51(c1, d1, e1, a1, b1, 0u, 5);
	}

	R52(c2, d2, e2, a2, b2, 0u, 11);
	R51(b1, c1, d1, e1, a1, 0u, 6);
	R52(b2, c2, d2, e2, a2, 0u, 11);

	uint32_t h0 = 0xEFCDAB89ul + c1 + d2;
	uint32_t h1 = 0x98BADCFEul + d1 + e2;
	uint32_t h3 = 0xC3D2E1F0ul + a1 + b2;
	uint32_t h4 = 0x67452301ul + b1 + c2;

	if (PFX_MODE != 0) {
		uint32_t w[5];
		w[0] = bswap32(h0);
		w[1] = bswap32(h1);
		w[2] = bswap32(h2);
		w[3] = bswap32(h3);
		w[4] = bswap32(h4);
		if (_MatchHashPrefixBE(w)) {
			outHash[0] = h0;
			outHash[1] = h1;
			outHash[2] = h2;
			outHash[3] = h3;
			outHash[4] = h4;
			return true;
		}
		return false;
	} else {
		if (h0 == c_targetHash[0] && h1 == c_targetHash[1] && h3 == c_targetHash[3] && h4 == c_targetHash[4]) {
			outHash[0] = h0;
			outHash[1] = h1;
			outHash[2] = h2;
			outHash[3] = h3;
			outHash[4] = h4;
			return true;
		}
		return false;
	}
}

__device__ __forceinline__ bool _CheckHash160CompSA_Fast(const uint64_t* x, uint8_t isOdd, uint32_t outHash[5])
{
	return _CheckHash160CompSA_Core<0>(x, isOdd, outHash);
}

__device__ __forceinline__ bool _CheckHash160CompSA_Pfx1(const uint64_t* x, uint8_t isOdd, uint32_t outHash[5])
{
	return _CheckHash160CompSA_Core<1>(x, isOdd, outHash);
}

__device__ __forceinline__ bool _CheckHash160CompSA_Pfx2(const uint64_t* x, uint8_t isOdd, uint32_t outHash[5])
{
	return _CheckHash160CompSA_Core<2>(x, isOdd, outHash);
}

__device__ __forceinline__ bool _CheckHash160CompSA_Pfx(const uint64_t* x, uint8_t isOdd, uint32_t outHash[5])
{
	return _CheckHash160CompSA_Core<3>(x, isOdd, outHash);
}

__device__ __noinline__ void _GetHash160Comp(uint64_t* x, uint8_t isOdd, uint8_t* hash)
{

	uint32_t* x32 = (uint32_t*)(x);
	uint32_t publicKeyBytes[16];
	uint32_t s[16];

	// Compressed public key
	publicKeyBytes[0] = __byte_perm(x32[7], 0x2 + isOdd, 0x4321);
	publicKeyBytes[1] = __byte_perm(x32[7], x32[6], 0x0765);
	publicKeyBytes[2] = __byte_perm(x32[6], x32[5], 0x0765);
	publicKeyBytes[3] = __byte_perm(x32[5], x32[4], 0x0765);
	publicKeyBytes[4] = __byte_perm(x32[4], x32[3], 0x0765);
	publicKeyBytes[5] = __byte_perm(x32[3], x32[2], 0x0765);
	publicKeyBytes[6] = __byte_perm(x32[2], x32[1], 0x0765);
	publicKeyBytes[7] = __byte_perm(x32[1], x32[0], 0x0765);
	publicKeyBytes[8] = __byte_perm(x32[0], 0x80, 0x0456);
	publicKeyBytes[9] = 0;
	publicKeyBytes[10] = 0;
	publicKeyBytes[11] = 0;
	publicKeyBytes[12] = 0;
	publicKeyBytes[13] = 0;
	publicKeyBytes[14] = 0;
	publicKeyBytes[15] = 0x108;

	SHA256Initialize(s);
	SHA256Transform(s, publicKeyBytes);

#pragma unroll 8
	for (int i = 0; i < 8; i++)
		s[i] = bswap32(s[i]);

	*(uint64_t*)(s + 8) = 0x80ULL;
	*(uint64_t*)(s + 10) = 0ULL;
	*(uint64_t*)(s + 12) = 0ULL;
	*(uint64_t*)(s + 14) = ripemd160_sizedesc_32;

	RIPEMD160Initialize((uint32_t*)hash);
	RIPEMD160Transform((uint32_t*)hash, s);

}

__device__ __noinline__ void _GetHash160CompSym(uint64_t* x, uint8_t* h1, uint8_t* h2)
{

	uint32_t* x32 = (uint32_t*)(x);
	uint32_t publicKeyBytes[16];
	uint32_t publicKeyBytes2[16];
	uint32_t s[16];

	// Compressed public key

	// Even
	publicKeyBytes[0] = __byte_perm(x32[7], 0x2, 0x4321);
	publicKeyBytes[1] = __byte_perm(x32[7], x32[6], 0x0765);
	publicKeyBytes[2] = __byte_perm(x32[6], x32[5], 0x0765);
	publicKeyBytes[3] = __byte_perm(x32[5], x32[4], 0x0765);
	publicKeyBytes[4] = __byte_perm(x32[4], x32[3], 0x0765);
	publicKeyBytes[5] = __byte_perm(x32[3], x32[2], 0x0765);
	publicKeyBytes[6] = __byte_perm(x32[2], x32[1], 0x0765);
	publicKeyBytes[7] = __byte_perm(x32[1], x32[0], 0x0765);
	publicKeyBytes[8] = __byte_perm(x32[0], 0x80, 0x0456);
	publicKeyBytes[9] = 0;
	publicKeyBytes[10] = 0;
	publicKeyBytes[11] = 0;
	publicKeyBytes[12] = 0;
	publicKeyBytes[13] = 0;
	publicKeyBytes[14] = 0;
	publicKeyBytes[15] = 0x108;

	// Odd
	publicKeyBytes2[0] = __byte_perm(x32[7], 0x3, 0x4321);
	publicKeyBytes2[1] = publicKeyBytes[1];
	*(uint64_t*)(&publicKeyBytes2[2]) = *(uint64_t*)(&publicKeyBytes[2]);
	*(uint64_t*)(&publicKeyBytes2[4]) = *(uint64_t*)(&publicKeyBytes[4]);
	*(uint64_t*)(&publicKeyBytes2[6]) = *(uint64_t*)(&publicKeyBytes[6]);
	*(uint64_t*)(&publicKeyBytes2[8]) = *(uint64_t*)(&publicKeyBytes[8]);
	*(uint64_t*)(&publicKeyBytes2[10]) = *(uint64_t*)(&publicKeyBytes[10]);
	*(uint64_t*)(&publicKeyBytes2[12]) = *(uint64_t*)(&publicKeyBytes[12]);
	*(uint64_t*)(&publicKeyBytes2[14]) = *(uint64_t*)(&publicKeyBytes[14]);

	SHA256Initialize(s);
	SHA256Transform(s, publicKeyBytes);

#pragma unroll 8
	for (int i = 0; i < 8; i++)
		s[i] = bswap32(s[i]);

	*(uint64_t*)(s + 8) = 0x80ULL;
	*(uint64_t*)(s + 10) = 0ULL;
	*(uint64_t*)(s + 12) = 0ULL;
	*(uint64_t*)(s + 14) = ripemd160_sizedesc_32;

	RIPEMD160Initialize((uint32_t*)h1);
	RIPEMD160Transform((uint32_t*)h1, s);

	SHA256Initialize(s);
	SHA256Transform(s, publicKeyBytes2);

#pragma unroll 8
	for (int i = 0; i < 8; i++)
		s[i] = bswap32(s[i]);

	RIPEMD160Initialize((uint32_t*)h2);
	RIPEMD160Transform((uint32_t*)h2, s);

}

__device__ __noinline__ void _GetHash160(uint64_t* x, uint64_t* y, uint8_t* hash)
{

	uint32_t* x32 = (uint32_t*)(x);
	uint32_t* y32 = (uint32_t*)(y);
	uint32_t publicKeyBytes[32];
	uint32_t s[16];

	// Uncompressed public key
	publicKeyBytes[0] = __byte_perm(x32[7], 0x04, 0x4321);
	publicKeyBytes[1] = __byte_perm(x32[7], x32[6], 0x0765);
	publicKeyBytes[2] = __byte_perm(x32[6], x32[5], 0x0765);
	publicKeyBytes[3] = __byte_perm(x32[5], x32[4], 0x0765);
	publicKeyBytes[4] = __byte_perm(x32[4], x32[3], 0x0765);
	publicKeyBytes[5] = __byte_perm(x32[3], x32[2], 0x0765);
	publicKeyBytes[6] = __byte_perm(x32[2], x32[1], 0x0765);
	publicKeyBytes[7] = __byte_perm(x32[1], x32[0], 0x0765);
	publicKeyBytes[8] = __byte_perm(x32[0], y32[7], 0x0765);
	publicKeyBytes[9] = __byte_perm(y32[7], y32[6], 0x0765);
	publicKeyBytes[10] = __byte_perm(y32[6], y32[5], 0x0765);
	publicKeyBytes[11] = __byte_perm(y32[5], y32[4], 0x0765);
	publicKeyBytes[12] = __byte_perm(y32[4], y32[3], 0x0765);
	publicKeyBytes[13] = __byte_perm(y32[3], y32[2], 0x0765);
	publicKeyBytes[14] = __byte_perm(y32[2], y32[1], 0x0765);
	publicKeyBytes[15] = __byte_perm(y32[1], y32[0], 0x0765);
	publicKeyBytes[16] = __byte_perm(y32[0], 0x80, 0x0456);
	publicKeyBytes[17] = 0;
	publicKeyBytes[18] = 0;
	publicKeyBytes[19] = 0;
	publicKeyBytes[20] = 0;
	publicKeyBytes[21] = 0;
	publicKeyBytes[22] = 0;
	publicKeyBytes[23] = 0;
	publicKeyBytes[24] = 0;
	publicKeyBytes[25] = 0;
	publicKeyBytes[26] = 0;
	publicKeyBytes[27] = 0;
	publicKeyBytes[28] = 0;
	publicKeyBytes[29] = 0;
	publicKeyBytes[30] = 0;
	publicKeyBytes[31] = 0x208;

	SHA256Initialize(s);
	SHA256Transform(s, publicKeyBytes);
	SHA256Transform(s, publicKeyBytes + 16);

#pragma unroll 8
	for (int i = 0; i < 8; i++)
		s[i] = bswap32(s[i]);

	*(uint64_t*)(s + 8) = 0x80ULL;
	*(uint64_t*)(s + 10) = 0ULL;
	*(uint64_t*)(s + 12) = 0ULL;
	*(uint64_t*)(s + 14) = ripemd160_sizedesc_32;

	RIPEMD160Initialize((uint32_t*)hash);
	RIPEMD160Transform((uint32_t*)hash, s);

}

__device__ __noinline__ void _GetHash160P2SHComp(uint64_t* x, uint8_t isOdd, uint8_t* hash)
{

	uint32_t h[5];
	uint32_t scriptBytes[16];
	uint32_t s[16];
	_GetHash160Comp(x, isOdd, (uint8_t*)h);

	// P2SH script script
	scriptBytes[0] = __byte_perm(h[0], 0x14, 0x5401);
	scriptBytes[1] = __byte_perm(h[0], h[1], 0x2345);
	scriptBytes[2] = __byte_perm(h[1], h[2], 0x2345);
	scriptBytes[3] = __byte_perm(h[2], h[3], 0x2345);
	scriptBytes[4] = __byte_perm(h[3], h[4], 0x2345);
	scriptBytes[5] = __byte_perm(h[4], 0x80, 0x2345);
	scriptBytes[6] = 0;
	scriptBytes[7] = 0;
	scriptBytes[8] = 0;
	scriptBytes[9] = 0;
	scriptBytes[10] = 0;
	scriptBytes[11] = 0;
	scriptBytes[12] = 0;
	scriptBytes[13] = 0;
	scriptBytes[14] = 0;
	scriptBytes[15] = 0xB0;

	SHA256Initialize(s);
	SHA256Transform(s, scriptBytes);

#pragma unroll 8
	for (int i = 0; i < 8; i++)
		s[i] = bswap32(s[i]);

	*(uint64_t*)(s + 8) = 0x80ULL;
	*(uint64_t*)(s + 10) = 0ULL;
	*(uint64_t*)(s + 12) = 0ULL;
	*(uint64_t*)(s + 14) = ripemd160_sizedesc_32;

	RIPEMD160Initialize((uint32_t*)hash);
	RIPEMD160Transform((uint32_t*)hash, s);

}

__device__ __noinline__ void _GetHash160P2SHUncomp(uint64_t* x, uint64_t* y, uint8_t* hash)
{

	uint32_t h[5];
	uint32_t scriptBytes[16];
	uint32_t s[16];
	_GetHash160(x, y, (uint8_t*)h);

	// P2SH script script
	scriptBytes[0] = __byte_perm(h[0], 0x14, 0x5401);
	scriptBytes[1] = __byte_perm(h[0], h[1], 0x2345);
	scriptBytes[2] = __byte_perm(h[1], h[2], 0x2345);
	scriptBytes[3] = __byte_perm(h[2], h[3], 0x2345);
	scriptBytes[4] = __byte_perm(h[3], h[4], 0x2345);
	scriptBytes[5] = __byte_perm(h[4], 0x80, 0x2345);
	scriptBytes[6] = 0;
	scriptBytes[7] = 0;
	scriptBytes[8] = 0;
	scriptBytes[9] = 0;
	scriptBytes[10] = 0;
	scriptBytes[11] = 0;
	scriptBytes[12] = 0;
	scriptBytes[13] = 0;
	scriptBytes[14] = 0;
	scriptBytes[15] = 0xB0;

	SHA256Initialize(s);
	SHA256Transform(s, scriptBytes);

#pragma unroll 8
	for (int i = 0; i < 8; i++)
		s[i] = bswap32(s[i]);

	*(uint64_t*)(s + 8) = 0x80ULL;
	*(uint64_t*)(s + 10) = 0ULL;
	*(uint64_t*)(s + 12) = 0ULL;
	*(uint64_t*)(s + 14) = ripemd160_sizedesc_32;

	RIPEMD160Initialize((uint32_t*)hash);
	RIPEMD160Transform((uint32_t*)hash, s);

}




// ---------------------------------------------------------------------------------
// KECCAK/SHA3
// ---------------------------------------------------------------------------------


typedef union {
	uint8_t b[200];
	uint64_t q[25];
	uint32_t d[50];
} _KECCAK_STATE;

__device__ __constant__ uint64_t _KECCAKF_RNDC[24] = {
	0x0000000000000001ULL, 0x0000000000008082ULL, 0x800000000000808aULL,
	0x8000000080008000ULL, 0x000000000000808bULL, 0x0000000080000001ULL,
	0x8000000080008081ULL, 0x8000000000008009ULL, 0x000000000000008aULL,
	0x0000000000000088ULL, 0x0000000080008009ULL, 0x000000008000000aULL,
	0x000000008000808bULL, 0x800000000000008bULL, 0x8000000000008089ULL,
	0x8000000000008003ULL, 0x8000000000008002ULL, 0x8000000000000080ULL,
	0x000000000000800aULL, 0x800000008000000aULL, 0x8000000080008081ULL,
	0x8000000000008080ULL, 0x0000000080000001ULL, 0x8000000080008008ULL
};

#define ROTL64(a,b) (((a) << (b)) | ((a) >> (64 - b)))

__device__ __noinline__ void _GetHashKeccak160(uint64_t* x, uint64_t* y, uint32_t* hash)
{
	_KECCAK_STATE e;
	uint32_t* X = (uint32_t*)x;
	uint32_t* Y = (uint32_t*)y;
	e.q[8] = 0; e.q[9] = 0; 
	e.q[10] = 0; e.q[11] = 0;
	e.q[12] = 0; e.q[13] = 0; 
	e.q[14] = 0; e.q[15] = 0;
	e.q[16] = 0; e.q[17] = 0; 
	e.q[18] = 0; e.q[19] = 0;
	e.q[20] = 0; e.q[21] = 0; 
	e.q[22] = 0; e.q[23] = 0; 
	e.q[24] = 0;
	e.d[0] = bswap32(X[7]);
	e.d[1] = bswap32(X[6]);
	e.d[2] = bswap32(X[5]);
	e.d[3] = bswap32(X[4]);
	e.d[4] = bswap32(X[3]);
	e.d[5] = bswap32(X[2]);
	e.d[6] = bswap32(X[1]);
	e.d[7] = bswap32(X[0]);
	e.d[8] = bswap32(Y[7]);
	e.d[9] = bswap32(Y[6]);
	e.d[10] = bswap32(Y[5]);
	e.d[11] = bswap32(Y[4]);
	e.d[12] = bswap32(Y[3]);
	e.d[13] = bswap32(Y[2]);
	e.d[14] = bswap32(Y[1]);
	e.d[15] = bswap32(Y[0]);

	uint64_t* s = e.q; 
	e.d[16] ^= 0x01; 
	e.d[33] ^= 0x80000000;
	int i;
	uint64_t v, w, t[5], u[5];
	for (i = 0; i < 24; i++) {
		/* theta: c = a[0,i] ^ a[1,i] ^ .. a[4,i] */
		t[0] = s[0] ^ s[5] ^ s[10] ^ s[15] ^ s[20];
		t[1] = s[1] ^ s[6] ^ s[11] ^ s[16] ^ s[21];
		t[2] = s[2] ^ s[7] ^ s[12] ^ s[17] ^ s[22];
		t[3] = s[3] ^ s[8] ^ s[13] ^ s[18] ^ s[23];
		t[4] = s[4] ^ s[9] ^ s[14] ^ s[19] ^ s[24];
		/* theta: d[i] = c[i+4] ^ ROTL64(c[i+1],1) */
		u[0] = t[4] ^ ROTL64(t[1], 1);
		u[1] = t[0] ^ ROTL64(t[2], 1);
		u[2] = t[1] ^ ROTL64(t[3], 1);
		u[3] = t[2] ^ ROTL64(t[4], 1);
		u[4] = t[3] ^ ROTL64(t[0], 1);
		/* theta: a[0,i], a[1,i], .. a[4,i] ^= d[i] */
		s[0] ^= u[0]; s[5] ^= u[0]; s[10] ^= u[0]; s[15] ^= u[0]; s[20] ^= u[0];
		s[1] ^= u[1]; s[6] ^= u[1]; s[11] ^= u[1]; s[16] ^= u[1]; s[21] ^= u[1];
		s[2] ^= u[2]; s[7] ^= u[2]; s[12] ^= u[2]; s[17] ^= u[2]; s[22] ^= u[2];
		s[3] ^= u[3]; s[8] ^= u[3]; s[13] ^= u[3]; s[18] ^= u[3]; s[23] ^= u[3];
		s[4] ^= u[4]; s[9] ^= u[4]; s[14] ^= u[4]; s[19] ^= u[4]; s[24] ^= u[4];
		/* rho pi: b[..] = ROTL64(a[..], ..) */
		v = s[1];
		s[1] = ROTL64(s[6], 44);
		s[6] = ROTL64(s[9], 20);
		s[9] = ROTL64(s[22], 61);
		s[22] = ROTL64(s[14], 39);
		s[14] = ROTL64(s[20], 18);
		s[20] = ROTL64(s[2], 62);
		s[2] = ROTL64(s[12], 43);
		s[12] = ROTL64(s[13], 25);
		s[13] = ROTL64(s[19], 8);
		s[19] = ROTL64(s[23], 56);
		s[23] = ROTL64(s[15], 41);
		s[15] = ROTL64(s[4], 27);
		s[4] = ROTL64(s[24], 14);
		s[24] = ROTL64(s[21], 2);
		s[21] = ROTL64(s[8], 55);
		s[8] = ROTL64(s[16], 45);
		s[16] = ROTL64(s[5], 36);
		s[5] = ROTL64(s[3], 28);
		s[3] = ROTL64(s[18], 21);
		s[18] = ROTL64(s[17], 15);
		s[17] = ROTL64(s[11], 10);
		s[11] = ROTL64(s[7], 6);
		s[7] = ROTL64(s[10], 3);
		s[10] = ROTL64(v, 1);
		/* chi: a[i,j] ^= ~b[i,j+1] & b[i,j+2] */
		v = s[0]; w = s[1]; s[0] ^= (~w) & s[2]; s[1] ^= (~s[2]) & s[3]; s[2] ^= (~s[3]) & s[4]; s[3] ^= (~s[4]) & v; s[4] ^= (~v) & w;
		v = s[5]; w = s[6]; s[5] ^= (~w) & s[7]; s[6] ^= (~s[7]) & s[8]; s[7] ^= (~s[8]) & s[9]; s[8] ^= (~s[9]) & v; s[9] ^= (~v) & w;
		v = s[10]; w = s[11]; s[10] ^= (~w) & s[12]; s[11] ^= (~s[12]) & s[13]; s[12] ^= (~s[13]) & s[14]; s[13] ^= (~s[14]) & v; s[14] ^= (~v) & w;
		v = s[15]; w = s[16]; s[15] ^= (~w) & s[17]; s[16] ^= (~s[17]) & s[18]; s[17] ^= (~s[18]) & s[19]; s[18] ^= (~s[19]) & v; s[19] ^= (~v) & w;
		v = s[20]; w = s[21]; s[20] ^= (~w) & s[22]; s[21] ^= (~s[22]) & s[23]; s[22] ^= (~s[23]) & s[24]; s[23] ^= (~s[24]) & v; s[24] ^= (~v) & w;
		/* iota: a[0,0] ^= round constant */
		s[0] ^= _KECCAKF_RNDC[i];
	}
	hash[0] = e.d[3];
	hash[1] = e.d[4];
	hash[2] = e.d[5];
	hash[3] = e.d[6];
	hash[4] = e.d[7];
}