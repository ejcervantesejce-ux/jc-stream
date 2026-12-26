/*
 * Mide el sonido de JC Stream (shared/jc-audio) y lo compara con los filtros de
 * OBS, copiados aquí con sus mismas fórmulas. Sale con error si algo no cumple.
 *
 *   cc -O2 -Ishared/jc-audio test/audio/medir.c -lm -o medir && ./medir
 */
#include "jc-audio-master.h"

#include <stdio.h>
#include <stdlib.h>

#define RATE 48000
#define BLOCK 480

static int failures = 0;

static void check(const char *what, double value, double low, double high, const char *unit)
{
	const bool ok = value >= low && value <= high;
	printf("%s %-58s %8.2f %s\n", ok ? "  bien" : "  MAL ", what, value, unit);
	failures += !ok;
}

static float *sine(double freq, double db, size_t n, double phase)
{
	float *x = malloc(n * sizeof(float));
	for (size_t i = 0; i < n; i++) {
		x[i] = (float)(jc_db_to_mul(db) * sin(2 * JC_PI * freq * i / RATE + phase));
	}
	return x;
}

/** Amplitud de una frecuencia en el último segundo. */
static double tone(const float *x, size_t n, double freq)
{
	double c = 0, s = 0;
	for (size_t i = n - RATE; i < n; i++) {
		c += x[i] * cos(2 * JC_PI * freq * i / RATE);
		s += x[i] * sin(2 * JC_PI * freq * i / RATE);
	}
	return 2 * sqrt(c * c + s * s) / RATE;
}

static double thd(const float *x, size_t n, double freq)
{
	double sum = 0;
	for (int k = 2; k <= 10; k++) {
		sum += pow(tone(x, n, freq * k), 2);
	}
	return 100 * sqrt(sum) / tone(x, n, freq);
}

/** Pico real: interpola 16 veces, con otro filtro que el del limitador. */
static double true_peak(const float *x, size_t from, size_t n)
{
	static double taps[16][128];
	static bool ready;
	for (int p = 0; !ready && p < 16; p++) {
		for (int t = 0; t < 128; t++) {
			const double d = t - 63 - p / 16.0, w = cos(JC_PI * d / 130);
			taps[p][t] = (fabs(d) < 1e-9 ? 1 : sin(JC_PI * d) / (JC_PI * d)) * w * w;
		}
	}
	ready = true;
	double peak = 0;
	for (size_t i = from; i + 128 < n; i++) {
		for (int p = 0; p < 16; p++) {
			double sum = 0;
			for (int t = 0; t < 128; t++) {
				sum += taps[p][t] * x[i + t];
			}
			peak = fmax(peak, fabs(sum));
		}
	}
	return jc_mul_to_db(peak);
}

static struct jc_strip_levels strip(const struct jc_strip_settings *s, float *x, size_t n)
{
	static struct jc_strip filter;
	struct jc_strip_levels levels = {0};
	jc_strip_init(&filter, RATE, 2, s);
	for (size_t i = 0; i < n; i += BLOCK) {
		float *audio[JC_MAX_CHANNELS] = {x + i};
		jc_strip_process(&filter, audio, n - i < BLOCK ? n - i : BLOCK, &levels);
	}
	return levels;
}

static void limit(float *x, size_t n, double ceiling)
{
	static struct jc_limiter limiter;
	jc_limiter_init(&limiter, RATE, 2, ceiling);
	for (size_t i = 0; i < n; i += BLOCK) {
		float *audio[JC_MAX_CHANNELS] = {x + i};
		jc_limiter_process(&limiter, audio, n - i < BLOCK ? n - i : BLOCK);
	}
}

/** limiter-filter.c y compressor-filter.c de OBS: el limitador es relación infinita y ataque de 0.001 ms. */
static void obs_compress(float *x, size_t n, double threshold, double slope, double attack_ms, double release_ms)
{
	const double attack = jc_decay(RATE, attack_ms), release = jc_decay(RATE, release_ms);
	double envelope = 0;
	for (size_t i = 0; i < n; i++) {
		const double in = fabs(x[i]);
		envelope = in + (envelope < in ? attack : release) * (envelope - in);
		x[i] *= (float)jc_db_to_mul(fmin(0, slope * (threshold - jc_mul_to_db(envelope))));
	}
}

static struct jc_strip_settings nothing(void)
{
	struct jc_strip_settings s;
	memset(&s, 0, sizeof(s));
	s.gate_threshold = -50;
	s.gate_range = 20;
	s.deesser_freq = 6500;
	s.ratio = 1;
	for (int i = 0; i < JC_EQ_BANDS; i++) {
		s.bands[i] = (struct jc_band){1000, 0, 1};
	}
	return s;
}

static void equalizer(void)
{
	puts("Ecualizador: bajar 6 dB en 800 Hz (OBS, con medios a -6: -7.6 en 800 Hz y -5.6 en 500 Hz)");
	struct jc_strip_settings s = nothing();
	s.eq = true;
	s.bands[2] = (struct jc_band){800, -6, 2};
	const double freqs[] = {100, 300, 800, 2500, 10000};
	const double low[] = {-0.2, -0.8, -6.1, -0.8, -0.2}, high[] = {0.1, 0, -5.9, 0, 0.1};
	for (int i = 0; i < 5; i++) {
		const size_t n = 2 * RATE;
		float *x = sine(freqs[i], -20, n, 0);
		strip(&s, x, n);
		char label[64];
		snprintf(label, sizeof(label), "ganancia en %.0f Hz", freqs[i]);
		check(label, jc_mul_to_db(tone(x, n, freqs[i])) + 20, low[i], high[i], "dB");
		free(x);
	}

	s = nothing();
	s.low_cut = true;
	s.low_cut_freq = 90;
	float *x = sine(45, -20, 2 * RATE, 0);
	strip(&s, x, 2 * RATE);
	check("corte de graves en 90 Hz: queda de 45 Hz", jc_mul_to_db(tone(x, 2 * RATE, 45)) + 20, -26, -22, "dB");
	free(x);
}

static void compressor(void)
{
	puts("Compresor: umbral -20, 3:1");
	struct jc_strip_settings s = nothing();
	s.compressor = true;
	s.threshold = -20;
	s.ratio = 3;
	s.knee = 6;
	s.attack = 8;
	s.release = 160;
	const size_t n = 3 * RATE;
	const double makeup = jc_auto_makeup(&s);
	double quiet, loud;
	float *x = sine(1000, -30, n, 0);
	strip(&s, x, n);
	quiet = jc_mul_to_db(tone(x, n, 1000));
	check("un tono de -30 dB solo recibe la compensación", quiet - makeup, -30.1, -29.9, "dB");
	free(x);
	x = sine(1000, -8, n, 0);
	strip(&s, x, n);
	loud = jc_mul_to_db(tone(x, n, 1000));
	check("uno de -8 dB queda en -16", loud - makeup, -16.3, -15.7, "dB");
	free(x);

	x = sine(100, -8, n, 0);
	strip(&s, x, n);
	const double ours = thd(x, n, 100);
	free(x);
	x = sine(100, -8, n, 0);
	obs_compress(x, n, -20, 1 - 1 / 3.0, 6, 60);
	const double theirs = thd(x, n, 100);
	free(x);
	check("distorsión a 100 Hz", ours, 0, 0.5, "%");
	check("  la del compresor de OBS", theirs, ours, 100, "%");
}

static void gate_and_deesser(void)
{
	puts("Puerta y de-esser");
	struct jc_strip_settings s = nothing();
	s.gate = true;
	const size_t n = 3 * RATE;
	float *x = sine(500, -60, n, 0);
	strip(&s, x, n);
	check("un ruido de -60 dB baja 20", jc_mul_to_db(tone(x, n, 500)) + 60, -20.5, -19.5, "dB");
	free(x);
	x = sine(500, -30, n, 0);
	strip(&s, x, n);
	check("una voz de -30 dB no se toca", jc_mul_to_db(tone(x, n, 500)) + 30, -0.1, 0.1, "dB");
	free(x);

	s = nothing();
	s.deesser = true;
	s.deesser_threshold = -30;
	x = sine(6500, -16, n, 0);
	float *voice = sine(400, -16, n, 0);
	for (size_t i = 0; i < n; i++) {
		x[i] += voice[i];
	}
	strip(&s, x, n);
	check("una \"s\" fuerte baja", jc_mul_to_db(tone(x, n, 6500)) + 16, -12.5, -8, "dB");
	check("  y la voz de abajo no", jc_mul_to_db(tone(x, n, 400)) + 16, -0.3, 0.3, "dB");
	free(x);
	free(voice);
}

static void limiter(void)
{
	puts("Limitador, con tope de -1 dB");
	const size_t n = 3 * RATE;
	float *x = sine(12000, 3, n, JC_PI / 4);
	limit(x, n, -1);
	check("pico real, en el peor caso entre muestras", true_peak(x, RATE, n), -3, -0.95, "dB");
	free(x);
	x = sine(12000, 3, n, JC_PI / 4);
	obs_compress(x, n, -1, 1, 0.001, 60);
	check("  el del limitador de OBS se pasa", true_peak(x, RATE, n), -0.9, 6, "dB");
	free(x);

	x = sine(60, 6, n, 0);
	limit(x, n, -1);
	const double ours = thd(x, n, 60);
	free(x);
	x = sine(60, 6, n, 0);
	obs_compress(x, n, -1, 1, 0.001, 60);
	check("distorsión a 60 Hz", ours, 0, 1, "%");
	check("  la del limitador de OBS", thd(x, n, 60), ours, 100, "%");
	free(x);

	/* Golpes de ruido blanco, 10 dB por encima del tope: es más duro que una batería. Ahí el pico
	 * real puede pasar unas décimas de -1 dB, porque para eso está ese margen, pero nunca de 0. */
	x = malloc(n * sizeof(float));
	srand(1);
	for (size_t i = 0; i < n; i++) {
		const double noise = 2.0 * rand() / RAND_MAX - 1, hit = exp(-(double)(i % 12000) / 900);
		x[i] = (float)(noise * (0.05 + 3 * hit));
	}
	limit(x, n, -1);
	check("pico real con golpes de ruido: no satura", true_peak(x, 0, n), -3, -0.1, "dB");
	free(x);

	x = sine(1000, -10, n, 0);
	float *copy = sine(1000, -10, n, 0);
	limit(x, n, -1);
	const size_t delay = JC_TAPS / 2 + RATE * 5 / 1000 - 1;
	double difference = 0;
	for (size_t i = delay; i < n; i++) {
		difference = fmax(difference, fabs(x[i] - copy[i - delay]));
	}
	check("lo que no llega al tope sale igual: diferencia", jc_mul_to_db(difference), -200, -120, "dB");
	check("retraso", 1000.0 * delay / RATE, 0, 6, "ms");
	free(x);
	free(copy);
}

static void loudness(void)
{
	puts("Volumen percibido (casos 1 a 3 de EBU Tech 3341)");
	static struct jc_loudness meter;
	const double levels[3][3] = {{-23, -23, -23}, {-33, -33, -33}, {-36, -23, -36}};
	const double expected[3] = {-23, -33, -23};
	const int seconds[3][3] = {{20, 0, 0}, {20, 0, 0}, {10, 60, 10}};
	for (int test = 0; test < 3; test++) {
		jc_loudness_init(&meter, RATE, 2);
		for (int part = 0; part < 3; part++) {
			const size_t n = (size_t)seconds[test][part] * RATE;
			float *x = sine(1000, levels[test][part], n + 1, 0);
			for (size_t i = 0; i < n; i += BLOCK) {
				float *audio[JC_MAX_CHANNELS] = {x + i, x + i};
				jc_loudness_process(&meter, audio, BLOCK);
			}
			free(x);
		}
		check("caso", jc_loudness_integrated(&meter), expected[test] - 0.1, expected[test] + 0.1, "LUFS");
	}
}

int main(void)
{
	equalizer();
	compressor();
	gate_and_deesser();
	limiter();
	loudness();
	printf(failures ? "\n%d medidas no cumplen\n" : "\nTodo cumple\n", failures);
	return failures != 0;
}
