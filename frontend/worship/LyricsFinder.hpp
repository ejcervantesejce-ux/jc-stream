#pragma once

#include <QNetworkAccessManager>
#include <QObject>
#include <QStringList>

namespace JCStream {

/** Looks for JC Lyrics on this computer and on the other ones of the local network. */
class LyricsFinder : public QObject {
	Q_OBJECT

	QNetworkAccessManager network;
	QStringList found;
	int pending = 0;

	void Ask(const QString &host);

public:
	explicit LyricsFinder(QObject *parent = nullptr) : QObject(parent) {}

	/** Does nothing if a search is already running. */
	void Start();

signals:
	/** With an "address:port" for each computer that answered. */
	void Finished(const QStringList &addresses);
};

} // namespace JCStream
