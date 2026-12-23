#pragma once

#include <obs.hpp>

#include <QByteArray>
#include <QHostAddress>
#include <QString>

#include <map>
#include <vector>

namespace JCStream {

/**
 * Phones that send their video through the network with the Blackmagic Camera
 * app. JC Stream waits for the call of each one on its own port, so the scenes
 * stay the same when another phone takes the place.
 */
namespace PhoneCamera {

constexpr int maxPhones = 3;

QString Name(int phone);
/** Number of the phone, from 1, or 0 if the source is not one. */
int NumberOf(obs_source_t *source);
OBSSource Create(int phone, const QString &sourceName);
/** The phones that have a source, sorted. */
std::vector<int> InUse();

/** Address of this computer in the local network, or a null one if there is no network. */
QHostAddress LocalAddress();
/** The file that tells Blackmagic Camera where to send the video. */
QByteArray StreamSettings(int phone, const QHostAddress &address);

/** Finds out which phones are sending video. Has to be asked periodically. */
class Monitor {
	struct Phone {
		int64_t time;
		bool sending;
	};
	std::map<int, Phone> phones;

public:
	/** Compares each phone with the last time. */
	void Check();
	bool IsSending(int phone) const;
};

} // namespace PhoneCamera
} // namespace JCStream
