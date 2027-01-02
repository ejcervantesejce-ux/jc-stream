#pragma once

#include <QString>

#include <vector>

namespace JCStream {

class MasterAudio;
class MultistreamEngine;
class WorshipScenes;

/** One of the things that have to be right before going on air. */
struct ReviewItem {
	enum class Fix { None, Scenes, Cameras, Lyrics, Sound, Unmute, Platform };

	bool good;
	QString title;
	QString detail;
	/** What the button does, if it is not right. */
	Fix fix = Fix::None;
	QString platform;
	QString destination;
};

/** Does not include the speed of the internet, which takes a while. */
std::vector<ReviewItem> Review(const WorshipScenes &scenes, const MultistreamEngine &engine, MasterAudio &master);

/** What all the platforms that are ready need, in kbps. */
int NeededKbps(const MultistreamEngine &engine);

} // namespace JCStream
