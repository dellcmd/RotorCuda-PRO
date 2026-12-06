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
// 256(+64) bits integer CUDA libray for SECPK1
// ---------------------------------------------------------------------------------


#ifndef GRP_SIZE
#define GRP_SIZE 512
#endif



// We need 1 extra block for ModInv
#define NBBLOCK 5
#define BIFULLSIZE 40

// Assembly directives (no ": memory" clobbers so nvcc can schedule freely across registers)
#define UADDO(c, a, b) asm volatile ("add.cc.u64 %0, %1, %2;" : "=l"(c) : "l"(a), "l"(b));
#define UADDC(c, a, b) asm volatile ("addc.cc.u64 %0, %1, %2;" : "=l"(c) : "l"(a), "l"(b));
#define UADD(c, a, b) asm volatile ("addc.u64 %0, %1, %2;" : "=l"(c) : "l"(a), "l"(b));

#define UADDO1(c, a) asm volatile ("add.cc.u64 %0, %0, %1;" : "+l"(c) : "l"(a));
#define UADDC1(c, a) asm volatile ("addc.cc.u64 %0, %0, %1;" : "+l"(c) : "l"(a));
#define UADD1(c, a) asm volatile ("addc.u64 %0, %0, %1;" : "+l"(c) : "l"(a));

#define USUBO(c, a, b) asm volatile ("sub.cc.u64 %0, %1, %2;" : "=l"(c) : "l"(a), "l"(b));
#define USUBC(c, a, b) asm volatile ("subc.cc.u64 %0, %1, %2;" : "=l"(c) : "l"(a), "l"(b));
#define USUB(c, a, b) asm volatile ("subc.u64 %0, %1, %2;" : "=l"(c) : "l"(a), "l"(b));

#define USUBO1(c, a) asm volatile ("sub.cc.u64 %0, %0, %1;" : "+l"(c) : "l"(a));
#define USUBC1(c, a) asm volatile ("subc.cc.u64 %0, %0, %1;" : "+l"(c) : "l"(a));
#define USUB1(c, a) asm volatile ("subc.u64 %0, %0, %1;" : "+l"(c) : "l"(a));

#define UMULLO(lo,a, b) asm volatile ("mul.lo.u64 %0, %1, %2;" : "=l"(lo) : "l"(a), "l"(b));
#define UMULHI(hi,a, b) asm volatile ("mul.hi.u64 %0, %1, %2;" : "=l"(hi) : "l"(a), "l"(b));
#define MADDO(r,a,b,c) asm volatile ("mad.hi.cc.u64 %0, %1, %2, %3;" : "=l"(r) : "l"(a), "l"(b), "l"(c));
#define MADDC(r,a,b,c) asm volatile ("madc.hi.cc.u64 %0, %1, %2, %3;" : "=l"(r) : "l"(a), "l"(b), "l"(c));
#define MADD(r,a,b,c) asm volatile ("madc.hi.u64 %0, %1, %2, %3;" : "=l"(r) : "l"(a), "l"(b), "l"(c));
#define MADDS(r,a,b,c) asm volatile ("madc.hi.s64 %0, %1, %2, %3;" : "=l"(r) : "l"(a), "l"(b), "l"(c));

// Native 32-bit PTX ops from RCGpuUtils.h (matches sm_89 32-bit IMAD.WIDE pipelines)
#define rc_add_cc_32(res, a, b)     asm volatile ("add.cc.u32 %0, %1, %2;" : "=r"(res) : "r"(a), "r"(b));
#define rc_addc_cc_32(res, a, b)    asm volatile ("addc.cc.u32 %0, %1, %2;" : "=r"(res) : "r"(a), "r"(b));
#define rc_addc_32(res, a, b)       asm volatile ("addc.u32 %0, %1, %2;" : "=r"(res) : "r"(a), "r"(b));
#define rc_sub_cc_32(res, a, b)     asm volatile ("sub.cc.u32 %0, %1, %2;" : "=r"(res) : "r"(a), "r"(b));
#define rc_subc_cc_32(res, a, b)    asm volatile ("subc.cc.u32 %0, %1, %2;" : "=r"(res) : "r"(a), "r"(b));
#define rc_subc_32(res, a, b)       asm volatile ("subc.u32 %0, %1, %2;" : "=r"(res) : "r"(a), "r"(b));
#define rc_mul_wide_32(res, a, b)   asm volatile ("mul.wide.u32 %0, %1, %2;" : "=l"(res) : "r"(a), "r"(b));
#define rc_mad_wide_32(res, a, b, c) asm volatile ("mad.wide.u32 %0, %1, %2, %3;" : "=l"(res) : "r"(a), "r"(b), "l"(c));
#define rc_mad_lo_32(res, a, b, c)  asm volatile ("mad.lo.u32 %0, %1, %2, %3;" : "=r"(res) : "r"(a), "r"(b), "r"(c));
#define rc_madc_lo_32(res, a, b, c) asm volatile ("madc.lo.u32 %0, %1, %2, %3;" : "=r"(res) : "r"(a), "r"(b), "r"(c));
#define RC_P_INV32 0x000003D1u

// SECPK1 endomorphism constants
//__device__ __constant__ uint64_t _beta[] = { 0xC1396C28719501EEULL, 0x9CF0497512F58995ULL, 0x6E64479EAC3434E9ULL, 0x7AE96A2B657C0710ULL };
//__device__ __constant__ uint64_t _beta2[] = { 0x3EC693D68E6AFA40ULL, 0x630FB68AED0A766AULL, 0x919BB86153CBCB16ULL, 0x851695D49A83F8EFULL };

#define HSIZE (GRP_SIZE / 2 - 1)

// 64bits lsb negative inverse of P (mod 2^64)
#define MM64 0xD838091DD2253531ULL
// ---------------------------------------------------------------------------------------

#define _IsPositive(x) (((int64_t)(x[4]))>=0LL)
#define _IsNegative(x) (((int64_t)(x[4]))<0LL)
#define _IsEqual(a,b)  ((a[4] == b[4]) && (a[3] == b[3]) && (a[2] == b[2]) && (a[1] == b[1]) && (a[0] == b[0]))
#define _IsZero(a)     ((a[4] | a[3] | a[2] | a[1] | a[0]) == 0ULL)
#define _IsOne(a)      ((a[4] == 0ULL) && (a[3] == 0ULL) && (a[2] == 0ULL) && (a[1] == 0ULL) && (a[0] == 1ULL))

#define IDX threadIdx.x

#define __sright128(a,b,n) ((a)>>(n))|((b)<<(64-(n)))
#define __sleft128(a,b,n) ((b)<<(n))|((a)>>(64-(n)))

// ---------------------------------------------------------------------------------------

#define AddP(r) { \
  UADDO1(r[0], 0xFFFFFFFEFFFFFC2FULL); \
  UADDC1(r[1], 0xFFFFFFFFFFFFFFFFULL); \
  UADDC1(r[2], 0xFFFFFFFFFFFFFFFFULL); \
  UADDC1(r[3], 0xFFFFFFFFFFFFFFFFULL); \
  UADD1(r[4], 0ULL);}

// ---------------------------------------------------------------------------------------

#define SubP(r) { \
  USUBO1(r[0], 0xFFFFFFFEFFFFFC2FULL); \
  USUBC1(r[1], 0xFFFFFFFFFFFFFFFFULL); \
  USUBC1(r[2], 0xFFFFFFFFFFFFFFFFULL); \
  USUBC1(r[3], 0xFFFFFFFFFFFFFFFFULL); \
  USUB1(r[4], 0ULL);}

// ---------------------------------------------------------------------------------------

#define Sub2(r,a,b)  {\
  USUBO(r[0], a[0], b[0]); \
  USUBC(r[1], a[1], b[1]); \
  USUBC(r[2], a[2], b[2]); \
  USUBC(r[3], a[3], b[3]); \
  USUB(r[4], a[4], b[4]);}

// ---------------------------------------------------------------------------------------

#define Sub1(r,a) {\
  USUBO1(r[0], a[0]); \
  USUBC1(r[1], a[1]); \
  USUBC1(r[2], a[2]); \
  USUBC1(r[3], a[3]); \
  USUB1(r[4], a[4]);}

// ---------------------------------------------------------------------------------------

#define Neg(r) {\
USUBO(r[0],0ULL,r[0]); \
USUBC(r[1],0ULL,r[1]); \
USUBC(r[2],0ULL,r[2]); \
USUBC(r[3],0ULL,r[3]); \
USUB(r[4],0ULL,r[4]); }

// ---------------------------------------------------------------------------------------

#define UMult(r, a, b) {\
  UMULLO(r[0],a[0],b); \
  UMULLO(r[1],a[1],b); \
  MADDO(r[1], a[0],b,r[1]); \
  UMULLO(r[2],a[2], b); \
  MADDC(r[2], a[1], b, r[2]); \
  UMULLO(r[3],a[3], b); \
  MADDC(r[3], a[2], b, r[3]); \
  MADD(r[4], a[3], b, 0ULL);}

// ---------------------------------------------------------------------------------------

#define Load(r, a) {\
  (r)[0] = (a)[0]; \
  (r)[1] = (a)[1]; \
  (r)[2] = (a)[2]; \
  (r)[3] = (a)[3]; \
  (r)[4] = (a)[4];}

// ---------------------------------------------------------------------------------------

#define _LoadI64(r, a) {\
  (r)[0] = a; \
  (r)[1] = a>>63; \
  (r)[2] = (r)[1]; \
  (r)[3] = (r)[1]; \
  (r)[4] = (r)[1];}
// ---------------------------------------------------------------------------------------

#define Load256(r, a) {\
  (r)[0] = (a)[0]; \
  (r)[1] = (a)[1]; \
  (r)[2] = (a)[2]; \
  (r)[3] = (a)[3];}

// ---------------------------------------------------------------------------------------

#define Load256A(r, a) {\
  (r)[0] = (a)[IDX]; \
  (r)[1] = (a)[IDX+blockDim.x]; \
  (r)[2] = (a)[IDX+2*blockDim.x]; \
  (r)[3] = (a)[IDX+3*blockDim.x];}

// ---------------------------------------------------------------------------------------

#define Store256A(r, a) {\
  (r)[IDX] = (a)[0]; \
  (r)[IDX+blockDim.x] = (a)[1]; \
  (r)[IDX+2*blockDim.x] = (a)[2]; \
  (r)[IDX+3*blockDim.x] = (a)[3];}

// ---------------------------------------------------------------------------------------

__device__ void ShiftR62(uint64_t *r)
{

    r[0] = (r[1] << 2) | (r[0] >> 62);
    r[1] = (r[2] << 2) | (r[1] >> 62);
    r[2] = (r[3] << 2) | (r[2] >> 62);
    r[3] = (r[4] << 2) | (r[3] >> 62);
    // With sign extent
    r[4] = (int64_t)(r[4]) >> 62;

}

__device__ void ShiftR62(uint64_t dest[5], uint64_t r[5], uint64_t carry)
{

    dest[0] = (r[1] << 2) | (r[0] >> 62);
    dest[1] = (r[2] << 2) | (r[1] >> 62);
    dest[2] = (r[3] << 2) | (r[2] >> 62);
    dest[3] = (r[4] << 2) | (r[3] >> 62);
    dest[4] = (carry << 2) | (r[4] >> 62);

}

// ---------------------------------------------------------------------------------------

__device__ void IMult(uint64_t *r, uint64_t *a, int64_t b)
{

    uint64_t t[NBBLOCK];

    // Make b positive
    if (b < 0) {
        b = -b;
        USUBO(t[0], 0ULL, a[0]);
        USUBC(t[1], 0ULL, a[1]);
        USUBC(t[2], 0ULL, a[2]);
        USUBC(t[3], 0ULL, a[3]);
        USUB(t[4], 0ULL, a[4]);
    } else {
        Load(t, a);
    }

    UMULLO(r[0], t[0], b);
    UMULLO(r[1], t[1], b);
    MADDO(r[1], t[0], b, r[1]);
    UMULLO(r[2], t[2], b);
    MADDC(r[2], t[1], b, r[2]);
    UMULLO(r[3], t[3], b);
    MADDC(r[3], t[2], b, r[3]);
    UMULLO(r[4], t[4], b);
    MADD(r[4], t[3], b, r[4]);

}

__device__ uint64_t IMultC(uint64_t *r, uint64_t *a, int64_t b)
{

    uint64_t t[NBBLOCK];
    uint64_t carry;

    // Make b positive
    if (b < 0) {
        b = -b;
        USUBO(t[0], 0ULL, a[0]);
        USUBC(t[1], 0ULL, a[1]);
        USUBC(t[2], 0ULL, a[2]);
        USUBC(t[3], 0ULL, a[3]);
        USUB(t[4], 0ULL, a[4]);
    } else {
        Load(t, a);
    }

    UMULLO(r[0], t[0], b);
    UMULLO(r[1], t[1], b);
    MADDO(r[1], t[0], b, r[1]);
    UMULLO(r[2], t[2], b);
    MADDC(r[2], t[1], b, r[2]);
    UMULLO(r[3], t[3], b);
    MADDC(r[3], t[2], b, r[3]);
    UMULLO(r[4], t[4], b);
    MADDC(r[4], t[3], b, r[4]);
    MADDS(carry, t[4], b, 0ULL);

    return carry;

}

// ---------------------------------------------------------------------------------------

__device__ void MulP(uint64_t *r, uint64_t a)
{

    uint64_t ah;
    uint64_t al;

    UMULLO(al, a, 0x1000003D1ULL);
    UMULHI(ah, a, 0x1000003D1ULL);

    USUBO(r[0], 0ULL, al);
    USUBC(r[1], 0ULL, ah);
    USUBC(r[2], 0ULL, 0ULL);
    USUBC(r[3], 0ULL, 0ULL);
    USUB(r[4], a, 0ULL);

}

// ---------------------------------------------------------------------------------------

__device__ __forceinline__ void ModNeg256(uint64_t *r, const uint64_t *a)
{
    USUBO(r[0], 0xFFFFFFFEFFFFFC2FULL, a[0]);
    USUBC(r[1], 0xFFFFFFFFFFFFFFFFULL, a[1]);
    USUBC(r[2], 0xFFFFFFFFFFFFFFFFULL, a[2]);
    USUB(r[3], 0xFFFFFFFFFFFFFFFFULL, a[3]);
}

// ---------------------------------------------------------------------------------------

__device__ __forceinline__ void ModNeg256(uint64_t *r)
{
    USUBO(r[0], 0xFFFFFFFEFFFFFC2FULL, r[0]);
    USUBC(r[1], 0xFFFFFFFFFFFFFFFFULL, r[1]);
    USUBC(r[2], 0xFFFFFFFFFFFFFFFFULL, r[2]);
    USUB(r[3], 0xFFFFFFFFFFFFFFFFULL, r[3]);
}

// ---------------------------------------------------------------------------------------

__device__ __forceinline__ void ModSub256(uint64_t *r, const uint64_t *a, const uint64_t *b)
{
    uint32_t borrow;
    USUBO(r[0], a[0], b[0]);
    USUBC(r[1], a[1], b[1]);
    USUBC(r[2], a[2], b[2]);
    USUBC(r[3], a[3], b[3]);
    rc_subc_32(borrow, 0u, 0u);
    uint64_t c = ((uint64_t)(borrow & 1u) << 32) | (uint64_t)(borrow & RC_P_INV32);
    USUBO1(r[0], c);
    USUBC1(r[1], 0ULL);
    USUBC1(r[2], 0ULL);
    USUB1(r[3], 0ULL);
}

// ---------------------------------------------------------------------------------------

__device__ __forceinline__ void ModSub256(uint64_t *r, const uint64_t *b)
{
    uint32_t borrow;
    USUBO(r[0], r[0], b[0]);
    USUBC(r[1], r[1], b[1]);
    USUBC(r[2], r[2], b[2]);
    USUBC(r[3], r[3], b[3]);
    rc_subc_32(borrow, 0u, 0u);
    uint64_t c = ((uint64_t)(borrow & 1u) << 32) | (uint64_t)(borrow & RC_P_INV32);
    USUBO1(r[0], c);
    USUBC1(r[1], 0ULL);
    USUBC1(r[2], 0ULL);
    USUB1(r[3], 0ULL);
}

// Compute only parity (bit 0) of (a - b) mod p without full 256-bit reduction
__device__ __forceinline__ uint8_t ModSub256isOdd(const uint64_t *a, const uint64_t *b)
{
    uint64_t t0, t1, t2, t3;
    uint32_t borrow;
    USUBO(t0, a[0], b[0]);
    USUBC(t1, a[1], b[1]);
    USUBC(t2, a[2], b[2]);
    USUBC(t3, a[3], b[3]);
    rc_subc_32(borrow, 0u, 0u);
    (void)t1; (void)t2; (void)t3;
    return (uint8_t)(((uint32_t)t0 ^ borrow) & 1u);
}

// ---------------------------------------------------------------------------------------

__device__ __forceinline__ uint32_t ctz(uint64_t x)
{
    uint32_t n;
    asm("{\n\t"
        " .reg .u64 tmp;\n\t"
        " brev.b64 tmp, %1;\n\t"
        " clz.b64 %0, tmp;\n\t"
        "}"
        : "=r"(n) : "l"(x));
    return n;
}

// ---------------------------------------------------------------------------------------
#define SWAP(tmp,x,y) tmp = x; x = y; y = tmp;
#define MSK62 0x3FFFFFFFFFFFFFFF

__device__ void _DivStep62(uint64_t u[5], uint64_t v[5],
                           int32_t *pos,
                           int64_t *uu, int64_t *uv,
                           int64_t *vu, int64_t *vv)
{


    // u' = (uu*u + uv*v) >> bitCount
    // v' = (vu*u + vv*v) >> bitCount
    // Do not maintain a matrix for r and s, the number of
    // 'added P' can be easily calculated

    *uu = 1; *uv = 0;
    *vu = 0; *vv = 1;

    uint32_t bitCount = 62;
    uint32_t zeros;
    uint64_t u0 = u[0];
    uint64_t v0 = v[0];

    // Extract 64 MSB of u and v
    // u and v must be positive
    uint64_t uh, vh;
    int64_t w, x, y, z;
    bitCount = 62;

    while (*pos > 0 && (u[*pos] | v[*pos]) == 0)
        (*pos)--;
    if (*pos == 0) {

        uh = u[0];
        vh = v[0];

    } else {

        uint32_t s = __clzll(u[*pos] | v[*pos]);
        if (s == 0) {
            uh = u[*pos];
            vh = v[*pos];
        } else {
            uh = __sleft128(u[*pos - 1], u[*pos], s);
            vh = __sleft128(v[*pos - 1], v[*pos], s);
        }

    }


    while (true) {

        // Use a sentinel bit to count zeros only up to bitCount
        zeros = ctz(v0 | (1ULL << bitCount));

        v0 >>= zeros;
        vh >>= zeros;
        *uu <<= zeros;
        *uv <<= zeros;
        bitCount -= zeros;

        if (bitCount == 0)
            break;

        if (vh < uh) {
            SWAP(w, uh, vh);
            SWAP(x, u0, v0);
            SWAP(y, *uu, *vu);
            SWAP(z, *uv, *vv);
        }

        vh -= uh;
        v0 -= u0;
        *vv -= *uv;
        *vu -= *uu;

    }

}

__device__ void MatrixVecMulHalf(uint64_t dest[5], uint64_t u[5], uint64_t v[5], int64_t _11, int64_t _12, uint64_t *carry)
{

    uint64_t t1[NBBLOCK];
    uint64_t t2[NBBLOCK];
    uint64_t c1, c2;

    c1 = IMultC(t1, u, _11);
    c2 = IMultC(t2, v, _12);

    UADDO(dest[0], t1[0], t2[0]);
    UADDC(dest[1], t1[1], t2[1]);
    UADDC(dest[2], t1[2], t2[2]);
    UADDC(dest[3], t1[3], t2[3]);
    UADDC(dest[4], t1[4], t2[4]);
    UADD(*carry, c1, c2);

}

__device__ void MatrixVecMul(uint64_t u[5], uint64_t v[5], int64_t _11, int64_t _12, int64_t _21, int64_t _22)
{

    uint64_t t1[NBBLOCK];
    uint64_t t2[NBBLOCK];
    uint64_t t3[NBBLOCK];
    uint64_t t4[NBBLOCK];

    IMult(t1, u, _11);
    IMult(t2, v, _12);
    IMult(t3, u, _21);
    IMult(t4, v, _22);

    UADDO(u[0], t1[0], t2[0]);
    UADDC(u[1], t1[1], t2[1]);
    UADDC(u[2], t1[2], t2[2]);
    UADDC(u[3], t1[3], t2[3]);
    UADD(u[4], t1[4], t2[4]);

    UADDO(v[0], t3[0], t4[0]);
    UADDC(v[1], t3[1], t4[1]);
    UADDC(v[2], t3[2], t4[2]);
    UADDC(v[3], t3[3], t4[3]);
    UADD(v[4], t3[4], t4[4]);

}

__device__ uint64_t AddCh(uint64_t r[5], uint64_t a[5], uint64_t carry)
{

    uint64_t carryOut;

    UADDO1(r[0], a[0]);
    UADDC1(r[1], a[1]);
    UADDC1(r[2], a[2]);
    UADDC1(r[3], a[3]);
    UADDC1(r[4], a[4]);
    UADD(carryOut, carry, 0ULL);

    return carryOut;

}

// ---------------------------------------------------------------------------------------
// Fast 32-bit Bernstein-Yang ModInv ported from RCGpuUtils.h (RetiredCoder)
// ---------------------------------------------------------------------------------------
#ifndef USE_RC_INV
#define USE_RC_INV 1
#endif

#if USE_RC_INV
__device__ __forceinline__ void rc_add_288(uint32_t* res, const uint32_t* val1, const uint32_t* val2)
{
    rc_add_cc_32(res[0], val1[0], val2[0]);
    rc_addc_cc_32(res[1], val1[1], val2[1]);
    rc_addc_cc_32(res[2], val1[2], val2[2]);
    rc_addc_cc_32(res[3], val1[3], val2[3]);
    rc_addc_cc_32(res[4], val1[4], val2[4]);
    rc_addc_cc_32(res[5], val1[5], val2[5]);
    rc_addc_cc_32(res[6], val1[6], val2[6]);
    rc_addc_cc_32(res[7], val1[7], val2[7]);
    rc_addc_32(res[8], val1[8], val2[8]);
}

__device__ __forceinline__ void rc_neg_288(uint32_t* res)
{
    rc_sub_cc_32(res[0], 0u, res[0]);
    rc_subc_cc_32(res[1], 0u, res[1]);
    rc_subc_cc_32(res[2], 0u, res[2]);
    rc_subc_cc_32(res[3], 0u, res[3]);
    rc_subc_cc_32(res[4], 0u, res[4]);
    rc_subc_cc_32(res[5], 0u, res[5]);
    rc_subc_cc_32(res[6], 0u, res[6]);
    rc_subc_cc_32(res[7], 0u, res[7]);
    rc_subc_32(res[8], 0u, res[8]);
}

__device__ __forceinline__ void rc_mul_288_by_i32(uint32_t* res, const uint32_t* val288, int ival32)
{
    uint32_t val32 = (uint32_t)abs(ival32);
    uint64_t tmp64[4];
    uint32_t* tmp = (uint32_t*)tmp64;
    uint64_t* r32 = (uint64_t*)res;
    rc_mul_wide_32(r32[0], val288[0], val32);
    rc_mul_wide_32(r32[1], val288[2], val32);
    rc_mul_wide_32(r32[2], val288[4], val32);
    rc_mul_wide_32(r32[3], val288[6], val32);
    rc_mul_wide_32(tmp64[0], val288[1], val32);
    rc_mul_wide_32(tmp64[1], val288[3], val32);
    rc_mul_wide_32(tmp64[2], val288[5], val32);
    rc_mul_wide_32(tmp64[3], val288[7], val32);

    rc_add_cc_32(res[1], res[1], tmp[0]);
    rc_addc_cc_32(res[2], res[2], tmp[1]);
    rc_addc_cc_32(res[3], res[3], tmp[2]);
    rc_addc_cc_32(res[4], res[4], tmp[3]);
    rc_addc_cc_32(res[5], res[5], tmp[4]);
    rc_addc_cc_32(res[6], res[6], tmp[5]);
    rc_addc_cc_32(res[7], res[7], tmp[6]);
    rc_madc_lo_32(res[8], val288[8], val32, tmp[7]);

    if (ival32 < 0)
        rc_neg_288(res);
}

__device__ __forceinline__ void rc_set_288_i32(uint32_t* res, int val)
{
    res[0] = (uint32_t)val;
    res[1] = (val < 0) ? 0xFFFFFFFFu : 0u;
    res[2] = res[1]; res[3] = res[1]; res[4] = res[1];
    res[5] = res[1]; res[6] = res[1]; res[7] = res[1]; res[8] = res[1];
}

__device__ __forceinline__ void rc_mul_P_by_32(uint32_t* res, uint32_t val)
{
    __align__(8) uint32_t tmp[3];
    rc_mul_wide_32(*(uint64_t*)tmp, val, RC_P_INV32);
    rc_add_cc_32(tmp[1], tmp[1], val);
    rc_addc_32(tmp[2], 0u, 0u);

    rc_sub_cc_32(res[0], 0u, tmp[0]);
    rc_subc_cc_32(res[1], 0u, tmp[1]);
    rc_subc_cc_32(res[2], 0u, tmp[2]);
    rc_subc_cc_32(res[3], 0u, 0u);
    rc_subc_cc_32(res[4], 0u, 0u);
    rc_subc_cc_32(res[5], 0u, 0u);
    rc_subc_cc_32(res[6], 0u, 0u);
    rc_subc_cc_32(res[7], 0u, 0u);
    rc_subc_32(res[8], val, 0u);
}

__device__ __forceinline__ void rc_shiftR_288_by_30(uint32_t* res)
{
    res[0] = __funnelshift_r(res[0], res[1], 30);
    res[1] = __funnelshift_r(res[1], res[2], 30);
    res[2] = __funnelshift_r(res[2], res[3], 30);
    res[3] = __funnelshift_r(res[3], res[4], 30);
    res[4] = __funnelshift_r(res[4], res[5], 30);
    res[5] = __funnelshift_r(res[5], res[6], 30);
    res[6] = __funnelshift_r(res[6], res[7], 30);
    res[7] = __funnelshift_r(res[7], res[8], 30);
    res[8] = (uint32_t)(((int)res[8]) >> 30);
}

__device__ __forceinline__ void rc_add_288_P(uint32_t* res)
{
    rc_add_cc_32(res[0], res[0], 0xFFFFFC2Fu);
    rc_addc_cc_32(res[1], res[1], 0xFFFFFFFEu);
    rc_addc_cc_32(res[2], res[2], 0xFFFFFFFFu);
    rc_addc_cc_32(res[3], res[3], 0xFFFFFFFFu);
    rc_addc_cc_32(res[4], res[4], 0xFFFFFFFFu);
    rc_addc_cc_32(res[5], res[5], 0xFFFFFFFFu);
    rc_addc_cc_32(res[6], res[6], 0xFFFFFFFFu);
    rc_addc_cc_32(res[7], res[7], 0xFFFFFFFFu);
    rc_addc_32(res[8], res[8], 0u);
}

__device__ __forceinline__ void rc_sub_288_P(uint32_t* res)
{
    rc_sub_cc_32(res[0], res[0], 0xFFFFFC2Fu);
    rc_subc_cc_32(res[1], res[1], 0xFFFFFFFEu);
    rc_subc_cc_32(res[2], res[2], 0xFFFFFFFFu);
    rc_subc_cc_32(res[3], res[3], 0xFFFFFFFFu);
    rc_subc_cc_32(res[4], res[4], 0xFFFFFFFFu);
    rc_subc_cc_32(res[5], res[5], 0xFFFFFFFFu);
    rc_subc_cc_32(res[6], res[6], 0xFFFFFFFFu);
    rc_subc_cc_32(res[7], res[7], 0xFFFFFFFFu);
    rc_subc_32(res[8], res[8], 0u);
}

#define RC_APPLY_DIV_SHIFT() matrix[0] <<= index; matrix[1] <<= index; kbnt -= index; _val >>= index;
#define RC_DO_INV_STEP()     { kbnt = -kbnt; int tmpi = -_modp; _modp = _val; _val = tmpi; tmpi = -matrix[0]; \
                               matrix[0] = matrix[2]; matrix[2] = tmpi; tmpi = -matrix[1]; matrix[1] = matrix[3]; matrix[3] = tmpi; }

__device__ __noinline__ void _ModInv(uint64_t *R)
{
    uint32_t* res = (uint32_t*)R;
    int matrix[4], _val, _modp, index, cnt, mx, kbnt;
    __align__(8) uint32_t modp[9];
    __align__(8) uint32_t val[9];
    __align__(8) uint32_t a[9];
    __align__(8) uint32_t tmp[4][10];

    ((uint64_t*)modp)[0] = 0xFFFFFFFEFFFFFC2FULL;
    ((uint64_t*)modp)[1] = 0xFFFFFFFFFFFFFFFFULL;
    ((uint64_t*)modp)[2] = 0xFFFFFFFFFFFFFFFFULL;
    ((uint64_t*)modp)[3] = 0xFFFFFFFFFFFFFFFFULL;
    modp[8] = 0u;
    res[8] = 0u; res[9] = 0u;
    val[0] = res[0]; val[1] = res[1]; val[2] = res[2]; val[3] = res[3];
    val[4] = res[4]; val[5] = res[5]; val[6] = res[6]; val[7] = res[7];
    val[8] = 0u;
    matrix[0] = matrix[3] = 1;
    matrix[1] = matrix[2] = 0;
    kbnt = -1;
    _val = (int)res[0];
    _modp = (int)0xFFFFFC2Fu;
    index = __ffs(_val | 0x40000000) - 1;
    RC_APPLY_DIV_SHIFT();
    cnt = 30 - index;
    while (cnt > 0) {
        if (kbnt < 0) RC_DO_INV_STEP();
        mx = (kbnt + 1 < cnt) ? 31 - kbnt : 32 - cnt;
        int32_t mul = (-_modp * _val) & 7;
        mul &= (int32_t)(0xFFFFFFFFu >> mx);
        _val += _modp * mul;
        matrix[2] += matrix[0] * mul;
        matrix[3] += matrix[1] * mul;
        index = __ffs(_val | (1 << cnt)) - 1;
        RC_APPLY_DIV_SHIFT();
        cnt -= index;
    }
    rc_mul_288_by_i32(tmp[0], modp, matrix[0]);
    rc_mul_288_by_i32(tmp[1], val, matrix[1]);
    rc_mul_288_by_i32(tmp[2], modp, matrix[2]);
    rc_mul_288_by_i32(tmp[3], val, matrix[3]);
    rc_add_288(modp, tmp[0], tmp[1]);
    rc_shiftR_288_by_30(modp);
    rc_add_288(val, tmp[2], tmp[3]);
    rc_shiftR_288_by_30(val);
    rc_set_288_i32(tmp[1], matrix[1]);
    rc_set_288_i32(tmp[3], matrix[3]);
    rc_mul_P_by_32(res, (tmp[1][0] * 0xD2253531u) & 0x3FFFFFFFu);
    rc_add_288(res, res, tmp[1]);
    rc_shiftR_288_by_30(res);
    rc_mul_P_by_32(a, (tmp[3][0] * 0xD2253531u) & 0x3FFFFFFFu);
    rc_add_288(a, a, tmp[3]);
    rc_shiftR_288_by_30(a);
    while (1) {
        matrix[0] = matrix[3] = 1;
        matrix[1] = matrix[2] = 0;
        _val = (int)val[0];
        _modp = (int)modp[0];
        index = __ffs(_val | 0x40000000) - 1;
        RC_APPLY_DIV_SHIFT();
        cnt = 30 - index;
        while (cnt > 0) {
            if (kbnt < 0) RC_DO_INV_STEP();
            mx = (kbnt + 1 < cnt) ? 31 - kbnt : 32 - cnt;
            int32_t mul = (-_modp * _val) & 7;
            mul &= (int32_t)(0xFFFFFFFFu >> mx);
            _val += _modp * mul;
            matrix[2] += matrix[0] * mul;
            matrix[3] += matrix[1] * mul;
            index = __ffs(_val | (1 << cnt)) - 1;
            RC_APPLY_DIV_SHIFT();
            cnt -= index;
        }
        rc_mul_288_by_i32(tmp[0], modp, matrix[0]);
        rc_mul_288_by_i32(tmp[1], val, matrix[1]);
        rc_mul_288_by_i32(tmp[2], modp, matrix[2]);
        rc_mul_288_by_i32(tmp[3], val, matrix[3]);
        rc_add_288(modp, tmp[0], tmp[1]);
        rc_shiftR_288_by_30(modp);
        rc_add_288(val, tmp[2], tmp[3]);
        rc_shiftR_288_by_30(val);
        rc_mul_288_by_i32(tmp[0], res, matrix[0]);
        rc_mul_288_by_i32(tmp[1], a, matrix[1]);

        if ((val[0] | val[1] | val[2] | val[3] | val[4] | val[5] | val[6] | val[7]) == 0u)
            break;

        rc_mul_288_by_i32(tmp[2], res, matrix[2]);
        rc_mul_288_by_i32(tmp[3], a, matrix[3]);
        rc_mul_P_by_32(res, ((tmp[0][0] + tmp[1][0]) * 0xD2253531u) & 0x3FFFFFFFu);
        rc_add_288(res, res, tmp[0]);
        rc_add_288(res, res, tmp[1]);
        rc_shiftR_288_by_30(res);
        rc_mul_P_by_32(a, ((tmp[2][0] + tmp[3][0]) * 0xD2253531u) & 0x3FFFFFFFu);
        rc_add_288(a, a, tmp[2]);
        rc_add_288(a, a, tmp[3]);
        rc_shiftR_288_by_30(a);
    }
    rc_mul_P_by_32(res, ((tmp[0][0] + tmp[1][0]) * 0xD2253531u) & 0x3FFFFFFFu);
    rc_add_288(res, res, tmp[0]);
    rc_add_288(res, res, tmp[1]);
    rc_shiftR_288_by_30(res);
    if ((int)modp[8] < 0)
        rc_neg_288(res);
    while ((int)res[8] < 0)
        rc_add_288_P(res);
    while ((int)res[8] > 0)
        rc_sub_288_P(res);
    R[4] = 0ULL;
}
#else
__device__ __noinline__ void _ModInv(uint64_t *R)
{

    // Compute modular inverse of R mop P (using 320bits signed integer)
    // 0 < this < P  , P must be odd
    // Return 0 if no inverse
    // See IntMod.cpp for more info.

    int64_t  uu, uv, vu, vv;
    uint64_t mr0, ms0;
    int32_t  pos = NBBLOCK - 1;

    uint64_t u[NBBLOCK];
    uint64_t v[NBBLOCK];
    uint64_t r[NBBLOCK];
    uint64_t s[NBBLOCK];
    uint64_t tr[NBBLOCK];
    uint64_t ts[NBBLOCK];
    uint64_t r0[NBBLOCK];
    uint64_t s0[NBBLOCK];
    uint64_t carryR;
    uint64_t carryS;

    u[0] = 0xFFFFFFFEFFFFFC2F;
    u[1] = 0xFFFFFFFFFFFFFFFF;
    u[2] = 0xFFFFFFFFFFFFFFFF;
    u[3] = 0xFFFFFFFFFFFFFFFF;
    u[4] = 0;
    Load(v, R);
    r[0] = 0; s[0] = 1;
    r[1] = 0; s[1] = 0;
    r[2] = 0; s[2] = 0;
    r[3] = 0; s[3] = 0;
    r[4] = 0; s[4] = 0;

    // Delayed right shift 62bits

    // DivStep loop -------------------------------

    while (true) {

        _DivStep62(u, v, &pos, &uu, &uv, &vu, &vv);

        MatrixVecMul(u, v, uu, uv, vu, vv);

        if (_IsNegative(u)) {
            Neg(u);
            uu = -uu;
            uv = -uv;
        }
        if (_IsNegative(v)) {
            Neg(v);
            vu = -vu;
            vv = -vv;
        }

        ShiftR62(u);
        ShiftR62(v);

        // Update r
        MatrixVecMulHalf(tr, r, s, uu, uv, &carryR);
        mr0 = (tr[0] * MM64) & MSK62;
        MulP(r0, mr0);
        carryR = AddCh(tr, r0, carryR);

        if (_IsZero(v)) {

            ShiftR62(r, tr, carryR);
            break;

        } else {

            // Update s
            MatrixVecMulHalf(ts, r, s, vu, vv, &carryS);
            ms0 = (ts[0] * MM64) & MSK62;
            MulP(s0, ms0);
            carryS = AddCh(ts, s0, carryS);

        }

        ShiftR62(r, tr, carryR);
        ShiftR62(s, ts, carryS);

    }

    // u ends with gcd
    if (!_IsOne(u)) {
        // No inverse
        R[0] = 0ULL;
        R[1] = 0ULL;
        R[2] = 0ULL;
        R[3] = 0ULL;
        R[4] = 0ULL;
        return;
    }

    while (_IsNegative(r))
        AddP(r);
    while (!_IsNegative(r))
        SubP(r);
    AddP(r);

    Load(R, r);

}
#endif

// ---------------------------------------------------------------------------------------
// Compute a*b*(mod n)
// a and b must be lower than n
// ---------------------------------------------------------------------------------------

// ---------------------------------------------------------------------------------------
// Fast zero-spill 32-bit PTX secp256k1 512->256 reduction (streaming mad.wide.u32 P0inv)
// ---------------------------------------------------------------------------------------

// Streaming zero-spill 256-bit * 0x1000003D1 using mad.wide.u32 (2 temp regs, 0 spills)
__device__ __forceinline__ void rc_mul_256_by_P0inv(uint32_t* res, const uint32_t* val)
{
    uint64_t acc;
    rc_mul_wide_32(acc, val[0], RC_P_INV32); res[0] = (uint32_t)acc;
    rc_mad_wide_32(acc, val[1], RC_P_INV32, (uint64_t)(uint32_t)(acc >> 32)); res[1] = (uint32_t)acc;
    rc_mad_wide_32(acc, val[2], RC_P_INV32, (uint64_t)(uint32_t)(acc >> 32)); res[2] = (uint32_t)acc;
    rc_mad_wide_32(acc, val[3], RC_P_INV32, (uint64_t)(uint32_t)(acc >> 32)); res[3] = (uint32_t)acc;
    rc_mad_wide_32(acc, val[4], RC_P_INV32, (uint64_t)(uint32_t)(acc >> 32)); res[4] = (uint32_t)acc;
    rc_mad_wide_32(acc, val[5], RC_P_INV32, (uint64_t)(uint32_t)(acc >> 32)); res[5] = (uint32_t)acc;
    rc_mad_wide_32(acc, val[6], RC_P_INV32, (uint64_t)(uint32_t)(acc >> 32)); res[6] = (uint32_t)acc;
    rc_mad_wide_32(acc, val[7], RC_P_INV32, (uint64_t)(uint32_t)(acc >> 32)); res[7] = (uint32_t)acc;
    res[8] = (uint32_t)(acc >> 32);

    rc_add_cc_32(res[1], res[1], val[0]);
    rc_addc_cc_32(res[2], res[2], val[1]);
    rc_addc_cc_32(res[3], res[3], val[2]);
    rc_addc_cc_32(res[4], res[4], val[3]);
    rc_addc_cc_32(res[5], res[5], val[4]);
    rc_addc_cc_32(res[6], res[6], val[5]);
    rc_addc_cc_32(res[7], res[7], val[6]);
    rc_addc_cc_32(res[8], res[8], val[7]);
    rc_addc_32(res[9], 0u, 0u);
}

// Fast zero-spill 512-bit -> 256-bit secp256k1 reduction via streaming mad.wide.u32 P0inv
__device__ __forceinline__ void rc_reduce_512(uint64_t* res, uint64_t* buff)
{
    uint64_t tmp[5], tmp2[2], acc;
    rc_mul_256_by_P0inv((uint32_t*)tmp, (uint32_t*)(buff + 4));
    UADDO1(buff[0], tmp[0]);
    UADDC1(buff[1], tmp[1]);
    UADDC1(buff[2], tmp[2]);
    UADDC1(buff[3], tmp[3]);
    UADD1(tmp[4], 0ULL);

    uint32_t* t32 = (uint32_t*)tmp;
    uint32_t* a32 = (uint32_t*)tmp2;
    rc_mul_wide_32(acc, t32[8], RC_P_INV32);
    a32[0] = (uint32_t)acc;
    uint32_t hi32;
    rc_mad_lo_32(hi32, t32[9], RC_P_INV32, (uint32_t)(acc >> 32));
    rc_add_cc_32(a32[1], hi32, t32[8]);
    rc_addc_32(a32[2], t32[9], 0u);
    a32[3] = 0u;

    UADDO(res[0], buff[0], tmp2[0]);
    UADDC(res[1], buff[1], tmp2[1]);
    UADDC(res[2], buff[2], 0ULL);
    UADD(res[3], buff[3], 0ULL);
}

__device__ __forceinline__ void _ModMult(uint64_t *r, const uint64_t *a, const uint64_t *b)
{
    uint64_t r512[8];
    uint64_t t[NBBLOCK];
    r512[5] = 0; r512[6] = 0; r512[7] = 0;
    UMult(r512, a, b[0]);
    UMult(t, a, b[1]);
    UADDO1(r512[1], t[0]); UADDC1(r512[2], t[1]); UADDC1(r512[3], t[2]); UADDC1(r512[4], t[3]); UADD1(r512[5], t[4]);
    UMult(t, a, b[2]);
    UADDO1(r512[2], t[0]); UADDC1(r512[3], t[1]); UADDC1(r512[4], t[2]); UADDC1(r512[5], t[3]); UADD1(r512[6], t[4]);
    UMult(t, a, b[3]);
    UADDO1(r512[3], t[0]); UADDC1(r512[4], t[1]); UADDC1(r512[5], t[2]); UADDC1(r512[6], t[3]); UADD1(r512[7], t[4]);
    rc_reduce_512(r, r512);
}

__device__ __forceinline__ void _ModMult(uint64_t *r, const uint64_t *a)
{
    _ModMult(r, a, r);
}

__device__ __forceinline__ void _ModSqr(uint64_t *rp, const uint64_t *up)
{
    uint64_t r512[8];
    uint64_t u10, u11, r0, r1, r3, r4, t1, t2;

    UMULLO(r512[0], up[0], up[0]); UMULHI(r1, up[0], up[0]);

    UMULLO(r3, up[0], up[1]); UMULHI(r4, up[0], up[1]);
    UADDO1(r3, r3); UADDC1(r4, r4); UADD(t1, 0x0ULL, 0x0ULL);
    UADDO1(r3, r1); UADDC1(r4, 0x0ULL); UADD1(t1, 0x0ULL);
    r512[1] = r3;

    UMULLO(r0, up[0], up[2]); UMULHI(r1, up[0], up[2]);
    UADDO1(r0, r0); UADDC1(r1, r1); UADD(t2, 0x0ULL, 0x0ULL);
    UMULLO(u10, up[1], up[1]); UMULHI(u11, up[1], up[1]);
    UADDO1(r0, u10); UADDC1(r1, u11); UADD1(t2, 0x0ULL);
    UADDO1(r0, r4); UADDC1(r1, t1); UADD1(t2, 0x0ULL);
    r512[2] = r0;

    UMULLO(r3, up[0], up[3]); UMULHI(r4, up[0], up[3]);
    UMULLO(u10, up[1], up[2]); UMULHI(u11, up[1], up[2]);
    UADDO1(r3, u10); UADDC1(r4, u11); UADD(t1, 0x0ULL, 0x0ULL);
    t1 += t1;
    UADDO1(r3, r3); UADDC1(r4, r4); UADD1(t1, 0x0ULL);
    UADDO1(r3, r1); UADDC1(r4, t2); UADD1(t1, 0x0ULL);
    r512[3] = r3;

    UMULLO(r0, up[1], up[3]); UMULHI(r1, up[1], up[3]);
    UADDO1(r0, r0); UADDC1(r1, r1); UADD(t2, 0x0ULL, 0x0ULL);
    UMULLO(u10, up[2], up[2]); UMULHI(u11, up[2], up[2]);
    UADDO1(r0, u10); UADDC1(r1, u11); UADD1(t2, 0x0ULL);
    UADDO1(r0, r4); UADDC1(r1, t1); UADD1(t2, 0x0ULL);
    r512[4] = r0;

    UMULLO(r3, up[2], up[3]); UMULHI(r4, up[2], up[3]);
    UADDO1(r3, r3); UADDC1(r4, r4); UADD(t1, 0x0ULL, 0x0ULL);
    UADDO1(r3, r1); UADDC1(r4, t2); UADD1(t1, 0x0ULL);
    r512[5] = r3;

    UMULLO(r0, up[3], up[3]); UMULHI(r1, up[3], up[3]);
    UADDO1(r0, r4); UADD1(r1, t1);
    r512[6] = r0; r512[7] = r1;

    rc_reduce_512(rp, r512);
}

// ---------------------------------------------------------------------------------------
// Compute all ModInv of the group
// ---------------------------------------------------------------------------------------

__device__ __noinline__ void _ModInvGrouped(uint64_t r[GRP_SIZE / 2 + 1][4])
{

    uint64_t subp[GRP_SIZE / 2 + 1][4];
    uint64_t newValue[4];
    uint64_t inverse[5];

    Load256(subp[0], r[0]);
    for (uint32_t i = 1; i < (GRP_SIZE / 2 + 1); i++) {
        _ModMult(subp[i], subp[i - 1], r[i]);
    }

    // We need 320bit signed int for ModInv
    Load256(inverse, subp[(GRP_SIZE / 2 + 1) - 1]);
    inverse[4] = 0;
    _ModInv(inverse);

    for (uint32_t i = (GRP_SIZE / 2 + 1) - 1; i > 0; i--) {
        _ModMult(newValue, subp[i - 1], inverse);
        _ModMult(inverse, r[i]);
        Load256(r[i], newValue);
    }

    Load256(r[0], inverse);

}
