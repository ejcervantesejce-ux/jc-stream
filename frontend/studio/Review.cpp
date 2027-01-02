#include "Review.hpp"

#include <audio/MasterAudio.hpp>
#include <multistream/MultistreamEngine.hpp>
#include <worship/WorshipScenes.hpp>

#include <OBSApp.hpp>

#include <qt-wrappers.hpp>

#include <QStringList>

#include <set>

namespace JCStream {

namespace {

constexpr double silence = -60.0;

void ReviewCameras(const WorshipScenes &scenes, std::vector<ReviewItem> &items)
{
	if (!scenes.Exists()) {
		items.push_back({false, QTStr("JCStream.Studio.Review.Scenes"),
				 QTStr("JCStream.Studio.Review.Scenes.Missing"), ReviewItem::Fix::Scenes});
		return;
	}

	std::set<QString> seen;
	QStringList working;
	QStringList broken;
	for (const auto &[moment, camera] : scenes.SelectedCameras()) {
		if (!camera || !seen.insert(camera->sourceUuid).second) {
			continue;
		}
		OBSSourceAutoRelease source = obs_get_source_by_uuid(QT_TO_UTF8(camera->sourceUuid));
		const bool image = source && obs_source_get_width(source) > 0;
		(image ? working : broken).append(camera->name);
	}
	if (seen.empty()) {
		items.push_back({false, QTStr("JCStream.Studio.Cameras"), QTStr("JCStream.Studio.Review.Cameras.None"),
				 ReviewItem::Fix::Cameras});
	} else if (!broken.isEmpty()) {
		items.push_back({false, QTStr("JCStream.Studio.Cameras"),
				 QTStr("JCStream.Studio.Review.Cameras.NoImage").arg(broken.join(", ")),
				 ReviewItem::Fix::Cameras});
	} else {
		items.push_back({true, QTStr("JCStream.Studio.Cameras"),
				 QTStr("JCStream.Studio.Review.Cameras.Good").arg(working.join(", "))});
	}

	if (WorshipScenes::Supported()) {
		const bool online = scenes.GetLyricsState() == WorshipScenes::LyricsState::Online;
		items.push_back({online, QStringLiteral("JC Lyrics"),
				 QTStr(online ? "JCStream.Worship.Lyrics.Online" : "JCStream.Studio.Review.Lyrics"),
				 online ? ReviewItem::Fix::None : ReviewItem::Fix::Lyrics});
	}
}

void ReviewPlatforms(const MultistreamEngine &engine, std::vector<ReviewItem> &items)
{
	QStringList ready;
	std::vector<ReviewItem> missing;
	for (const Destination &destination : engine.Destinations()) {
		if (!destination.enabled) {
			continue;
		}
		if (!destination.NeedsNewKey() || engine.IsActive(destination.id)) {
			ready.append(destination.name);
			continue;
		}
		missing.push_back({false, destination.name,
				   QTStr(destination.IsComplete() ? "JCStream.Studio.Review.NewKey"
								  : "JCStream.Studio.Review.NoKey"),
				   ReviewItem::Fix::Platform, destination.platform, destination.id});
	}
	if (!ready.isEmpty()) {
		items.push_back({true, ready.join(", "), QTStr("JCStream.Studio.Review.Ready")});
	} else if (missing.empty()) {
		items.push_back({false, QTStr("JCStream.Platforms"), QTStr("JCStream.Studio.Review.NoPlatforms"),
				 ReviewItem::Fix::Platform});
	}
	items.insert(items.end(), missing.begin(), missing.end());
}

} // namespace

std::vector<ReviewItem> Review(const WorshipScenes &scenes, const MultistreamEngine &engine, MasterAudio &master)
{
	std::vector<ReviewItem> items;
	ReviewCameras(scenes, items);

	const QString sound = QTStr("JCStream.Studio.Sound");
	if (master.IsMuted()) {
		items.push_back({false, sound, QTStr("JCStream.Studio.Review.Muted"), ReviewItem::Fix::Unmute});
	} else if (master.ShortTerm() <= silence) {
		items.push_back({false, sound, QTStr("JCStream.Studio.Review.NoSound"), ReviewItem::Fix::Sound});
	} else {
		items.push_back({true, sound, QTStr("JCStream.Studio.Review.Sound")});
	}

	ReviewPlatforms(engine, items);
	return items;
}

int NeededKbps(const MultistreamEngine &engine)
{
	const Quality &quality = engine.GetQuality();
	int total = 0;
	for (const Destination &destination : engine.Destinations()) {
		if (destination.enabled && destination.IsComplete()) {
			total += (destination.vertical ? quality.verticalKbps : quality.horizontalKbps) +
				 quality.audioKbps;
		}
	}
	return total;
}

} // namespace JCStream
