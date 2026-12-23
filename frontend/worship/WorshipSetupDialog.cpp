#include "WorshipSetupDialog.hpp"

#include <OBSApp.hpp>

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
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

	address = new QLineEdit(scenes->Address().toString(), this);
	form->addRow(QTStr("JCStream.Worship.Address"), address);

	auto buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
	accept = buttons->addButton(QTStr("JCStream.Worship.Save"), QDialogButtonBox::AcceptRole);
	accept->setDefault(true);
	connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
	connect(address, &QLineEdit::textChanged, this, [this]() { accept->setEnabled(Address().isValid()); });

	auto layout = new QVBoxLayout(this);
	layout->addWidget(
		AddNote(this, cameras.empty() ? "JCStream.Worship.SetUp.NoCameras" : "JCStream.Worship.SetUp.Help"));
	layout->addLayout(form);
	layout->addWidget(AddNote(this, "JCStream.Worship.Address.Help"));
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
	return WorshipScenes::ParseAddress(address->text());
}

} // namespace JCStream
