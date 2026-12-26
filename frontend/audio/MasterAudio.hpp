#pragma once

#include <jc-audio-master.h>
#include <obs.hpp>

#include <array>
#include <memory>
#include <mutex>

namespace JCStream {

/** Protects the final mix from clipping and measures its loudness. */
class MasterAudio {
public:
	struct Levels {
		/** In LUFS. JC_SILENCE is silence. */
		double shortTerm = JC_SILENCE;
		double integrated = JC_SILENCE;
		/** What the limiter takes away, in dB: zero or less. */
		double limiter = 0.0;
	};

	/** The highest peak that goes on air. The rest is margin for the conversion of each platform. */
	static constexpr double ceiling = -1.0;

private:
	std::mutex mutex;
	std::array<std::unique_ptr<jc_limiter>, MAX_AUDIO_MIXES> limiters;
	std::unique_ptr<jc_loudness> loudness;
	double lowestGain = 0.0;
	bool protect = true;

	static void Process(void *param, uint32_t mixers, audio_output_data *mixes, size_t channels,
			    uint32_t sampleRate, size_t frames);
	static void Measure(void *param, size_t mix, audio_data *data);

public:
	/** The audio has to be ready already. */
	MasterAudio();
	~MasterAudio();
	MasterAudio(const MasterAudio &) = delete;
	MasterAudio &operator=(const MasterAudio &) = delete;

	bool Protects() const { return protect; }
	void SetProtects(bool on);

	/** The gain of the limiter starts again after each read. */
	Levels Read();
	void RestartAverage();
};

} // namespace JCStream
