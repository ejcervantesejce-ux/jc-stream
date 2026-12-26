#pragma once

/*
 * The settings of the "JC Audio" filter and its presets, which the filter and
 * its window in the application share.
 */

#include "jc-audio-dsp.h"

#include <obs-data.h>

#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

#define JC_AUDIO_FILTER_ID "jc_audio_filter"
/** Procedure of the filter that gives the levels of "struct jc_strip_levels". */
#define JC_AUDIO_LEVELS_PROC "get_levels"

struct jc_preset {
	const char *id;
	struct jc_strip_settings settings;
};

/* Starting points, which each voice and each room will need to adjust. */
static const struct jc_preset jc_presets[] = {
	{"sermon",
	 {true,
	  90.0,
	  true,
	  -50.0,
	  12.0,
	  true,
	  {{110.0, 0.0, 0.7},
	   {250.0, -3.0, 1.1},
	   {500.0, -1.5, 1.0},
	   {3000.0, 2.5, 0.9},
	   {6000.0, 0.0, 1.0},
	   {10000.0, 1.5, 0.7}},
	  true,
	  6500.0,
	  -30.0,
	  true,
	  -24.0,
	  3.0,
	  8.0,
	  8.0,
	  160.0,
	  0.0}},
	{"singing",
	 {true,
	  100.0,
	  false,
	  -55.0,
	  12.0,
	  true,
	  {{150.0, 0.0, 0.7},
	   {280.0, -2.5, 1.0},
	   {800.0, -1.0, 1.0},
	   {3500.0, 2.0, 0.8},
	   {6000.0, 0.0, 1.0},
	   {11000.0, 2.5, 0.7}},
	  true,
	  7000.0,
	  -28.0,
	  true,
	  -22.0,
	  2.5,
	  8.0,
	  12.0,
	  200.0,
	  0.0}},
	{"music",
	 {true,
	  30.0,
	  false,
	  -60.0,
	  12.0,
	  true,
	  {{80.0, 1.5, 0.7},
	   {350.0, -1.5, 0.8},
	   {1000.0, 0.0, 1.0},
	   {3000.0, 0.0, 1.0},
	   {6000.0, 0.0, 1.0},
	   {10000.0, 1.0, 0.7}},
	  false,
	  7000.0,
	  -24.0,
	  true,
	  -18.0,
	  1.8,
	  10.0,
	  30.0,
	  300.0,
	  0.0}},
	{"console",
	 {true,
	  35.0,
	  false,
	  -60.0,
	  12.0,
	  true,
	  {{100.0, 0.0, 0.7},
	   {300.0, -1.0, 0.8},
	   {1000.0, 0.0, 1.0},
	   {3500.0, 0.5, 0.8},
	   {6000.0, 0.0, 1.0},
	   {10000.0, 0.5, 0.7}},
	  false,
	  7000.0,
	  -24.0,
	  true,
	  -18.0,
	  1.5,
	  12.0,
	  30.0,
	  300.0,
	  0.0}},
	{"flat",
	 {false,
	  80.0,
	  false,
	  -50.0,
	  12.0,
	  true,
	  {{100.0, 0.0, 0.7},
	   {250.0, 0.0, 1.0},
	   {800.0, 0.0, 1.0},
	   {2500.0, 0.0, 1.0},
	   {6000.0, 0.0, 1.0},
	   {10000.0, 0.0, 0.7}},
	  false,
	  6500.0,
	  -26.0,
	  false,
	  -20.0,
	  2.5,
	  8.0,
	  10.0,
	  180.0,
	  0.0}},
};

#define JC_PRESETS (sizeof(jc_presets) / sizeof(jc_presets[0]))
#define JC_DEFAULT_PRESET "sermon"
/** The preset of the settings that someone has moved. */
#define JC_CUSTOM_PRESET "custom"

static inline const struct jc_preset *jc_find_preset(const char *id)
{
	for (size_t i = 0; i < JC_PRESETS; i++) {
		if (id && strcmp(jc_presets[i].id, id) == 0) {
			return &jc_presets[i];
		}
	}
	return NULL;
}

/** Calls the macros for each setting with its name in the data, so that they are only written once. */
#define JC_FOR_EACH_SETTING(BOOL, NUMBER)               \
	BOOL("low_cut", low_cut)                        \
	NUMBER("low_cut_freq", low_cut_freq)            \
	BOOL("gate", gate)                              \
	NUMBER("gate_threshold", gate_threshold)        \
	NUMBER("gate_range", gate_range)                \
	BOOL("eq", eq)                                  \
	BOOL("deesser", deesser)                        \
	NUMBER("deesser_freq", deesser_freq)            \
	NUMBER("deesser_threshold", deesser_threshold)  \
	BOOL("compressor", compressor)                  \
	NUMBER("threshold", threshold)                  \
	NUMBER("ratio", ratio)                          \
	NUMBER("knee", knee)                            \
	NUMBER("attack", attack)                        \
	NUMBER("release", release)                      \
	NUMBER("output_gain", output_gain)

static inline const char *jc_band_key(char *key, size_t size, int band, const char *what)
{
	snprintf(key, size, "band%d_%s", band + 1, what);
	return key;
}

static inline struct jc_strip_settings jc_settings_load(obs_data_t *data)
{
	struct jc_strip_settings s;
	char key[32];
	memset(&s, 0, sizeof(s));
#define JC_BOOL(name, field) s.field = obs_data_get_bool(data, name);
#define JC_NUMBER(name, field) s.field = obs_data_get_double(data, name);
	JC_FOR_EACH_SETTING(JC_BOOL, JC_NUMBER)
#undef JC_BOOL
#undef JC_NUMBER
	for (int i = 0; i < JC_EQ_BANDS; i++) {
		s.bands[i].freq = obs_data_get_double(data, jc_band_key(key, sizeof(key), i, "freq"));
		s.bands[i].gain = obs_data_get_double(data, jc_band_key(key, sizeof(key), i, "gain"));
		s.bands[i].q = obs_data_get_double(data, jc_band_key(key, sizeof(key), i, "q"));
	}
	return s;
}

static inline void jc_settings_save(obs_data_t *data, const struct jc_strip_settings *s)
{
	char key[32];
#define JC_BOOL(name, field) obs_data_set_bool(data, name, s->field);
#define JC_NUMBER(name, field) obs_data_set_double(data, name, s->field);
	JC_FOR_EACH_SETTING(JC_BOOL, JC_NUMBER)
#undef JC_BOOL
#undef JC_NUMBER
	for (int i = 0; i < JC_EQ_BANDS; i++) {
		obs_data_set_double(data, jc_band_key(key, sizeof(key), i, "freq"), s->bands[i].freq);
		obs_data_set_double(data, jc_band_key(key, sizeof(key), i, "gain"), s->bands[i].gain);
		obs_data_set_double(data, jc_band_key(key, sizeof(key), i, "q"), s->bands[i].q);
	}
}

static inline void jc_settings_defaults(obs_data_t *data)
{
	const struct jc_strip_settings *s = &jc_find_preset(JC_DEFAULT_PRESET)->settings;
	char key[32];
	obs_data_set_default_string(data, "preset", JC_DEFAULT_PRESET);
#define JC_BOOL(name, field) obs_data_set_default_bool(data, name, s->field);
#define JC_NUMBER(name, field) obs_data_set_default_double(data, name, s->field);
	JC_FOR_EACH_SETTING(JC_BOOL, JC_NUMBER)
#undef JC_BOOL
#undef JC_NUMBER
	for (int i = 0; i < JC_EQ_BANDS; i++) {
		obs_data_set_default_double(data, jc_band_key(key, sizeof(key), i, "freq"), s->bands[i].freq);
		obs_data_set_default_double(data, jc_band_key(key, sizeof(key), i, "gain"), s->bands[i].gain);
		obs_data_set_default_double(data, jc_band_key(key, sizeof(key), i, "q"), s->bands[i].q);
	}
}

#ifdef __cplusplus
}
#endif
