/*
 * The audio filter of JC Stream: low cut, gate, equalizer, de-esser and
 * compressor in one. The sound is processed in shared/jc-audio, and the
 * application has its own window for the settings (frontend/audio).
 */

#include <jc-audio-settings.h>

#include <obs-module.h>
#include <util/threading.h>

struct jc_audio_data {
	obs_source_t *context;

	/* Protects everything below, which the audio thread and the interface use. */
	pthread_mutex_t mutex;
	struct jc_strip strip;
	struct jc_strip_levels levels;
	bool levels_read;
};

static const char *jc_audio_name(void *unused)
{
	UNUSED_PARAMETER(unused);
	return obs_module_text("JCAudio");
}

static void jc_audio_update(void *data, obs_data_t *settings)
{
	struct jc_audio_data *filter = data;
	const struct jc_strip_settings strip_settings = jc_settings_load(settings);

	pthread_mutex_lock(&filter->mutex);
	jc_strip_update(&filter->strip, &strip_settings);
	pthread_mutex_unlock(&filter->mutex);
}

static void jc_audio_get_levels(void *data, calldata_t *cd)
{
	struct jc_audio_data *filter = data;

	pthread_mutex_lock(&filter->mutex);
	const struct jc_strip_levels levels = filter->levels;
	const bool fresh = !filter->levels_read;
	filter->levels_read = true;
	pthread_mutex_unlock(&filter->mutex);

	calldata_set_bool(cd, "fresh", fresh);
	calldata_set_float(cd, "input", levels.input);
	calldata_set_float(cd, "output", levels.output);
	calldata_set_float(cd, "gate", levels.gate);
	calldata_set_float(cd, "deesser", levels.deesser);
	calldata_set_float(cd, "compressor", levels.compressor);
}

static void *jc_audio_create(obs_data_t *settings, obs_source_t *context)
{
	struct jc_audio_data *filter = bzalloc(sizeof(struct jc_audio_data));
	filter->context = context;
	filter->levels_read = true;

	if (pthread_mutex_init(&filter->mutex, NULL) != 0) {
		blog(LOG_ERROR, "[JC Audio] Failed to create mutex");
		bfree(filter);
		return NULL;
	}

	const struct jc_strip_settings strip_settings = jc_settings_load(settings);
	jc_strip_init(&filter->strip, audio_output_get_sample_rate(obs_get_audio()),
		      audio_output_get_channels(obs_get_audio()), &strip_settings);

	proc_handler_add(obs_source_get_proc_handler(context),
			 "void " JC_AUDIO_LEVELS_PROC "(out bool fresh, out float input, out float output, "
			 "out float gate, out float deesser, out float compressor)",
			 jc_audio_get_levels, filter);
	return filter;
}

static void jc_audio_destroy(void *data)
{
	struct jc_audio_data *filter = data;
	pthread_mutex_destroy(&filter->mutex);
	bfree(filter);
}

static struct obs_audio_data *jc_audio_filter_audio(void *data, struct obs_audio_data *audio)
{
	struct jc_audio_data *filter = data;
	float *channels[JC_MAX_CHANNELS] = {0};
	struct jc_strip_levels levels;

	for (size_t i = 0; i < JC_MAX_CHANNELS && i < MAX_AV_PLANES; i++) {
		channels[i] = (float *)audio->data[i];
	}

	pthread_mutex_lock(&filter->mutex);
	jc_strip_process(&filter->strip, channels, audio->frames, &levels);

	/* The interface reads less often than the sound arrives, so the extremes add up. */
	struct jc_strip_levels *kept = &filter->levels;
	if (filter->levels_read) {
		*kept = levels;
	} else {
		kept->input = fmax(kept->input, levels.input);
		kept->output = fmax(kept->output, levels.output);
		kept->gate = fmin(kept->gate, levels.gate);
		kept->deesser = fmin(kept->deesser, levels.deesser);
		kept->compressor = fmin(kept->compressor, levels.compressor);
	}
	filter->levels_read = false;
	pthread_mutex_unlock(&filter->mutex);

	return audio;
}

struct obs_source_info jc_audio_filter = {
	.id = JC_AUDIO_FILTER_ID,
	.type = OBS_SOURCE_TYPE_FILTER,
	.output_flags = OBS_SOURCE_AUDIO,
	.get_name = jc_audio_name,
	.create = jc_audio_create,
	.destroy = jc_audio_destroy,
	.update = jc_audio_update,
	.filter_audio = jc_audio_filter_audio,
	.get_defaults = jc_settings_defaults,
};
