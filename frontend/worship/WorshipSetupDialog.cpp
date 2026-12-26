#include "WorshipSetupDialog.hpp"

#include <OBSApp.hpp>

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

#include "moc_WorshipSetupDialog.cpp"

namespace JCStream {

namespace {

constexpr int noCamera = -1;

const char *CameraLabel(Moment moment)
{
	switch (moment) {
	case Moment::Welcome:
		return "JCStream.Worship.Camera.Welcome";
	case Moment::Worship:
		return "JCStream.Worship.Camera.Worship";
	default:
		return "JCStream.Worship.Camera.Sermon";
	}
}

QLabel *AddNote(QWidget *parent, const char *text)
{
	auto note = new QLabel(QTStr(text), parent);
	note->setWordWrap(true);
	return note;
}

} // namespace

WorshipSetupDialog::WorshipSetupDialog(QWidget *parent, const WorshipScenes *scenes)
	: QDialog(parent),
	  cameras(scenes->AvailableCameras())
{
	setWindowTitle(QTStr("JCStream.Worship.SetUp"));
	setMinimumWidth(460);

	const WorshipScenes::Cameras selected = scenes->SelectedCameras();

	auto form = new QFormLayout;
	for (Moment moment : allMoments) {
		if (!HasCamera(moment)) {
			continue;
		}

		auto selector = new QComboBox(this);
		for (size_t i = 0; i < cameras.size(); i++) {
			selector->addItem(cameras[i].name, (int)i);
		}
		selector->addItem(QTStr("JCStream.Worship.NoCamera"), noCamera);

		/* The first time, every moment starts with the first camera. */
		const auto current = selected.find(moment);
		if (current != selected.end()) {
			int index = noCamera;
			for (size_t i = 0; current->second && i < cameras.size(); i++) {
				if (cameras[i] == *current->second) {
					index = (int)i;
				}
			}
			selector->setCurrentIndex(selector->findData(index));
		}

		selectors[moment] = selector;
		form->addRow(QTStr(CameraLabel(moment)), selector);
	}

	address = new QComboBox(this);
	address->setEditable(true);
	address->setInsertPolicy(QComboBox::NoInsert);
	address->setEditText(scenes->Address().authority());

	search = new QPushButton(QTStr("JCStream.Worship.Search"), this);
	search->setAutoDefault(false);
	connect(search, &QPushButton::clicked, this, &WorshipSetupDialog::Search);
	connect(&finder, &LyricsFinder::Finished, this, &WorshipSetupDialog::SearchFinished);

	auto addressRow = new QHBoxLayout;
	addressRow->addWidget(address, 1);
	addressRow->addWidget(search);
	form->addRow(QTStr("JCStream.Worship.Address"), addressRow);

	searchResult = new QLabel(this);
	searchResult->setWordWrap(true);
	searchResult->hide();
	form->addRow(QString(), searchResult);

	soundDelay = new QSpinBox(this);
	soundDelay->setRange(0, 3000);
	soundDelay->setSingleStep(50);
	soundDelay->setSuffix(" ms");
	soundDelay->setValue(WorshipScenes::SoundDelay());
	soundDelay->setEnabled(WorshipScenes::HasMicrophone());
	form->addRow(QTStr("JCStream.Worship.SoundDelay"), soundDelay);

	auto buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
	accept = buttons->addButton(QTStr("JCStream.Worship.Save"), QDialogButtonBox::AcceptRole);
	accept->setDefault(true);
	connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
	connect(address, &QComboBox::editTextChanged, this, [this]() { accept->setEnabled(Address().isValid()); });

	auto layout = new QVBoxLayout(this);
	layout->addWidget(AddNote(this, "JCStream.Worship.SetUp.Help"));
	layout->addLayout(form);
	layout->addWidget(AddNote(this, "JCStream.Worship.Address.Help"));
	layout->addWidget(AddNote(this, "JCStream.Worship.SoundDelay.Help"));
	if (WorshipScenes::SupportsConsole()) {
		layout->addWidget(AddNote(this, "JCStream.Worship.Console.Help"));
	}
	layout->addWidget(buttons);
}

WorshipScenes::Cameras WorshipSetupDialog::SelectedCameras() const
{
	WorshipScenes::Cameras selected;
	for (const auto &[moment, selector] : selectors) {
		const int index = selector->currentData().toInt();
		selected[moment] = index == noCamera ? std::nullopt : std::optional(cameras[index]);
	}
	return selected;
}

QUrl WorshipSetupDialog::Address() const
{
	return WorshipScenes::ParseAddress(address->currentText());
}

int WorshipSetupDialog::SoundDelay() const
{
	return soundDelay->value();
}

void WorshipSetupDialog::Search()
{
	search->setEnabled(false);
	searchResult->setText(QTStr("JCStream.Worship.Search.Running"));
	searchResult->show();
	finder.Start();
}

void WorshipSetupDialog::SearchFinished(const QStringList &addresses)
{
	search->setEnabled(true);

	if (addresses.isEmpty()) {
		searchResult->setText(QTStr("JCStream.Worship.Search.None"));
		return;
	}

	const QString current = address->currentText();
	address->clear();
	address->addItems(addresses);
	/* What already works stays selected. */
	if (addresses.contains(current)) {
		address->setCurrentText(current);
	}
	searchResult->setText(addresses.size() == 1 ? QTStr("JCStream.Worship.Search.Found")
						    : QTStr("JCStream.Worship.Search.Several"));
}

} // namespace JCStream
