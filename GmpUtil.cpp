#include "GmpUtil.h"

// Pure C++ 256-bit percentage computation (eliminates external libgmp/gmp.dll on Windows & Linux)
double CalcPercantage(Int val, Int start, Int range)
{
	(void)start;
	double r = range.ToDouble();
	if (r <= 0.0) return 0.0;
	return (val.ToDouble() * 100.0) / r;
}
