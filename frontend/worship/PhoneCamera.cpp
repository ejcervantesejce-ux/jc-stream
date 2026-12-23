#include "PhoneCamera.hpp"

#include <OBSApp.hpp>

#include <qt-wrappers.hpp>

#include <QNetworkInterface>
#include <QUdpSocket>
#include <QXmlStreamWriter>

#include <algorithm>

namespace JCStream::PhoneCamera {

namespace {

constexpr auto sourceId = "ffmpeg_source";
constexpr auto phoneMark = "jcstream_phone";
constexpr int firstPort = 5001;
/* Microseconds that SRT has to recover what the Wi-Fi loses. */
constexpr int latency = 300000;

int Port(int phone)
{
	return firstPort + phone - 1;
}

struct Profile {
	const char *name;
	const char *resolution;
	const char *bitrate;
};

/* Only the iPhone 15 Pro and later send 4K. */
constexpr Profile profiles[] = {
	{"HD", "HD", "9000000"},
	{"HD (Wi-Fi lento)", "HD", "5000000"},
	{"4K (iPhone 15 Pro o posterior)", "4K", "20000000"},
};

std::map<int, OBSSource> Sources()
{
	std::map<int, OBSSource> sources;
	auto collect = [](void *data, obs_source_t *source) {
		const int phone = NumberOf(source);
		if (phone && !obs_source_removed(source)) {
			static_cast<std::map<int, OBSSource> *>(data)->emplace(phone, source);
		}
		return true;
	};
	obs_enum_sources(collect, &sources);
	return sources;
}

} // namespace

QString Name(int phone)
{
	return QStringLiteral("iPhone %1").arg(phone);
}

int NumberOf(obs_source_t *source)
{
	OBSDataAutoRelease data = obs_source_get_private_settings(source);
	return (int)obs_data_get_int(data, phoneMark);
}

OBSSource Create(int phone, const QString &sourceName)
{
	const QString input = QStringLiteral("srt://0.0.0.0:%1?mode=listener&latency=%2").arg(Port(phone)).arg(latency);

	OBSDataAutoRelease settings = obs_data_create();
	obs_data_set_bool(settings, "is_local_file", false);
	obs_data_set_string(settings, "input", QT_TO_UTF8(input));
	obs_data_set_string(settings, "input_format", "mpegts");
	obs_data_set_int(settings, "reconnect_delay_sec", 1);
	/* The phone stays connected while another scene is on air. */
	obs_data_set_bool(settings, "restart_on_activate", false);
	obs_data_set_bool(settings, "close_when_inactive", false);
	/* If the network fails, the last image is better than a black screen. */
	obs_data_set_bool(settings, "clear_on_media_end", false);
	/* FFmpeg studies the video before it shows it. What arrives meanwhile has to
	 * be thrown away, or the image would stay that late until the end. */
	obs_data_set_string(settings, "ffmpeg_options", "analyzeduration=1000000 fflags=nobuffer");

	OBSSourceAutoRelease source = obs_source_create(sourceId, QT_TO_UTF8(sourceName), settings, nullptr);
	if (source) {
		OBSDataAutoRelease data = obs_source_get_private_settings(source);
		obs_data_set_int(data, phoneMark, phone);
		/* The sound of the service comes from the mixing console. */
		obs_source_set_muted(source, true);
	}
	return source.Get();
}

std::vector<int> InUse()
{
	std::vector<int> phones;
	for (const auto &[phone, source] : Sources()) {
		phones.push_back(phone);
	}
	return phones;
}

QHostAddress LocalAddress()
{
	/* Connecting a UDP socket sends nothing: it only chooses the network card. */
	QUdpSocket socket;
	socket.connectToHost(QHostAddress("192.0.2.1"), 9);
	if (socket.waitForConnected(500) && socket.localAddress().isPrivateUse()) {
		return socket.localAddress();
	}

	/* Without internet, there may be no route to choose. */
	for (const QNetworkInterface &card : QNetworkInterface::allInterfaces()) {
		const auto flags = card.flags();
		if (!(flags & QNetworkInterface::IsRunning) || (flags & QNetworkInterface::IsLoopBack)) {
			continue;
		}
		for (const QNetworkAddressEntry &entry : card.addressEntries()) {
			if (entry.ip().protocol() == QAbstractSocket::IPv4Protocol && entry.ip().isPrivateUse()) {
				return entry.ip();
			}
		}
	}
	return QHostAddress();
}

QByteArray StreamSettings(int phone, const QHostAddress &address)
{
	QByteArray file;
	QXmlStreamWriter xml(&file);
	xml.setAutoFormatting(true);
	xml.writeStartDocument();
	xml.writeStartElement("streaming");
	xml.writeStartElement("service");
	xml.writeTextElement("name", QStringLiteral("JC Stream - %1").arg(Name(phone)));

	xml.writeStartElement("servers");
	xml.writeStartElement("server");
	xml.writeTextElement("name", "JC Stream");
	xml.writeTextElement("url", QStringLiteral("srt://%1:%2").arg(address.toString()).arg(Port(phone)));
	xml.writeEndElement();
	xml.writeEndElement();

	xml.writeStartElement("profiles");
	for (const Profile &profile : profiles) {
		xml.writeStartElement("profile");
		xml.writeTextElement("name", QString::fromUtf8(profile.name));
		xml.writeEmptyElement("low-latency");
		xml.writeStartElement("config");
		xml.writeAttribute("resolution", profile.resolution);
		xml.writeTextElement("bitrate", profile.bitrate);
		xml.writeTextElement("audio-bitrate", "128000");
		xml.writeTextElement("keyframe-interval", "1");
		xml.writeEndElement();
		xml.writeEndElement();
	}
	xml.writeEndDocument();
	return file;
}

void Monitor::Check()
{
	std::map<int, Phone> current;
	for (const auto &[phone, source] : Sources()) {
		const int64_t time = obs_source_media_get_time(source);
		const auto previous = phones.find(phone);
		current[phone] = {time, previous != phones.end() && previous->second.time != time};
	}
	phones = std::move(current);
}

bool Monitor::IsSending(int phone) const
{
	const auto found = phones.find(phone);
	return found != phones.end() && found->second.sending;
}

} // namespace JCStream::PhoneCamera
