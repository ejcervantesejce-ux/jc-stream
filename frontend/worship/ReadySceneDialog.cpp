#include "ReadySceneDialog.hpp"
#include "FormFields.hpp"

#include <OBSApp.hpp>

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSlider>
#include <QVBoxLayout>

#include <algorithm>

#include "moc_ReadySceneDialog.cpp"

namespace JCStream {

namespace {

constexpr QSize horizontalPreview(560, 315);
constexpr QSize verticalPreview(144, 256);
constexpr int previewDelay = 120;

void ShowPreview(QLabel *label, const ReadyScene &scene, const QSize &size)
{
	const qreal ratio = label->devicePixelRatioF();
	/* Drawn larger, because the lines are very thin. */
	const QImage image = DrawReadyScene(scene, size * 2 * ratio);
	QPixmap pixmap =
		QPixmap::fromImage(image.scaled(size * ratio, Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
	pixmap.setDevicePixelRatio(ratio);
	label->setPixmap(pixmap);
}

} // namespace

ReadySceneDialog::ReadySceneDialog(QWidget *parent, const QString &name_, const ReadyScene &scene_)
	: QDialog(parent),
	  scene(scene_)
{
	setWindowTitle(QTStr("JCStream.Ready.Edit"));

	previewTimer.setSingleShot(true);
	previewTimer.setInterval(previewDelay);
	connect(&previewTimer, &QTimer::timeout, this, &ReadySceneDialog::UpdatePreview);
	const auto changed = qOverload<>(&QTimer::start);

	name = new QLineEdit(name_, this);
	name->setMaxLength(60);
	title = new QLineEdit(scene.title, this);
	title->setMaxLength(120);
	connect(title, &QLineEdit::textChanged, &previewTimer, changed);
	detail = new QPlainTextEdit(scene.detail, this);
	detail->setTabChangesFocus(true);
	detail->setFixedHeight(detail->fontMetrics().lineSpacing() * 4 + 16);
	connect(detail, &QPlainTextEdit::textChanged, &previewTimer, changed);

	background = new ColorButton(this, scene.background, QTStr("JCStream.Ready.Background"));
	connect(background, &ColorButton::Changed, this, &ReadySceneDialog::UpdatePreview);
	ornament = new ColorButton(this, scene.ornament, QTStr("JCStream.Ready.Ornament"));
	connect(ornament, &ColorButton::Changed, this, &ReadySceneDialog::UpdatePreview);
	picture = new PictureField(this, scene.picture, QTStr("JCStream.Ready.None"));
	connect(picture, &PictureField::Changed, this, &ReadySceneDialog::UpdatePreview);
	logo = new PictureField(this, scene.logo, QTStr("JCStream.Ready.NoLogo"));
	connect(logo, &PictureField::Changed, this, &ReadySceneDialog::UpdatePreview);

	auto form = new QFormLayout;
	form->addRow(QTStr("JCStream.Ready.Name"), name);
	form->addRow(QTStr("JCStream.Ready.Text.Title"), title);
	form->addRow(QTStr("JCStream.Ready.Text.Detail"), detail);
	form->addRow(QTStr("JCStream.Ready.Background"), background);
	form->addRow(QTStr("JCStream.Ready.Ornament"), ornament);
	form->addRow(QTStr("JCStream.Ready.Picture"), picture);
	form->addRow(QTStr("JCStream.Ready.Logo"), logo);

	using Place = ReadyScene::LogoPlace;
	logoPlace = new QComboBox(this);
	logoPlace->addItem(QTStr("JCStream.Ready.LogoPlace.Center"), (int)Place::Center);
	logoPlace->addItem(QTStr("JCStream.Ready.LogoPlace.TopLeft"), (int)Place::TopLeft);
	logoPlace->addItem(QTStr("JCStream.Ready.LogoPlace.TopRight"), (int)Place::TopRight);
	logoPlace->addItem(QTStr("JCStream.Ready.LogoPlace.BottomLeft"), (int)Place::BottomLeft);
	logoPlace->addItem(QTStr("JCStream.Ready.LogoPlace.BottomRight"), (int)Place::BottomRight);
	logoPlace->setCurrentIndex(std::max(0, logoPlace->findData((int)scene.logoPlace)));
	connect(logoPlace, &QComboBox::currentIndexChanged, &previewTimer, changed);
	form->addRow(QTStr("JCStream.Ready.LogoPlace"), logoPlace);

	logoSize = new QSlider(Qt::Horizontal, this);
	logoSize->setRange(50, 200);
	logoSize->setValue(scene.logoSize);
	connect(logoSize, &QSlider::valueChanged, &previewTimer, changed);
	form->addRow(QTStr("JCStream.Ready.LogoSize"), logoSize);

	logoForAll = new QCheckBox(QTStr("JCStream.Ready.LogoForAll"), this);

	horizontal = new QLabel(this);
	horizontal->setFixedSize(horizontalPreview);
	vertical = new QLabel(this);
	vertical->setFixedSize(verticalPreview);

	auto previews = new QVBoxLayout;
	previews->addWidget(horizontal, 0, Qt::AlignHCenter);
	previews->addWidget(vertical, 0, Qt::AlignHCenter);
	previews->addStretch();

	auto fields = new QVBoxLayout;
	fields->addLayout(form);
	fields->addWidget(logoForAll);
	fields->addStretch();

	auto columns = new QHBoxLayout;
	columns->addLayout(fields, 1);
	columns->addLayout(previews);

	auto buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
	auto accept = buttons->addButton(QTStr("JCStream.Worship.Save"), QDialogButtonBox::AcceptRole);
	accept->setDefault(true);
	accept->setEnabled(!Name().isEmpty());
	connect(name, &QLineEdit::textChanged, accept, [this, accept]() { accept->setEnabled(!Name().isEmpty()); });
	connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

	auto layout = new QVBoxLayout(this);
	layout->addLayout(columns, 1);
	layout->addWidget(buttons);

	/* The text is what changes the most. */
	title->setFocus();
	title->selectAll();

	UpdatePreview();
}

void ReadySceneDialog::UpdatePreview()
{
	const ReadyScene current = Get();
	logoPlace->setEnabled(!current.logo.isEmpty());
	logoSize->setEnabled(!current.logo.isEmpty());
	ShowPreview(horizontal, current, horizontalPreview);
	ShowPreview(vertical, current, verticalPreview);
}

QString ReadySceneDialog::Name() const
{
	return name->text().trimmed();
}

ReadyScene ReadySceneDialog::Get() const
{
	ReadyScene result = scene;
	result.title = title->text().trimmed();
	result.detail = detail->toPlainText().trimmed();
	result.background = background->Color();
	result.ornament = ornament->Color();
	result.picture = picture->Path();
	result.logo = logo->Path();
	result.logoPlace = (ReadyScene::LogoPlace)logoPlace->currentData().toInt();
	result.logoSize = logoSize->value();
	return result;
}

bool ReadySceneDialog::LogoForAll() const
{
	return logoForAll->isChecked();
}

} // namespace JCStream
