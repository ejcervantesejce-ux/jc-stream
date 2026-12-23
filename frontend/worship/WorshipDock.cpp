#include "WorshipDock.hpp"
#include "PhoneDialog.hpp"
#include "WorshipSetupDialog.hpp"

#include <OBSApp.hpp>

#include <qt-wrappers.hpp>

#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

#include "moc_WorshipDock.cpp"

namespace JCStream {

namespace {

struct ButtonText {
	const char *name;
	const char *help;
};

ButtonText Describe(Moment moment)
{
	switch (moment) {
	case Moment::Welcome:
		return {"JCStream.Worship.Welcome", "JCStream.Worship.Welcome.Help"};
	case Moment::Worship:
		return {"JCStream.Worship.Worship", "JCStream.Worship.Worship.Help"};
	case Moment::Sermon:
		return {"JCStream.Worship.Sermon", "JCStream.Worship.Sermon.Help"};
	case Moment::Verse:
		return {"JCStream.Worship.Verse", "JCStream.Worship.Verse.Help"};
	}
	return {"", ""};
}

constexpr int phoneInterval = 2000;

} // namespace

WorshipDock::WorshipDock(QWidget *parent) : QWidget(parent)
{
	auto layout = new QVBoxLayout(this);
	layout->setContentsMargins(4, 4, 4, 4);

	help = new QLabel(QTStr(WorshipScenes::Supported() ? "JCStream.Worship.Empty" : "JCStream.Worship.Unsupported"),
			  this);
	help->setWordWrap(true);
	help->setAlignment(Qt::AlignCenter);
	layout->addWidget(help);

	for (Moment moment : allMoments) {
		const ButtonText text = Describe(moment);
		auto button = new QPushButton(QTStr(text.name), this);
		button->setToolTip(QTStr(text.help));
		button->setCheckable(true);
		button->setMinimumHeight(44);
		connect(button, &QPushButton::clicked, this, [this, moment]() { Show(moment); });
		buttons[moment] = button;
		layout->addWidget(button);
	}

	lyrics = new QLabel(this);
	lyrics->setWordWrap(true);
	lyrics->setAlignment(Qt::AlignCenter);
	layout->addWidget(lyrics);

	phones = new QLabel(this);
	phones->setWordWrap(true);
	phones->setAlignment(Qt::AlignCenter);
	layout->addWidget(phones);
	layout->addStretch();

	connectPhone = new QPushButton(QTStr("JCStream.Phone.Connect"), this);
	connect(connectPhone, &QPushButton::clicked, this, &WorshipDock::ConnectPhone);
	layout->addWidget(connectPhone);

	setUp = new QPushButton(this);
	setUp->setEnabled(WorshipScenes::Supported());
	connect(setUp, &QPushButton::clicked, this, &WorshipDock::SetUp);
	layout->addWidget(setUp);

	connect(&scenes, &WorshipScenes::ScenesChanged, this, &WorshipDock::UpdateScenes);
	connect(&scenes, &WorshipScenes::CurrentChanged, this, &WorshipDock::UpdateCurrent);
	connect(&scenes, &WorshipScenes::LyricsStateChanged, this, &WorshipDock::UpdateLyricsState);

	connect(&phoneTimer, &QTimer::timeout, this, &WorshipDock::UpdatePhones);
	phoneTimer.start(phoneInterval);

	UpdateScenes();
	UpdateLyricsState();
}

void WorshipDock::UpdateScenes()
{
	const bool exists = scenes.Exists();
	help->setVisible(!exists);
	lyrics->setVisible(exists);
	for (auto &[moment, button] : buttons) {
		button->setVisible(exists);
	}
	setUp->setText(QTStr(exists ? "JCStream.Worship.Change" : "JCStream.Worship.SetUp"));
	UpdateCurrent();
	UpdatePhones();
}

void WorshipDock::UpdateCurrent()
{
	const std::optional<Moment> current = scenes.Current();
	for (auto &[moment, button] : buttons) {
		button->setChecked(current == moment);
	}
}

void WorshipDock::UpdateLyricsState()
{
	switch (scenes.GetLyricsState()) {
	case WorshipScenes::LyricsState::Unknown:
		lyrics->setText(QTStr("JCStream.Worship.Lyrics.Connecting"));
		setClasses(lyrics, "text-muted");
		break;
	case WorshipScenes::LyricsState::Offline:
		lyrics->setText(QTStr("JCStream.Worship.Lyrics.Offline"));
		setClasses(lyrics, "text-warning");
		break;
	case WorshipScenes::LyricsState::Online:
		lyrics->setText(QTStr("JCStream.Worship.Lyrics.Online"));
		setClasses(lyrics, "text-success");
		break;
	}
}

void WorshipDock::UpdatePhones()
{
	const std::vector<int> inUse = PhoneCamera::InUse();
	phones->setVisible(!inUse.empty());
	connectPhone->setVisible(!inUse.empty());

	monitor.Check();
	bool allSending = true;
	QStringList lines;
	for (int phone : inUse) {
		const bool sending = monitor.IsSending(phone);
		allSending = allSending && sending;
		lines.append(QTStr(sending ? "JCStream.Phone.Connected" : "JCStream.Phone.Waiting")
				     .arg(PhoneCamera::Name(phone)));
	}

	const QString text = lines.join('\n');
	if (phones->text() != text) {
		phones->setText(text);
		setClasses(phones, allSending ? "text-success" : "text-warning");
	}
}

void WorshipDock::Show(Moment moment)
{
	if (scenes.Find(moment)) {
		scenes.Show(moment);
	} else {
		/* Its scene was deleted. */
		SetUp();
	}
	/* The click changes the button, even if the scene stays the same. */
	UpdateCurrent();
}

void WorshipDock::SetUp()
{
	WorshipSetupDialog dialog(this, &scenes);
	if (dialog.exec() == QDialog::Accepted) {
		const size_t phonesBefore = PhoneCamera::InUse().size();
		scenes.SetUp(dialog.Address(), dialog.SelectedCameras());
		WorshipScenes::SetSoundDelay(dialog.SoundDelay());
		if (PhoneCamera::InUse().size() > phonesBefore) {
			ConnectPhone();
		}
	}
}

void WorshipDock::ConnectPhone()
{
	PhoneDialog(this).exec();
}

} // namespace JCStream
