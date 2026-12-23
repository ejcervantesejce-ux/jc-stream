#pragma once

#include <QString>

#include <vector>

namespace JCStream {

/** What JC Stream knows about a platform, so the user only has to paste the key. */
struct Platform {
	const char *id;
	const char *name;
	/** Fixed server, or empty when the platform hands out one with every key. */
	const char *server;
	/** Page where the platform shows the stream key. */
	const char *keyPage;
	/** Locale key of the text that explains how to get the stream key. */
	const char *help;
	bool vertical;
	/** The platform hands out a new key for every broadcast. */
	bool keyPerBroadcast;
};

struct Destination {
	QString id;
	QString platform;
	QString name;
	QString server;
	QString key;
	bool vertical = false;
	bool enabled = true;
	/** The key already went live once. Only matters if the platform changes it every time. */
	bool keyUsed = false;

	bool IsComplete() const { return !server.isEmpty() && !key.isEmpty(); }
	bool NeedsNewKey() const;
};

const std::vector<Platform> &Platforms();
/** Never fails: unknown ids get the custom platform. */
Platform GetPlatform(const QString &id);

} // namespace JCStream
