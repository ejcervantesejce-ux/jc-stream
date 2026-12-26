#pragma once

/*
 * The sound processing of JC Stream: filters, gate, de-esser and compressor.
 * It only depends on the C library, so it can be measured on its own (see
 * test/audio). Nothing here allocates memory or locks.
 */

#include <math.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

#define JC_MAX_CHANNELS 8
#define JC_EQ_BANDS 6
#define JC_PI 3.14159265358979323846
/** Samples in which a change of the settings is spread, so that it does not click. */
#define JC_SMOOTH_SAMPLES 512

static inline double jc_db_to_mul(double db)
{
	return pow(10.0, db / 20.0);
}

static inline double jc_mul_to_db(double mul)
{
	return mul > 1e-9 ? 20.0 * log10(mul) : -180.0;
}

static inline double jc_clamp(double value, double low, double high)
{
	return value < low ? low : (value > high ? high : value);
}

/** How much of the previous value stays after one sample. */
static inline double jc_decay(double sample_rate, double ms)
{
	return ms > 0.0 ? exp(-1000.0 / (sample_rate * ms)) : 0.0;
}

/* ------------------------------------------------------------------------- */
/* Second order filters */

struct jc_coefs {
	double b0, b1, b2, a1, a2;
};

struct jc_biquad {
	struct jc_coefs now;
	struct jc_coefs step;
	struct jc_coefs target;
	int left;
	bool ready;
	double z1[JC_MAX_CHANNELS];
	double z2[JC_MAX_CHANNELS];
};

enum jc_shape {
	JC_LOW_SHELF,
	JC_PEAK,
	JC_HIGH_SHELF,
	JC_HIGH_PASS,
	JC_BAND_PASS,
};

/** The formulas of the "Audio EQ Cookbook" of Robert Bristow-Johnson. */
static inline struct jc_coefs jc_design(enum jc_shape shape, double sample_rate, double freq, double gain_db, double q)
{
	const double w = 2.0 * JC_PI * jc_clamp(freq, 10.0, sample_rate * 0.49) / sample_rate;
	const double c = cos(w);
	const double alpha = sin(w) / (2.0 * jc_clamp(q, 0.1, 20.0));
	const double a = pow(10.0, gain_db / 40.0);
	const double s = 2.0 * sqrt(a) * alpha;
	double b0 = 1.0, b1 = 0.0, b2 = 0.0, a0 = 1.0, a1 = 0.0, a2 = 0.0;

	switch (shape) {
	case JC_PEAK:
		b0 = 1.0 + alpha * a;
		b1 = -2.0 * c;
		b2 = 1.0 - alpha * a;
		a0 = 1.0 + alpha / a;
		a1 = -2.0 * c;
		a2 = 1.0 - alpha / a;
		break;
	case JC_LOW_SHELF:
		b0 = a * ((a + 1.0) - (a - 1.0) * c + s);
		b1 = 2.0 * a * ((a - 1.0) - (a + 1.0) * c);
		b2 = a * ((a + 1.0) - (a - 1.0) * c - s);
		a0 = (a + 1.0) + (a - 1.0) * c + s;
		a1 = -2.0 * ((a - 1.0) + (a + 1.0) * c);
		a2 = (a + 1.0) + (a - 1.0) * c - s;
		break;
	case JC_HIGH_SHELF:
		b0 = a * ((a + 1.0) + (a - 1.0) * c + s);
		b1 = -2.0 * a * ((a - 1.0) + (a + 1.0) * c);
		b2 = a * ((a + 1.0) + (a - 1.0) * c - s);
		a0 = (a + 1.0) - (a - 1.0) * c + s;
		a1 = 2.0 * ((a - 1.0) - (a + 1.0) * c);
		a2 = (a + 1.0) - (a - 1.0) * c - s;
		break;
	case JC_HIGH_PASS:
		b0 = (1.0 + c) / 2.0;
		b1 = -(1.0 + c);
		b2 = (1.0 + c) / 2.0;
		a0 = 1.0 + alpha;
		a1 = -2.0 * c;
		a2 = 1.0 - alpha;
		break;
	case JC_BAND_PASS:
		b0 = alpha;
		b1 = 0.0;
		b2 = -alpha;
		a0 = 1.0 + alpha;
		a1 = -2.0 * c;
		a2 = 1.0 - alpha;
		break;
	}

	struct jc_coefs coefs = {b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0};
	return coefs;
}

static inline struct jc_coefs jc_flat(void)
{
	struct jc_coefs coefs = {1.0, 0.0, 0.0, 0.0, 0.0};
	return coefs;
}

/** Gain in dB of a filter at a frequency, to draw it and to check it. */
static inline double jc_response_db(const struct jc_coefs *k, double sample_rate, double freq)
{
	const double w = 2.0 * JC_PI * freq / sample_rate;
	const double c1 = cos(w), s1 = sin(w), c2 = cos(2.0 * w), s2 = sin(2.0 * w);
	const double nr = k->b0 + k->b1 * c1 + k->b2 * c2, ni = k->b1 * s1 + k->b2 * s2;
	const double dr = 1.0 + k->a1 * c1 + k->a2 * c2, di = k->a1 * s1 + k->a2 * s2;
	return 10.0 * log10((nr * nr + ni * ni + 1e-30) / (dr * dr + di * di + 1e-30));
}

static inline void jc_biquad_set(struct jc_biquad *f, struct jc_coefs target)
{
	f->target = target;
	if (!f->ready) {
		f->now = target;
		f->ready = true;
		f->left = 0;
		return;
	}
	/* The stable filters form a convex region, so the ones in between are stable too. */
	f->step.b0 = (target.b0 - f->now.b0) / JC_SMOOTH_SAMPLES;
	f->step.b1 = (target.b1 - f->now.b1) / JC_SMOOTH_SAMPLES;
	f->step.b2 = (target.b2 - f->now.b2) / JC_SMOOTH_SAMPLES;
	f->step.a1 = (target.a1 - f->now.a1) / JC_SMOOTH_SAMPLES;
	f->step.a2 = (target.a2 - f->now.a2) / JC_SMOOTH_SAMPLES;
	f->left = JC_SMOOTH_SAMPLES;
}

/** Once per sample, before the channels. */
static inline void jc_biquad_advance(struct jc_biquad *f)
{
	if (f->left == 0) {
		return;
	}
	if (--f->left == 0) {
		f->now = f->target;
		return;
	}
	f->now.b0 += f->step.b0;
	f->now.b1 += f->step.b1;
	f->now.b2 += f->step.b2;
	f->now.a1 += f->step.a1;
	f->now.a2 += f->step.a2;
}

static inline double jc_biquad_run(struct jc_biquad *f, size_t channel, double x)
{
	const double y = f->now.b0 * x + f->z1[channel];
	f->z1[channel] = f->now.b1 * x - f->now.a1 * y + f->z2[channel];
	f->z2[channel] = f->now.b2 * x - f->now.a2 * y;
	return y;
}

/* ------------------------------------------------------------------------- */
/* Channel strip */

struct jc_band {
	double freq;
	double gain;
	double q;
};

/** The first band is a low shelf, the last one a high shelf and the others are peaks. */
static inline enum jc_shape jc_band_shape(int band)
{
	return band == 0 ? JC_LOW_SHELF : (band == JC_EQ_BANDS - 1 ? JC_HIGH_SHELF : JC_PEAK);
}

struct jc_strip_settings {
	bool low_cut;
	double low_cut_freq;

	bool gate;
	double gate_threshold;
	/** How much it turns down what is below the threshold, in dB. */
	double gate_range;

	bool eq;
	struct jc_band bands[JC_EQ_BANDS];

	bool deesser;
	double deesser_freq;
	double deesser_threshold;

	bool compressor;
	double threshold;
	double ratio;
	double knee;
	double attack;
	double release;

	double output_gain;
};

struct jc_strip_levels {
	/** Peaks since the last time they were read, in dB. */
	double input;
	double output;
	/** Gain that each part takes away, in dB: zero or less. */
	double gate;
	double deesser;
	double compressor;
};

struct jc_strip {
	double sample_rate;
	size_t channels;
	struct jc_strip_settings s;

	struct jc_biquad low_cut[2];
	struct jc_biquad bands[JC_EQ_BANDS];
	struct jc_biquad sibilance;

	double gate_envelope;
	double gate_gain;
	int gate_hold;

	double deesser_envelope;
	double deesser_gain;

	double level;
	double reduction;

	double makeup;
	double makeup_target;

	double decay_1ms, decay_5ms, decay_10ms, decay_60ms, decay_120ms, decay_200ms;
	double attack, release;
};

/** What the compressor takes away from a steady level, in dB, with a soft knee. */
static inline double jc_compressor_curve(double level, double threshold, double ratio, double knee)
{
	const double over = level - threshold;
	const double slope = 1.0 / jc_clamp(ratio, 1.0, 100.0) - 1.0;
	if (2.0 * over <= -knee) {
		return 0.0;
	}
	if (2.0 * over < knee) {
		const double x = over + knee / 2.0;
		return slope * x * x / (2.0 * knee);
	}
	return slope * over;
}

/** Gives back the loudness that the compressor takes away from a normal voice, which is around -14 dB. */
static inline double jc_auto_makeup(const struct jc_strip_settings *s)
{
	return s->compressor ? -jc_compressor_curve(-14.0, s->threshold, s->ratio, s->knee) : 0.0;
}

static inline void jc_strip_update(struct jc_strip *strip, const struct jc_strip_settings *settings)
{
	const double rate = strip->sample_rate;
	strip->s = *settings;
	const struct jc_strip_settings *s = &strip->s;

	/* The two halves of a fourth order Butterworth filter: 24 dB per octave. */
	const double low_cut_q[2] = {0.54119610, 1.30656296};
	for (int i = 0; i < 2; i++) {
		jc_biquad_set(&strip->low_cut[i],
			      s->low_cut ? jc_design(JC_HIGH_PASS, rate, s->low_cut_freq, 0.0, low_cut_q[i])
					 : jc_flat());
	}
	for (int i = 0; i < JC_EQ_BANDS; i++) {
		const struct jc_band *band = &s->bands[i];
		jc_biquad_set(&strip->bands[i],
			      s->eq ? jc_design(jc_band_shape(i), rate, band->freq, band->gain, band->q) : jc_flat());
	}
	jc_biquad_set(&strip->sibilance, jc_design(JC_BAND_PASS, rate, s->deesser_freq, 0.0, 1.0));

	strip->attack = jc_decay(rate, s->attack);
	strip->release = jc_decay(rate, s->release);
	strip->makeup_target = jc_db_to_mul(jc_auto_makeup(s) + s->output_gain);
}

static inline void jc_strip_init(struct jc_strip *strip, double sample_rate, size_t channels,
				 const struct jc_strip_settings *settings)
{
	memset(strip, 0, sizeof(*strip));
	strip->sample_rate = sample_rate;
	strip->channels = channels < JC_MAX_CHANNELS ? channels : JC_MAX_CHANNELS;
	strip->decay_1ms = jc_decay(sample_rate, 1.0);
	strip->decay_5ms = jc_decay(sample_rate, 5.0);
	strip->decay_10ms = jc_decay(sample_rate, 10.0);
	strip->decay_60ms = jc_decay(sample_rate, 60.0);
	strip->decay_120ms = jc_decay(sample_rate, 120.0);
	strip->decay_200ms = jc_decay(sample_rate, 200.0);
	strip->gate_gain = 1.0;
	strip->deesser_gain = 1.0;
	jc_strip_update(strip, settings);
	strip->makeup = strip->makeup_target;
}

/** Moves a value towards a target, with a different speed for each direction. */
static inline double jc_follow(double value, double target, double down, double up)
{
	const double decay = target < value ? down : up;
	return target + decay * (value - target);
}

/**
 * Processes the audio in place. The channels share the gain, so that the sound
 * does not move from one side to the other. Channels can be null.
 */
static inline void jc_strip_process(struct jc_strip *strip, float **audio, size_t frames,
				    struct jc_strip_levels *levels)
{
	const struct jc_strip_settings *s = &strip->s;
	const double gate_floor = jc_db_to_mul(-s->gate_range);
	const double gate_open = jc_db_to_mul(s->gate_threshold);
	/* Closing a little lower keeps it from chattering. */
	const double gate_close = gate_open * 0.7;
	const int gate_hold = (int)(strip->sample_rate * 0.15);
	const double makeup_decay = strip->decay_10ms;

	double input_peak = 0.0, output_peak = 0.0;
	double gate_min = 1.0, deesser_min = 1.0, reduction_min = 0.0;

	for (size_t i = 0; i < frames; i++) {
		double x[JC_MAX_CHANNELS] = {0};
		double peak = 0.0;

		jc_biquad_advance(&strip->low_cut[0]);
		jc_biquad_advance(&strip->low_cut[1]);
		for (int b = 0; b < JC_EQ_BANDS; b++) {
			jc_biquad_advance(&strip->bands[b]);
		}
		jc_biquad_advance(&strip->sibilance);

		for (size_t c = 0; c < strip->channels; c++) {
			if (!audio[c]) {
				continue;
			}
			double v = audio[c][i];
			/* One broken sample would stay in the filters forever. */
			if (!(fabs(v) < 1e6)) {
				v = 0.0;
			}
			if (fabs(v) > input_peak) {
				input_peak = fabs(v);
			}
			v = jc_biquad_run(&strip->low_cut[0], c, v + 1e-20);
			v = jc_biquad_run(&strip->low_cut[1], c, v);
			x[c] = v;
			if (fabs(v) > peak) {
				peak = fabs(v);
			}
		}

		/* Gate: after the low cut, so that a rumble does not open it. */
		double gain = 1.0;
		strip->gate_envelope = jc_follow(strip->gate_envelope, peak, strip->decay_10ms, 0.0);
		if (strip->gate_envelope >= gate_open) {
			strip->gate_hold = gate_hold;
		} else if (strip->gate_hold > 0 && strip->gate_envelope < gate_close) {
			strip->gate_hold--;
		}
		const double gate_target = !s->gate || strip->gate_hold > 0 ? 1.0 : gate_floor;
		strip->gate_gain = jc_follow(strip->gate_gain, gate_target, strip->decay_120ms, strip->decay_1ms);
		gain *= strip->gate_gain;

		/* Equalizer, and how much there is of the "s" sounds. */
		double band[JC_MAX_CHANNELS] = {0};
		double band_peak = 0.0;
		peak = 0.0;
		for (size_t c = 0; c < strip->channels; c++) {
			if (!audio[c]) {
				continue;
			}
			double v = x[c] * gain;
			for (int b = 0; b < JC_EQ_BANDS; b++) {
				v = jc_biquad_run(&strip->bands[b], c, v);
			}
			x[c] = v;
			band[c] = jc_biquad_run(&strip->sibilance, c, v);
			if (fabs(band[c]) > band_peak) {
				band_peak = fabs(band[c]);
			}
		}

		/* De-esser: only turns down the band around its frequency, up to 12 dB. */
		strip->deesser_envelope = jc_follow(strip->deesser_envelope, band_peak, strip->decay_10ms, 0.0);
		double deesser_target = 1.0;
		if (s->deesser) {
			const double over = jc_mul_to_db(strip->deesser_envelope) - s->deesser_threshold;
			deesser_target = jc_db_to_mul(-jc_clamp(over * 0.75, 0.0, 12.0));
		}
		strip->deesser_gain =
			jc_follow(strip->deesser_gain, deesser_target, strip->decay_1ms, strip->decay_60ms);
		for (size_t c = 0; c < strip->channels; c++) {
			x[c] -= (1.0 - strip->deesser_gain) * band[c];
			if (fabs(x[c]) > peak) {
				peak = fabs(x[c]);
			}
		}

		/* Compressor: the peaks hold for a moment, so it follows the voice and not each wave. */
		strip->level = jc_follow(strip->level, peak, strip->decay_60ms, 0.0);
		const double wanted =
			s->compressor ? jc_compressor_curve(jc_mul_to_db(strip->level), s->threshold, s->ratio, s->knee)
				      : 0.0;
		strip->reduction = jc_follow(strip->reduction, wanted, strip->attack, strip->release);

		strip->makeup = jc_follow(strip->makeup, strip->makeup_target, makeup_decay, makeup_decay);
		const double final_gain = jc_db_to_mul(strip->reduction) * strip->makeup;

		for (size_t c = 0; c < strip->channels; c++) {
			if (!audio[c]) {
				continue;
			}
			const double v = x[c] * final_gain;
			audio[c][i] = (float)v;
			if (fabs(v) > output_peak) {
				output_peak = fabs(v);
			}
		}

		if (strip->gate_gain < gate_min) {
			gate_min = strip->gate_gain;
		}
		if (strip->deesser_gain < deesser_min) {
			deesser_min = strip->deesser_gain;
		}
		if (strip->reduction < reduction_min) {
			reduction_min = strip->reduction;
		}
	}

	levels->input = jc_mul_to_db(input_peak);
	levels->output = jc_mul_to_db(output_peak);
	levels->gate = jc_mul_to_db(gate_min);
	levels->deesser = jc_mul_to_db(deesser_min);
	levels->compressor = reduction_min;
}

#ifdef __cplusplus
}
#endif
