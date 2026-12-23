#include "PhoneDialog.hpp"

#include <OBSApp.hpp>

#include <qrcodegen.hpp>
#include <qt-wrappers.hpp>

#include <QComboBox>
#include <QDialogButtonBox>
#include <QLabel>
#include <QPainter>
#include <QTcpSocket>
#include <QVBoxLayout>

#include "moc_PhoneDialog.cpp"

namespace JCStream {

namespace {

constexpr int maxRequestSize = 8192;
constexpr int requestTimeout = 10000;
constexpr int stateInterval = 1500;

QPixmap DrawCode(const QString &text)
{
	using qrcodegen::QrCode;
	const QrCode code = QrCode::encodeText(QT_TO_UTF8(text), QrCode::Ecc::MEDIUM);

	/* The standard asks for a white margin of four modules. */
	constexpr int margin = 4;
	constexpr int scale = 6;
	const int size = (code.getSize() + 2 * margin) * scale;

	QPixmap image(size, size);
	image.fill(Qt::white);
	QPainter painter(&image);
	for (int y = 0; y < code.getSize(); y++) {
		for (int x = 0; x < code.getSize(); x++) {
			if (code.getModule(x, y)) {
				painter.fillRect((x + margin) * scale, (y + margin) * scale, scale, scale, Qt::black);
			}
		}
	}
	return image;
}

} // namespace

PhoneDialog::PhoneDialog(QWidget *parent) : QDialog(parent)
{
	setWindowTitle(QTStr("JCStream.Phone.Connect"));
	setMinimumWidth(460);

	phones = new QComboBox(this);
	for (int phone : PhoneCamera::InUse()) {
		phones->addItem(PhoneCamera::Name(phone), phone);
	}
	phones->setVisible(phones->count() > 1);
	connect(phones, &QComboBox::currentIndexChanged, this, [this]() {
		UpdateCode();
		UpdateState();
	});

	auto steps = new QLabel(QTStr("JCStream.Phone.Steps"), this);
	steps->setWordWrap(true);
	code = new QLabel(this);
	code->setAlignment(Qt::AlignCenter);
	link = new QLabel(this);
	link->setAlignment(Qt::AlignCenter);
	link->setWordWrap(true);
	link->setTextInteractionFlags(Qt::TextSelectableByMouse);
	state = new QLabel(this);
	state->setAlignment(Qt::AlignCenter);
	state->setWordWrap(true);
	auto note = new QLabel(QTStr("JCStream.Phone.Note"), this);
	note->setWordWrap(true);

	auto buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

	auto layout = new QVBoxLayout(this);
	layout->addWidget(phones);
	layout->addWidget(steps);
	layout->addWidget(code);
	layout->addWidget(link);
	layout->addWidget(state);
	layout->addWidget(note);
	layout->addWidget(buttons);

	connect(&server, &QTcpServer::newConnection, this, &PhoneDialog::Accept);
	server.listen(QHostAddress::AnyIPv4);

	/* The address changes if the computer moves to another network. */
	connect(&timer, &QTimer::timeout, this, [this]() {
		if (PhoneCamera::LocalAddress() != address) {
			UpdateCode();
		}
		monitor.Check();
		UpdateState();
	});
	timer.start(stateInterval);

	UpdateCode();
	UpdateState();
}

int PhoneDialog::Phone() const
{
	return phones->currentData().toInt();
}

void PhoneDialog::UpdateCode()
{
	address = PhoneCamera::LocalAddress();
	const bool ready = !address.isNull() && server.isListening();
	code->setVisible(ready);
	if (!ready) {
		link->setText(QTStr("JCStream.Phone.NoNetwork"));
		return;
	}
	const QString url =
		QStringLiteral("http://%1:%2/%3").arg(address.toString()).arg(server.serverPort()).arg(Phone());
	const QPixmap image = DrawCode(url);
	code->setPixmap(image);
	/* The window grows if the code appears later. */
	code->setMinimumSize(image.size());
	link->setText(url);
}

void PhoneDialog::UpdateState()
{
	const bool sending = monitor.IsSending(Phone());
	state->setText(
		QTStr(sending ? "JCStream.Phone.Connected" : "JCStream.Phone.Waiting").arg(PhoneCamera::Name(Phone())));
	setClasses(state, sending ? "text-success" : "text-warning");
}

void PhoneDialog::Accept()
{
	while (QTcpSocket *socket = server.nextPendingConnection()) {
		connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
		connect(socket, &QTcpSocket::readyRead, this, [this, socket]() { Answer(socket); });
		QTimer::singleShot(requestTimeout, socket, [socket]() { socket->abort(); });
	}
}

void PhoneDialog::Answer(QTcpSocket *socket)
{
	/* The request ends with an empty line. */
	const QByteArray request = socket->peek(maxRequestSize);
	if (!request.contains("\r\n\r\n")) {
		if (request.size() == maxRequestSize) {
			socket->abort();
		}
		return;
	}
	socket->readAll();

	const QList<QByteArray> words = request.left(request.indexOf("\r\n")).split(' ');
	const int phone = words.size() > 1 && words[0] == "GET" ? words[1].mid(1).toInt() : 0;

	QByteArray headers;
	QByteArray body;
	if (phones->findData(phone) >= 0) {
		/* The phone gets the address that it has just used, because it works. */
		body = PhoneCamera::StreamSettings(phone, socket->localAddress());
		headers = QStringLiteral("HTTP/1.1 200 OK\r\n"
					 "Content-Type: application/xml\r\n"
					 "Content-Disposition: attachment; filename=\"JC-Stream-iPhone-%1.xml\"\r\n"
					 "Cache-Control: no-store\r\n")
				  .arg(phone)
				  .toLatin1();
	} else {
		headers = "HTTP/1.1 404 Not Found\r\n";
	}
	headers += "Content-Length: " + QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n";
	socket->write(headers + body);
	socket->disconnectFromHost();
}

} // namespace JCStream
