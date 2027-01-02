#include "MasterAudio.hpp"

#include <OBSApp.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

namespace JCStream {

namespace {

constexpr const char *section = "JCAudio";
constexpr const char *protectKey = "Protect";
constexpr float fadeSeconds = 0.3f;

} // namespace

MasterAudio::MasterAudio()
{
	config_set_default_bool(App()->GetUserConfig(), section, protectKey, true);
	protect = config_get_bool(App()->GetUserConfig(), section, protectKey);

	const double sampleRate = audio_output_get_sample_rate(obs_get_audio());
	const size_t channels = audio_output_get_channels(obs_get_audio());
	channelCount = channels;
	for (auto &limiter : limiters) {
		limiter = std::make_unique<jc_limiter>();
		jc_limiter_init(limiter.get(), sampleRate, channels, ceiling);
		limiter->enabled = protect;
	}
	loudness = std::make_unique<jc_loudness>();
	jc_loudness_init(loudness.get(), sampleRate, channels);

	obs_set_master_audio_callback(Process, this);
	/* The first mix is the one that is streamed. This also keeps it working while nothing is on air. */
	obs_add_raw_audio_callback(0, nullptr, Measure, this);
}

MasterAudio::~MasterAudio()
{
	obs_remove_raw_audio_callback(0, Measure, this);
	obs_set_master_audio_callback(nullptr, nullptr);
}

void MasterAudio::SetProtects(bool on)
{
	{
		std::lock_guard lock(mutex);
		protect = on;
		for (auto &limiter : limiters) {
			limiter->enabled = on;
		}
	}
	config_set_bool(App()->GetUserConfig(), section, protectKey, on);
	config_save_safe(App()->GetUserConfig(), "tmp", nullptr);
}

void MasterAudio::Process(void *param, uint32_t mixers, audio_output_data *mixes, size_t channels,
			  uint32_t sampleRate, size_t frames)
{
	auto master = static_cast<MasterAudio *>(param);
	std::lock_guard lock(master->mutex);

	const float target = master->muted ? 0.0f : 1.0f;
	const float step = 1.0f / (fadeSeconds * (float)sampleRate);
	const float start = master->volume;
	const bool fades = start != 1.0f || target != 1.0f;
	if (fades) {
		const float change = step * (float)frames;
		master->volume = target > start ? std::min(target, start + change) : std::max(target, start - change);
	}

	for (size_t mix = 0; mix < MAX_AUDIO_MIXES; mix++) {
		if ((mixers & (1 << mix)) == 0) {
			continue;
		}
		for (size_t channel = 0; fades && channel < channels; channel++) {
			float *samples = mixes[mix].data[channel];
			for (size_t i = 0; samples && i < frames; i++) {
				const float moved = step * (float)i;
				samples[i] *= target > start ? std::min(target, start + moved)
							     : std::max(target, start - moved);
			}
		}
		const double gain = jc_limiter_process(master->limiters[mix].get(), mixes[mix].data, frames);
		if (mix == 0) {
			master->lowestGain = std::min(master->lowestGain, gain);
		}
	}
}

void MasterAudio::Measure(void *param, size_t, audio_data *data)
{
	auto master = static_cast<MasterAudio *>(param);
	std::array<float *, JC_MAX_CHANNELS> channels;
	for (size_t i = 0; i < channels.size(); i++) {
		channels[i] = reinterpret_cast<float *>(data->data[i]);
	}
	std::lock_guard lock(master->mutex);
	jc_loudness_process(master->loudness.get(), channels.data(), data->frames);
	/* The rest of the pointers are not set. */
	for (size_t channel = 0; channel < std::min(master->channelCount, channels.size()); channel++) {
		const float *samples = channels[channel];
		for (uint32_t i = 0; samples && i < data->frames; i++) {
			master->peak = std::max(master->peak, std::abs(samples[i]));
		}
	}
}

MasterAudio::Levels MasterAudio::Read()
{
	std::lock_guard lock(mutex);
	const Levels levels = {jc_loudness_short(loudness.get()), jc_loudness_integrated(loudness.get()), lowestGain};
	lowestGain = 0.0;
	return levels;
}

double MasterAudio::ShortTerm()
{
	std::lock_guard lock(mutex);
	return jc_loudness_short(loudness.get());
}

float MasterAudio::TakePeak()
{
	std::lock_guard lock(mutex);
	return std::exchange(peak, 0.0f);
}

void MasterAudio::SetMuted(bool on)
{
	std::lock_guard lock(mutex);
	muted = on;
}

bool MasterAudio::IsMuted()
{
	std::lock_guard lock(mutex);
	return muted;
}

void MasterAudio::RestartAverage()
{
	std::lock_guard lock(mutex);
	jc_loudness_reset(loudness.get());
}

} // namespace JCStream
