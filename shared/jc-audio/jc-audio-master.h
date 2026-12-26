#pragma once

/*
 * The sound processing of the final mix: a limiter that looks ahead, so that
 * nothing clips on any platform, and a loudness meter (ITU-R BS.1770).
 */

#include "jc-audio-dsp.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------------- */
/* Limiter */

#define JC_PHASES 4
#define JC_TAPS 48
#define JC_LOOKAHEAD_MS 5.0
#define JC_MAX_LOOKAHEAD 1024
#define JC_DELAY_SIZE 2048

struct jc_limiter {
	size_t channels;
	size_t lookahead;
	double release;
	/** Highest level of the output, as a multiplier. */
	double ceiling;
	bool enabled;

	double taps[JC_PHASES][JC_TAPS];
	float history[JC_MAX_CHANNELS][JC_DELAY_SIZE];
	size_t position;

	double last_peak;

	/** The candidates to be the minimum of the window, from lowest to highest. */
	double lowest[JC_MAX_LOOKAHEAD];
	size_t lowest_at[JC_MAX_LOOKAHEAD];
	size_t head, count;

	double held;
	double smooth[JC_MAX_LOOKAHEAD];
	size_t smooth_position;
	double smooth_sum;
};

static inline void jc_limiter_init(struct jc_limiter *l, double sample_rate, size_t channels, double ceiling_db)
{
	memset(l, 0, sizeof(*l));
	l->channels = channels < JC_MAX_CHANNELS ? channels : JC_MAX_CHANNELS;
	l->lookahead = (size_t)jc_clamp(sample_rate * JC_LOOKAHEAD_MS / 1000.0, 16.0, JC_MAX_LOOKAHEAD);
	l->release = jc_decay(sample_rate, 80.0);
	l->ceiling = jc_db_to_mul(ceiling_db);
	l->enabled = true;
	l->held = 1.0;
	for (size_t i = 0; i < l->lookahead; i++) {
		l->smooth[i] = 1.0;
	}
	l->smooth_sum = (double)l->lookahead;

	/* Windowed sinc, to find the peaks between two samples. */
	for (int p = 0; p < JC_PHASES; p++) {
		double sum = 0.0;
		for (int t = 0; t < JC_TAPS; t++) {
			const double x = t - (JC_TAPS / 2 - 1) - (double)p / JC_PHASES;
			const double u = x / (JC_TAPS / 2);
			const double window = fabs(u) < 1.0 ? 0.42 + 0.5 * cos(JC_PI * u) + 0.08 * cos(2.0 * JC_PI * u)
							    : 0.0;
			const double sinc = fabs(x) < 1e-9 ? 1.0 : sin(JC_PI * x) / (JC_PI * x);
			l->taps[p][t] = sinc * window;
			sum += l->taps[p][t];
		}
		for (int t = 0; t < JC_TAPS; t++) {
			l->taps[p][t] /= sum;
		}
	}
}

/** Samples that the sound waits. It is the same when the limiter is off, so that turning it on does not click. */
static inline size_t jc_limiter_latency(const struct jc_limiter *l)
{
	return JC_TAPS / 2 + l->lookahead - 1;
}

/** Returns the lowest gain it applied, in dB. */
static inline double jc_limiter_process(struct jc_limiter *l, float **audio, size_t frames)
{
	const size_t mask = JC_DELAY_SIZE - 1;
	const size_t latency = jc_limiter_latency(l);
	double lowest_gain = 1.0;

	for (size_t i = 0; i < frames; i++) {
		const size_t now = l->position++;

		double peak = 0.0;
		for (size_t c = 0; c < l->channels; c++) {
			if (!audio[c]) {
				continue;
			}
			const float x = fabsf(audio[c][i]) < 1e6f ? audio[c][i] : 0.0f;
			float *history = l->history[c];
			history[now & mask] = x;
			for (int p = 0; p < JC_PHASES; p++) {
				double sum = 0.0;
				for (int t = 0; t < JC_TAPS; t++) {
					sum += l->taps[p][t] * history[(now - (JC_TAPS - 1) + t) & mask];
				}
				if (fabs(sum) > peak) {
					peak = fabs(sum);
				}
			}
		}

		/* A peak between two samples limits both of them. */
		const double both = peak > l->last_peak ? peak : l->last_peak;
		l->last_peak = peak;
		const double needed = l->enabled && both > l->ceiling ? l->ceiling / both : 1.0;

		/* Minimum of the window. */
		if (l->count && now - l->lowest_at[l->head] >= l->lookahead) {
			l->head = (l->head + 1) % JC_MAX_LOOKAHEAD;
			l->count--;
		}
		while (l->count && l->lowest[(l->head + l->count - 1) % JC_MAX_LOOKAHEAD] >= needed) {
			l->count--;
		}
		const size_t tail = (l->head + l->count) % JC_MAX_LOOKAHEAD;
		l->lowest[tail] = needed;
		l->lowest_at[tail] = now;
		l->count++;
		const double minimum = l->lowest[l->head];

		/* It goes down before the peak arrives, in a ramp, and comes back slowly. */
		l->held = minimum < l->held ? minimum : minimum + l->release * (l->held - minimum);
		l->smooth_sum += l->held - l->smooth[l->smooth_position];
		l->smooth[l->smooth_position] = l->held;
		if (++l->smooth_position == l->lookahead) {
			l->smooth_position = 0;
			/* So that the rounding errors do not add up for hours. */
			l->smooth_sum = 0.0;
			for (size_t k = 0; k < l->lookahead; k++) {
				l->smooth_sum += l->smooth[k];
			}
		}
		double gain = l->smooth_sum / (double)l->lookahead;
		if (gain > 1.0) {
			gain = 1.0;
		}
		if (gain < lowest_gain) {
			lowest_gain = gain;
		}

		for (size_t c = 0; c < l->channels; c++) {
			if (audio[c]) {
				audio[c][i] = (float)(l->history[c][(now - latency) & mask] * gain);
			}
		}
	}
	return jc_mul_to_db(lowest_gain);
}

/* ------------------------------------------------------------------------- */
/* Loudness */

#define JC_SHORT_BLOCKS 30
#define JC_HISTOGRAM 1000
#define JC_SILENCE -70.0

struct jc_loudness {
	size_t channels;
	size_t block_size;
	double weights[JC_MAX_CHANNELS];
	struct jc_biquad shelf;
	struct jc_biquad high_pass;

	/** Energy of the last blocks of 100 ms. */
	double blocks[JC_SHORT_BLOCKS];
	size_t blocks_done;
	double sum;
	size_t samples;

	/** Blocks of 400 ms for each tenth of dB, from -70 LUFS up, and the energy they add up. */
	unsigned long long histogram[JC_HISTOGRAM];
	double histogram_energy[JC_HISTOGRAM];
};

static inline void jc_loudness_reset(struct jc_loudness *m)
{
	memset(m->histogram, 0, sizeof(m->histogram));
	memset(m->histogram_energy, 0, sizeof(m->histogram_energy));
}

static inline void jc_loudness_init(struct jc_loudness *m, double sample_rate, size_t channels)
{
	memset(m, 0, sizeof(*m));
	m->channels = channels < JC_MAX_CHANNELS ? channels : JC_MAX_CHANNELS;
	m->block_size = (size_t)(sample_rate / 10.0);
	for (size_t c = 0; c < m->channels; c++) {
		/* The subwoofer does not count and the surround channels count more. */
		m->weights[c] = c < 3 || m->channels < 5 ? 1.0 : (c == 3 && m->channels != 5 ? 0.0 : 1.41);
	}

	/* The two filters of the standard, for any sample rate. */
	double k = tan(JC_PI * 1681.974450955533 / sample_rate);
	double q = 0.7071752369554196;
	const double vh = pow(10.0, 3.999843853973347 / 20.0);
	const double vb = pow(vh, 0.4996667741545416);
	double a0 = 1.0 + k / q + k * k;
	struct jc_coefs shelf = {(vh + vb * k / q + k * k) / a0, 2.0 * (k * k - vh) / a0,
				 (vh - vb * k / q + k * k) / a0, 2.0 * (k * k - 1.0) / a0, (1.0 - k / q + k * k) / a0};
	jc_biquad_set(&m->shelf, shelf);

	k = tan(JC_PI * 38.13547087602444 / sample_rate);
	q = 0.5003270373238773;
	a0 = 1.0 + k / q + k * k;
	struct jc_coefs high_pass = {1.0, -2.0, 1.0, 2.0 * (k * k - 1.0) / a0, (1.0 - k / q + k * k) / a0};
	jc_biquad_set(&m->high_pass, high_pass);
}

static inline double jc_energy_to_lufs(double energy)
{
	const double lufs = energy > 1e-12 ? -0.691 + 10.0 * log10(energy) : JC_SILENCE;
	return lufs > JC_SILENCE ? lufs : JC_SILENCE;
}

static inline double jc_loudness_last(const struct jc_loudness *m, size_t blocks)
{
	const size_t available = m->blocks_done < blocks ? m->blocks_done : blocks;
	double sum = 0.0;
	for (size_t i = 0; i < available; i++) {
		sum += m->blocks[(m->blocks_done - 1 - i) % JC_SHORT_BLOCKS];
	}
	return available ? sum / (double)available : 0.0;
}

static inline void jc_loudness_process(struct jc_loudness *m, float *const *audio, size_t frames)
{
	for (size_t i = 0; i < frames; i++) {
		for (size_t c = 0; c < m->channels; c++) {
			if (!audio[c]) {
				continue;
			}
			double v = jc_biquad_run(&m->shelf, c, audio[c][i] + 1e-20);
			v = jc_biquad_run(&m->high_pass, c, v);
			m->sum += m->weights[c] * v * v;
		}
		if (++m->samples < m->block_size) {
			continue;
		}

		m->blocks[m->blocks_done % JC_SHORT_BLOCKS] = m->sum / (double)m->block_size;
		m->blocks_done++;
		m->sum = 0.0;
		m->samples = 0;

		if (m->blocks_done >= 4) {
			const double energy = jc_loudness_last(m, 4);
			const double lufs = jc_energy_to_lufs(energy);
			if (lufs > JC_SILENCE) {
				const int bin = (int)jc_clamp((lufs - JC_SILENCE) * 10.0, 0.0, JC_HISTOGRAM - 1.0);
				m->histogram[bin]++;
				m->histogram_energy[bin] += energy;
			}
		}
	}
}

/** Last 400 ms. */
static inline double jc_loudness_momentary(const struct jc_loudness *m)
{
	return jc_energy_to_lufs(jc_loudness_last(m, 4));
}

/** Last 3 seconds. */
static inline double jc_loudness_short(const struct jc_loudness *m)
{
	return jc_energy_to_lufs(jc_loudness_last(m, JC_SHORT_BLOCKS));
}

/** Since the last reset. The silences do not count, as the standard says. */
static inline double jc_loudness_integrated(const struct jc_loudness *m)
{
	double threshold = JC_SILENCE;
	double energy = 0.0;
	for (int pass = 0; pass < 2; pass++) {
		unsigned long long count = 0;
		energy = 0.0;
		for (int i = (int)jc_clamp((threshold - JC_SILENCE) * 10.0, 0.0, JC_HISTOGRAM - 1.0); i < JC_HISTOGRAM;
		     i++) {
			count += m->histogram[i];
			energy += m->histogram_energy[i];
		}
		if (!count) {
			return JC_SILENCE;
		}
		energy /= (double)count;
		threshold = jc_energy_to_lufs(energy) - 10.0;
	}
	return jc_energy_to_lufs(energy);
}

#ifdef __cplusplus
}
#endif
