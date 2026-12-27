#include "OverlayDialog.hpp"
#include "FormFields.hpp"

#include <OBSApp.hpp>

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

#include <algorithm>

#include "moc_OverlayDialog.cpp"

namespace JCStream {

namespace {

constexpr QSize horizontalPreview(560, 315);
constexpr QSize verticalPreview(144, 256);
constexpr int previewDelay = 120;
constexpr int maxText = 120;

void ShowPreview(QLabel *label, const std::vector<Overlay> &overlays, const OverlayStyle &style)
{
	const qreal ratio = label->devicePixelRatioF();
	/* Drawn larger, because the lines are very thin. */
	const QSize size = label->size() * 2 * ratio;
	QImage image(size, QImage::Format_RGB32);
	QPainter painter(&image);
	/* As the light of a stage: neither white nor black, to see how it looks over a camera. */
	QLinearGradient stage(QPointF(0, 0), QPointF(size.width(), size.height()));
	stage.setColorAt(0, QColor("#7f8894"));
	stage.setColorAt(1, QColor("#453d38"));
	painter.fillRect(image.rect(), stage);
	for (const Overlay &overlay : overlays) {
		painter.drawImage(0, 0, DrawOverlay(overlay, style, size));
	}
	painter.end();

	QPixmap pixmap = QPixmap::fromImage(
		image.scaled(label->size() * ratio, Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
	pixmap.setDevicePixelRatio(ratio);
	label->setPixmap(pixmap);
}

/** The fields at the left, the preview at the right and the buttons below. Returns the one that saves. */
QPushButton *LayOut(QDialog *dialog, QFormLayout *form, OverlayPreview *preview)
{
	auto fields = new QVBoxLayout;
	fields->addLayout(form);
	fields->addStretch();

	auto columns = new QHBoxLayout;
	columns->addLayout(fields, 1);
	columns->addWidget(preview);

	auto buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, dialog);
	auto accept = buttons->addButton(QTStr("JCStream.Worship.Save"), QDialogButtonBox::AcceptRole);
	accept->setDefault(true);
	QObject::connect(buttons, &QDialogButtonBox::accepted, dialog, &QDialog::accept);
	QObject::connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::reject);

	auto layout = new QVBoxLayout(dialog);
	layout->addLayout(columns, 1);
	layout->addWidget(buttons);
	return accept;
}

} // namespace

OverlayPreview::OverlayPreview(QWidget *parent) : QWidget(parent)
{
	horizontal = new QLabel(this);
	horizontal->setFixedSize(horizontalPreview);
	vertical = new QLabel(this);
	vertical->setFixedSize(verticalPreview);

	auto layout = new QVBoxLayout(this);
	layout->setContentsMargins(0, 0, 0, 0);
	layout->addWidget(horizontal, 0, Qt::AlignHCenter);
	layout->addWidget(vertical, 0, Qt::AlignHCenter);
	layout->addStretch();
}

void OverlayPreview::Show(const std::vector<Overlay> &overlays, const OverlayStyle &style)
{
	ShowPreview(horizontal, overlays, style);
	ShowPreview(vertical, overlays, style);
}

OverlayDialog::OverlayDialog(QWidget *parent, const Overlay &overlay_, const OverlayStyle &style_)
	: QDialog(parent),
	  overlay(overlay_),
	  style(style_)
{
	setWindowTitle(QTStr(overlay.id.isEmpty() ? "JCStream.Overlays.Add" : "JCStream.Overlays.Edit"));

	previewTimer.setSingleShot(true);
	previewTimer.setInterval(previewDelay);
	connect(&previewTimer, &QTimer::timeout, this, &OverlayDialog::UpdatePreview);
	const auto changed = qOverload<>(&QTimer::start);

	title = new QLineEdit(overlay.title, this);
	title->setMaxLength(maxText);
	connect(title, &QLineEdit::textChanged, &previewTimer, changed);
	detail = new QLineEdit(overlay.detail, this);
	detail->setMaxLength(maxText);
	connect(detail, &QLineEdit::textChanged, &previewTimer, changed);

	label = new QLineEdit(overlay.label, this);
	label->setMaxLength(60);
	/* Empty, it takes the title. */
	auto suggest = [this]() {
		label->setPlaceholderText(title->text().trimmed());
	};
	connect(title, &QLineEdit::textChanged, label, suggest);
	suggest();

	shape = new QComboBox(this);
	shape->addItem(QTStr("JCStream.Overlays.Shape.Name"), (int)Overlay::Shape::Name);
	shape->addItem(QTStr("JCStream.Overlays.Shape.Banner"), (int)Overlay::Shape::Banner);
	shape->addItem(QTStr("JCStream.Overlays.Shape.Frame"), (int)Overlay::Shape::Frame);
	shape->setCurrentIndex(std::max(0, shape->findData((int)overlay.shape)));
	connect(shape, &QComboBox::currentIndexChanged, this, &OverlayDialog::UpdateShape);

	photo = new PictureField(this, overlay.photo, QTStr("JCStream.Overlays.NoPhoto"));
	connect(photo, &PictureField::Changed, this, &OverlayDialog::UpdatePreview);

	place = new QComboBox(this);
	place->addItem(QTStr("JCStream.Overlays.Place.Bottom"), false);
	place->addItem(QTStr("JCStream.Overlays.Place.Top"), true);
	place->setCurrentIndex(overlay.top ? 1 : 0);
	place->setToolTip(QTStr("JCStream.Overlays.Place.Help"));
	connect(place, &QComboBox::currentIndexChanged, this, &OverlayDialog::UpdatePreview);

	seconds = new QSpinBox(this);
	seconds->setRange(0, 600);
	seconds->setSuffix(" s");
	seconds->setSpecialValueText(QTStr("JCStream.Overlays.Seconds.Never"));
	seconds->setValue(overlay.seconds);

	form = new QFormLayout;
	form->addRow(QTStr("JCStream.Ready.Text.Title"), title);
	form->addRow(QTStr("JCStream.Ready.Text.Detail"), detail);
	form->addRow(QTStr("JCStream.Overlays.Photo"), photo);
	form->addRow(QTStr("JCStream.Overlays.Shape"), shape);
	form->addRow(QTStr("JCStream.Overlays.Place"), place);
	form->addRow(QTStr("JCStream.Overlays.Seconds"), seconds);
	form->addRow(QTStr("JCStream.Ready.Name"), label);

	preview = new OverlayPreview(this);
	QPushButton *accept = LayOut(this, form, preview);
	auto check = [this, accept]() {
		accept->setEnabled(!Get().label.isEmpty());
	};
	connect(label, &QLineEdit::textChanged, accept, check);
	connect(title, &QLineEdit::textChanged, accept, check);
	check();

	title->setFocus();
	title->selectAll();
	UpdateShape();
}

void OverlayDialog::UpdateShape()
{
	const auto current = (Overlay::Shape)shape->currentData().toInt();
	form->setRowVisible(photo, current == Overlay::Shape::Name);
	form->setRowVisible(place, current != Overlay::Shape::Frame);
	form->setRowVisible(seconds, current != Overlay::Shape::Frame);
	UpdatePreview();
}

void OverlayDialog::UpdatePreview()
{
	preview->Show({Get()}, style);
}

Overlay OverlayDialog::Get() const
{
	Overlay result = overlay;
	result.title = title->text().trimmed();
	result.detail = detail->text().trimmed();
	result.label = label->text().trimmed();
	if (result.label.isEmpty()) {
		result.label = result.title;
	}
	result.shape = (Overlay::Shape)shape->currentData().toInt();
	result.photo = photo->Path();
	result.top = place->currentData().toBool();
	result.seconds = seconds->value();
	return result;
}

OverlayStyleDialog::OverlayStyleDialog(QWidget *parent, const OverlayStyle &style) : QDialog(parent)
{
	setWindowTitle(QTStr("JCStream.Overlays.Style"));

	kit = new QComboBox(this);
	for (const OverlayKit &item : OverlayKits()) {
		kit->addItem(QTStr(item.name), item.id);
	}
	kit->setCurrentIndex(std::max(0, kit->findData(style.kit)));

	background = new ColorButton(this, style.background, QTStr("JCStream.Ready.Background"));
	ornament = new ColorButton(this, style.ornament, QTStr("JCStream.Ready.Ornament"));
	logo = new PictureField(this, style.logo, QTStr("JCStream.Ready.NoLogo"));
	connect(kit, &QComboBox::currentIndexChanged, this, &OverlayStyleDialog::UseKitColors);
	connect(background, &ColorButton::Changed, this, &OverlayStyleDialog::UpdatePreview);
	connect(ornament, &ColorButton::Changed, this, &OverlayStyleDialog::UpdatePreview);
	connect(logo, &PictureField::Changed, this, &OverlayStyleDialog::UpdatePreview);

	auto form = new QFormLayout;
	form->addRow(QTStr("JCStream.Overlays.Kit"), kit);
	form->addRow(QTStr("JCStream.Ready.Background"), background);
	form->addRow(QTStr("JCStream.Ready.Ornament"), ornament);
	form->addRow(QTStr("JCStream.Ready.Logo"), logo);

	preview = new OverlayPreview(this);
	LayOut(this, form, preview);
	UpdatePreview();
}

void OverlayStyleDialog::UseKitColors()
{
	const OverlayKit &chosen = OverlayKits()[kit->currentIndex()];
	background->SetColor(QColor(chosen.background));
	ornament->SetColor(QColor(chosen.ornament));
	UpdatePreview();
}

void OverlayStyleDialog::UpdatePreview()
{
	Overlay frame;
	frame.shape = Overlay::Shape::Frame;
	frame.title = QTStr("JCStream.Overlays.Frame.Title");
	Overlay banner;
	banner.shape = Overlay::Shape::Banner;
	banner.title = QTStr("JCStream.Overlays.Welcome.Title");
	banner.detail = QTStr("JCStream.Overlays.Welcome.Detail");
	preview->Show({frame, banner}, Get());
}

OverlayStyle OverlayStyleDialog::Get() const
{
	return {kit->currentData().toString(), background->Color(), ornament->Color(), logo->Path()};
}

} // namespace JCStream
