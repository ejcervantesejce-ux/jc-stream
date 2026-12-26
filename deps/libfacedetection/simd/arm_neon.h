#pragma once

/* libfacedetection only has code for NEON, AVX2 and AVX-512. On x86, this
 * turns what it uses of NEON into SSE, which every 64-bit processor supports. */
#include <emmintrin.h>

typedef __m128 float32x4_t;

static inline float32x4_t vdupq_n_f32(float value)
{
	return _mm_set1_ps(value);
}

static inline float32x4_t vld1q_f32(const float *from)
{
	return _mm_loadu_ps(from);
}

static inline void vst1q_f32(float *to, float32x4_t value)
{
	_mm_storeu_ps(to, value);
}

static inline float32x4_t vaddq_f32(float32x4_t a, float32x4_t b)
{
	return _mm_add_ps(a, b);
}

static inline float32x4_t vmulq_f32(float32x4_t a, float32x4_t b)
{
	return _mm_mul_ps(a, b);
}

static inline float32x4_t vmaxq_f32(float32x4_t a, float32x4_t b)
{
	return _mm_max_ps(a, b);
}

static inline float vgetq_lane_f32(float32x4_t value, int lane)
{
	float lanes[4];
	_mm_storeu_ps(lanes, value);
	return lanes[lane];
}
