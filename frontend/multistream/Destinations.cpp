#include "Destinations.hpp"

namespace JCStream {

const std::vector<Platform> &Platforms()
{
	static const std::vector<Platform> platforms = {
		{"facebook", "Facebook", "rtmps://rtmp-api.facebook.com:443/rtmp/",
		 "https://www.facebook.com/live/create", "JCStream.Platform.Facebook.Help", false, false},
		{"instagram", "Instagram", "", "https://www.instagram.com/", "JCStream.Platform.Instagram.Help", true,
		 true},
		{"tiktok", "TikTok", "", "https://livecenter.tiktok.com/producer", "JCStream.Platform.TikTok.Help",
		 true, true},
		{"youtube", "YouTube", "rtmps://a.rtmps.youtube.com:443/live2", "https://studio.youtube.com/",
		 "JCStream.Platform.YouTube.Help", false, false},
		{"kick", "Kick", "", "https://dashboard.kick.com/stream", "JCStream.Platform.Kick.Help", false, false},
		{"custom", "RTMP", "", "", "JCStream.Platform.Custom.Help", false, false},
	};
	return platforms;
}

Platform GetPlatform(const QString &id)
{
	for (const Platform &platform : Platforms()) {
		if (id == platform.id) {
			return platform;
		}
	}
	return Platforms().back();
}

bool Destination::NeedsNewKey() const
{
	return !IsComplete() || (keyUsed && GetPlatform(platform).keyPerBroadcast);
}

} // namespace JCStream
