#include "LowerThirdDialog.hpp"

#include <OBSApp.hpp>

#include <QColorDialog>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLineEdit>
#include <QPixmap>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

#include <algorithm>

#include "moc_LowerThirdDialog.cpp"

namespace JCStream {

LowerThirdDialog::LowerThirdDialog(QWidget *parent, const LowerThird &lowerThird_)
	: QDialog(parent),
	  lowerThird(lowerThird_)
{
	setWindowTitle(QTStr(lowerThird.id.isEmpty() ? "JCStream.LowerThirds.Add" : "JCStream.LowerThirds.Edit"));
	setMinimumWidth(400);

	name = new QLineEdit(lowerThird.name, this);
	name->setMaxLength(80);
	name->setPlaceholderText(QTStr("JCStream.LowerThirds.Name.Example"));
	detail = new QLineEdit(lowerThird.detail, this);
	detail->setMaxLength(80);
	detail->setPlaceholderText(QTStr("JCStream.LowerThirds.Detail.Example"));

	style = new QComboBox(this);
	style->addItem(QTStr("JCStream.LowerThirds.Style.Diagonal"), "diagonal");
	style->addItem(QTStr("JCStream.LowerThirds.Style.Bar"), "bar");
	style->addItem(QTStr("JCStream.LowerThirds.Style.Line"), "line");
	style->addItem(QTStr("JCStream.LowerThirds.Style.Pill"), "pill");
	style->setCurrentIndex(std::max(0, style->findData(lowerThird.style)));

	color = new QPushButton(this);
	color->setAutoDefault(false);
	connect(color, &QPushButton::clicked, this, &LowerThirdDialog::ChooseColor);
	UpdateColor();

	place = new QComboBox(this);
	place->addItem(QTStr("JCStream.LowerThirds.Place.Bottom"), false);
	place->addItem(QTStr("JCStream.LowerThirds.Place.Top"), true);
	place->setCurrentIndex(lowerThird.top ? 1 : 0);
	place->setToolTip(QTStr("JCStream.LowerThirds.Place.Help"));

	seconds = new QSpinBox(this);
	seconds->setRange(0, 120);
	seconds->setSuffix(" s");
	seconds->setSpecialValueText(QTStr("JCStream.LowerThirds.Seconds.Never"));
	seconds->setValue(lowerThird.seconds);

	auto form = new QFormLayout;
	form->addRow(QTStr("JCStream.LowerThirds.Name"), name);
	form->addRow(QTStr("JCStream.LowerThirds.Detail"), detail);
	form->addRow(QTStr("JCStream.LowerThirds.Style"), style);
	form->addRow(QTStr("JCStream.LowerThirds.Color"), color);
	form->addRow(QTStr("JCStream.LowerThirds.Place"), place);
	form->addRow(QTStr("JCStream.LowerThirds.Seconds"), seconds);

	auto buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
	auto accept = buttons->addButton(QTStr("JCStream.Worship.Save"), QDialogButtonBox::AcceptRole);
	accept->setDefault(true);
	accept->setEnabled(!lowerThird.name.trimmed().isEmpty());
	connect(name, &QLineEdit::textChanged, accept,
		[accept](const QString &text) { accept->setEnabled(!text.trimmed().isEmpty()); });
	connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

	auto layout = new QVBoxLayout(this);
	layout->addLayout(form);
	layout->addWidget(buttons);
}

void LowerThirdDialog::ChooseColor()
{
	const QColor chosen =
		QColorDialog::getColor(QColor(lowerThird.color), this, QTStr("JCStream.LowerThirds.Color"));
	if (chosen.isValid()) {
		lowerThird.color = chosen.name();
		UpdateColor();
	}
}

void LowerThirdDialog::UpdateColor()
{
	QPixmap sample(32, 16);
	sample.fill(QColor(lowerThird.color));
	color->setIcon(sample);
	color->setIconSize(sample.size());
	color->setText(lowerThird.color);
}

LowerThird LowerThirdDialog::Get() const
{
	LowerThird result = lowerThird;
	result.name = name->text().trimmed();
	result.detail = detail->text().trimmed();
	result.style = style->currentData().toString();
	result.top = place->currentData().toBool();
	result.seconds = seconds->value();
	return result;
}

} // namespace JCStream
