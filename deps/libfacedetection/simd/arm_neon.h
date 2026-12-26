#pragma once

/* libfacedetection only has code for NEON, AVX2 and AVX-512. On x86, SIMDe
 * turns the NEON code into SSE, which every 64-bit processor supports. */
#define SIMDE_ENABLE_NATIVE_ALIASES
#include <simde/arm/neon.h>
