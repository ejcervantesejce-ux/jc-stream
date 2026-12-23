#include "QualityDialog.hpp"

#include <OBSApp.hpp>

#include <qt-wrappers.hpp>

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QSpinBox>
#include <QVBoxLayout>

#include <algorithm>

#include "moc_QualityDialog.cpp"

namespace JCStream {

QualityDialog::QualityDialog(QWidget *parent, const Quality &quality) : QDialog(parent)
{
	setWindowTitle(QTStr("JCStream.Quality"));
	setMinimumWidth(440);

	encoder = new QComboBox(this);
	encoder->addItem(QTStr("JCStream.Quality.Automatic")
				 .arg(QT_UTF8(obs_encoder_get_display_name(MultistreamEngine::BestEncoder()))),
			 QString());
	for (const char *id : MultistreamEngine::AvailableEncoders()) {
		encoder->addItem(QT_UTF8(obs_encoder_get_display_name(id)), QString(id));
	}
	encoder->setCurrentIndex(std::max(encoder->findData(quality.encoder), 0));

	const auto addBitrate = [this](int value) {
		auto box = new QSpinBox(this);
		box->setRange(500, 20000);
		box->setSingleStep(250);
		box->setSuffix(" kbps");
		box->setValue(value);
		return box;
	};
	horizontalKbps = addBitrate(quality.horizontalKbps);
	verticalKbps = addBitrate(quality.verticalKbps);

	verticalSize = new QComboBox(this);
	verticalSize->addItem("720 × 1280", 720);
	verticalSize->addItem("1080 × 1920", 1080);
	verticalSize->setCurrentIndex(verticalSize->findData(quality.verticalWidth));

	audioKbps = new QComboBox(this);
	for (int kbps : {96, 128, 160, 192, 256}) {
		audioKbps->addItem(QStringLiteral("%1 kbps").arg(kbps), kbps);
	}
	audioKbps->setCurrentIndex(std::max(audioKbps->findData(quality.audioKbps), 0));

	auto form = new QFormLayout;
	form->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow);
	form->addRow(QTStr("JCStream.Quality.Encoder"), encoder);
	form->addRow(QTStr("JCStream.Quality.HorizontalBitrate"), horizontalKbps);
	form->addRow(QTStr("JCStream.Quality.VerticalSize"), verticalSize);
	form->addRow(QTStr("JCStream.Quality.VerticalBitrate"), verticalKbps);
	form->addRow(QTStr("JCStream.Quality.Audio"), audioKbps);

	auto note = new QLabel(QTStr("JCStream.Quality.Note"), this);
	note->setWordWrap(true);

	auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
	connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

	auto layout = new QVBoxLayout(this);
	layout->addLayout(form);
	layout->addWidget(note);
	layout->addWidget(buttons);
}

Quality QualityDialog::GetQuality() const
{
	Quality quality;
	quality.encoder = encoder->currentData().toString();
	quality.horizontalKbps = horizontalKbps->value();
	quality.verticalKbps = verticalKbps->value();
	quality.verticalWidth = verticalSize->currentData().toInt();
	quality.audioKbps = audioKbps->currentData().toInt();
	return quality;
}

} // namespace JCStream
