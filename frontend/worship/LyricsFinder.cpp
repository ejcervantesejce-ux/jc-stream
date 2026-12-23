#include "LyricsFinder.hpp"

#include "WorshipScenes.hpp"

#include <QNetworkInterface>
#include <QNetworkReply>
#include <QSet>

#include <algorithm>

#include "moc_LyricsFinder.cpp"

namespace JCStream {

namespace {

constexpr int answerTimeout = 3000;
/* Larger networks are only searched around this computer. */
constexpr int minPrefixLength = 24;

/** The other addresses of the networks this computer is connected to. */
QSet<quint32> Neighbors()
{
	QSet<quint32> neighbors;
	QSet<quint32> own;

	for (const QNetworkInterface &card : QNetworkInterface::allInterfaces()) {
		const auto flags = card.flags();
		if (!(flags & QNetworkInterface::IsRunning) || (flags & QNetworkInterface::IsLoopBack)) {
			continue;
		}

		for (const QNetworkAddressEntry &entry : card.addressEntries()) {
			/* Never search outside the local network. */
			if (entry.ip().protocol() != QAbstractSocket::IPv4Protocol || !entry.ip().isPrivateUse()) {
				continue;
			}

			const quint32 address = entry.ip().toIPv4Address();
			own.insert(address);

			const int hostBits = 32 - std::clamp(entry.prefixLength(), minPrefixLength, 32);
			const quint32 count = 1u << hostBits;
			const quint32 first = address & ~(count - 1);
			for (quint32 i = 1; i + 1 < count; i++) {
				neighbors.insert(first + i);
			}
		}
	}
	return neighbors.subtract(own);
}

} // namespace

void LyricsFinder::Start()
{
	if (pending) {
		return;
	}
	found.clear();

	const QSet<quint32> neighbors = Neighbors();
	pending = (int)neighbors.size() + 1;
	for (quint32 address : neighbors) {
		Ask(QHostAddress(address).toString());
	}
	Ask("localhost");
}

void LyricsFinder::Ask(const QString &host)
{
	QUrl url = WorshipScenes::ParseAddress(host);
	const QString address = url.authority();
	url.setPath("/api/ping");

	QNetworkRequest request(url);
	request.setTransferTimeout(answerTimeout);

	QNetworkReply *reply = network.get(request);
	connect(reply, &QNetworkReply::finished, this, [this, reply, address]() {
		reply->deleteLater();
		if (WorshipScenes::IsLyricsAnswer(reply)) {
			found.append(address);
		}
		if (--pending == 0) {
			found.sort();
			emit Finished(found);
		}
	});
}

} // namespace JCStream
