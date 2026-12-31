// Rechnen mit großen Zahlen für das TPM, siehe math.c
#ifndef BN_MATH_LIB_DEFINED
#define BN_MATH_LIB_DEFINED
#define MATH_LIB_BEAR
typedef const TPMBN_ECC_CURVE_CONSTANTS* bigCurveData;
TPM_INLINE const TPMBN_ECC_CURVE_CONSTANTS* AccessCurveConstants(const bigCurveData* E) { return *E; }
#define MathLibSimulationEnd()
#endif
