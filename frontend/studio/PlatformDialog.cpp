#include "PlatformDialog.hpp"
#include "Look.hpp"

#include <multistream/DestinationDialog.hpp>
#include <multistream/MultistreamEngine.hpp>

#include <OBSApp.hpp>

#include <QApplication>
#include <QClipboard>
#include <QDesktopServices>
#include <QFrame>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

#include "moc_PlatformDialog.cpp"

namespace JCStream {

namespace {

struct CardText {
	const char *platform;
	const char *detail;
};

constexpr CardText cardTexts[] = {
	{"facebook", "JCStream.Studio.Connect.Facebook"},
	{"instagram", "JCStream.Studio.Connect.Instagram"},
	{"tiktok", "JCStream.Studio.Connect.TikTok"},
	{"youtube", "JCStream.Studio.Connect.YouTube"},
};

} // namespace

PlatformDialog::PlatformDialog(QWidget *parent, MultistreamEngine *engine_, const QString &platform_,
			       const QString &destination_)
	: QDialog(parent),
	  engine(engine_)
{
	setWindowTitle(QTStr("JCStream.Platforms"));
	setMinimumWidth(740);
	Look::Apply(this);

	auto row = new QHBoxLayout;
	row->setSpacing(10);
	for (const CardText &text : cardTexts) {
		const QString id = text.platform;
		auto card = new QPushButton(this);
		card->setCheckable(true);
		card->setCursor(Qt::PointingHandCursor);
		card->setMinimumWidth(160);
		card->setAccessibleName(GetPlatform(id).name);
		card->setStyleSheet("QPushButton { background: #2a251d; border: 1px solid #2a251d; border-radius: 12px;"
				    " height: 128px; min-height: 128px; max-height: 128px; margin: 0; }"
				    "QPushButton:hover { background: #39332a; }"
				    "QPushButton:focus { border-color: #7a6336; }"
				    "QPushButton:checked { border-color: #d6b26a; background: #332a1b; }");
		auto logo = new QLabel(card);
		logo->setPixmap(Look::PlatformLogo(id, 34, devicePixelRatioF()));
		auto detail = Look::Label(card, "muted", QTStr(text.detail));
		detail->setWordWrap(true);
		auto inside = new QVBoxLayout(card);
		inside->setContentsMargins(14, 12, 12, 10);
		inside->setSpacing(4);
		inside->addWidget(logo);
		inside->addSpacing(4);
		inside->addWidget(Look::Label(card, "title", GetPlatform(id).name));
		inside->addWidget(detail, 1, Qt::AlignTop);
		for (QLabel *label : card->findChildren<QLabel *>()) {
			label->setAttribute(Qt::WA_TransparentForMouseEvents);
		}
		connect(card, &QPushButton::clicked, this, [this, id]() {
			/* Changes the account that exists, if there is only one. */
			QString existing;
			for (const Destination &item : engine->Destinations()) {
				if (item.platform == id) {
					existing = item.id;
					break;
				}
			}
			Choose(id, existing);
		});
		cards[id] = card;
		row->addWidget(card, 1);
	}

	auto note = new QFrame(this);
	note->setProperty("kind", QStringLiteral("note"));
	noteTitle = Look::Label(note, "strong");
	noteText = Look::Label(note, "muted");
	noteText->setWordWrap(true);
	openPage = Look::Button(note, "line", "", "globe");
	connect(openPage, &QPushButton::clicked, this,
		[this]() { QDesktopServices::openUrl(QUrl(GetPlatform(platform).keyPage)); });
	noKey = Look::Button(note, "line", QTStr("JCStream.Studio.Connect.NoKey"), "circle-help");
	connect(noKey, &QPushButton::clicked, this, [this]() {
		noteTitle->setText(QTStr("JCStream.Studio.Connect.NoKey.Title"));
		noteText->setText(QTStr("JCStream.Studio.Connect.NoKey.Text"));
		noKey->hide();
	});
	auto noteTexts = new QVBoxLayout;
	noteTexts->setSpacing(2);
	noteTexts->addWidget(noteTitle);
	noteTexts->addWidget(noteText);
	auto noteLayout = new QHBoxLayout(note);
	noteLayout->setContentsMargins(15, 12, 12, 12);
	noteLayout->setSpacing(10);
	noteLayout->addLayout(noteTexts, 1);
	noteLayout->addWidget(openPage);
	noteLayout->addWidget(noKey);

	const auto field = [this](QWidget *parent, QLineEdit *&edit, const QString &placeholder) {
		auto layout = new QHBoxLayout;
		layout->setSpacing(8);
		edit = new QLineEdit(parent);
		edit->setProperty("kind", QStringLiteral("field"));
		edit->setPlaceholderText(placeholder);
		auto paste = Look::Button(parent, "line", QTStr("JCStream.Studio.Paste"), "clipboard-paste");
		paste->setFocusPolicy(Qt::NoFocus);
		QLineEdit *target = edit;
		connect(paste, &QPushButton::clicked, this, [target]() {
			target->setText(QApplication::clipboard()->text().trimmed());
			target->setFocus();
		});
		connect(edit, &QLineEdit::textChanged, this, &PlatformDialog::UpdateSave);
		layout->addWidget(edit, 1);
		layout->addWidget(paste);
		return layout;
	};

	form = new QWidget(this);
	keyLabel = Look::Label(form, "strong", QTStr("JCStream.Destination.Key"));
	QHBoxLayout *keyRow = field(form, key, QTStr("JCStream.Studio.Connect.PasteKey"));
	key->setEchoMode(QLineEdit::Password);
	showKey = Look::Button(form, "line", QTStr("Show"));
	showKey->setCheckable(true);
	connect(showKey, &QPushButton::toggled, this, [this](bool show) {
		key->setEchoMode(show ? QLineEdit::Normal : QLineEdit::Password);
		showKey->setText(QTStr(show ? "Hide" : "Show"));
	});
	keyRow->insertWidget(1, showKey);

	serverRow = new QWidget(form);
	QHBoxLayout *serverFields = field(serverRow, server, "rtmps://");
	serverHelp = Look::Label(serverRow, "muted");
	auto serverLayout = new QVBoxLayout(serverRow);
	serverLayout->setContentsMargins(0, 8, 0, 0);
	serverLayout->setSpacing(6);
	serverLayout->addWidget(Look::Label(serverRow, "strong", QTStr("JCStream.Destination.Server")));
	serverLayout->addLayout(serverFields);
	serverLayout->addWidget(serverHelp);

	auto formLayout = new QVBoxLayout(form);
	formLayout->setContentsMargins(0, 0, 0, 0);
	formLayout->setSpacing(6);
	formLayout->addWidget(note);
	formLayout->addSpacing(8);
	formLayout->addWidget(keyLabel);
	formLayout->addLayout(keyRow);
	formLayout->addWidget(serverRow);

	auto more = Look::Button(this, "foot", QTStr("JCStream.Studio.Connect.More"));
	connect(more, &QPushButton::clicked, this, &PlatformDialog::OpenAll);
	problem = Look::Label(this, "warn");
	auto cancel = Look::Button(this, "line", QTStr("Cancel"));
	connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
	save = Look::Button(this, "gold", QString());
	save->setDefault(true);
	connect(save, &QPushButton::clicked, this, &PlatformDialog::Save);

	auto buttons = new QHBoxLayout;
	buttons->setSpacing(10);
	buttons->addWidget(more);
	buttons->addStretch();
	buttons->addWidget(problem);
	buttons->addWidget(cancel);
	buttons->addWidget(save);

	auto layout = new QVBoxLayout(this);
	layout->setContentsMargins(24, 20, 24, 20);
	layout->setSpacing(14);
	layout->addWidget(Look::Label(this, "big", QTStr("JCStream.Studio.Connect")));
	layout->addLayout(row);
	layout->addWidget(form);
	layout->addSpacing(4);
	layout->addLayout(buttons);

	Choose(platform_, destination_);
}

void PlatformDialog::Choose(const QString &newPlatform, const QString &newDestination)
{
	platform = newPlatform;
	destination = newDestination;
	for (const auto &[id, card] : cards) {
		card->setChecked(id == platform);
	}
	form->setVisible(!platform.isEmpty());

	const Platform known = GetPlatform(platform);
	const Destination *existing = engine->Find(destination);
	const bool tiktok = platform == "tiktok";

	noteTitle->setText(tiktok ? QTStr("JCStream.Studio.Connect.TikTok.Title")
				  : QTStr("JCStream.Studio.Connect.Where").arg(known.name));
	noteText->setText(QTStr(tiktok ? "JCStream.Studio.Connect.TikTok.Text" : known.help));
	openPage->setText(tiktok ? QTStr("JCStream.Studio.Connect.TikTok.See")
				 : QTStr("JCStream.Studio.Connect.Open").arg(known.name));
	openPage->setVisible(known.keyPage[0] != '\0');
	noKey->setVisible(tiktok);

	const QString address = existing ? existing->server : QString(known.server);
	server->setText(address);
	/* Shown anyway if it was changed by hand. */
	serverRow->setVisible(known.server[0] == '\0' || address != known.server);
	serverHelp->setText(known.keyPerBroadcast ? QTStr("JCStream.Studio.Connect.BothChange").arg(known.name)
						  : QString());
	serverHelp->setVisible(known.keyPerBroadcast);
	key->setText(existing ? existing->key : QString());
	save->setText(QTStr("JCStream.Studio.Connect.Save").arg(known.name));
	save->setVisible(!platform.isEmpty());

	UpdateSave();
	if (!platform.isEmpty()) {
		key->setFocus();
		key->selectAll();
	}
	Fit();
	/* The fields take their final height when they are first shown. */
	QTimer::singleShot(0, this, &PlatformDialog::Fit);
}

void PlatformDialog::Fit()
{
	/* The texts wrap, so the height depends on the width. */
	for (QLayout *inner : {serverRow->layout(), form->layout(), layout()}) {
		inner->invalidate();
		inner->activate();
	}
	const int wide = qMax(width(), minimumWidth());
	resize(wide, qMax(layout()->totalHeightForWidth(wide), layout()->totalMinimumSize().height()));
}

void PlatformDialog::UpdateSave()
{
	const QString url = server->text().trimmed();
	const bool validServer = url.isEmpty() || url.startsWith("rtmp://", Qt::CaseInsensitive) ||
				 url.startsWith("rtmps://", Qt::CaseInsensitive);
	problem->setText(validServer ? QString() : QTStr("JCStream.Studio.Connect.BadServer"));
	const bool complete = !url.isEmpty() && !key->text().trimmed().isEmpty();
	/* One that exists can be saved without a key, to erase it. */
	save->setEnabled(validServer && (complete || !destination.isEmpty()));
}

void PlatformDialog::Save()
{
	const Platform known = GetPlatform(platform);
	Destination result;
	if (const Destination *existing = engine->Find(destination)) {
		result = *existing;
	} else {
		result.platform = known.id;
		result.name = known.name;
		result.vertical = known.vertical;
	}
	const QString newKey = key->text().trimmed();
	const QString newServer = server->text().trimmed();
	if (newKey != result.key || newServer != result.server) {
		result.keyUsed = false;
	}
	result.key = newKey;
	result.server = newServer;
	engine->SetDestination(result);
	accept();
}

void PlatformDialog::OpenAll()
{
	Destination start;
	if (const Destination *existing = engine->Find(destination)) {
		start = *existing;
	}
	DestinationDialog dialog(this, start);
	if (dialog.exec() == QDialog::Accepted) {
		engine->SetDestination(dialog.GetDestination());
		accept();
	}
}

} // namespace JCStream
