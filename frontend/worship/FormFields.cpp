#include "FormFields.hpp"
#include "PictureDialog.hpp"

#include <OBSApp.hpp>

#include <qt-wrappers.hpp>

#include <QColorDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QToolButton>

#include "moc_FormFields.cpp"

namespace JCStream {

ColorButton::ColorButton(QWidget *parent, const QColor &color_, const QString &title) : QPushButton(parent)
{
	setAutoDefault(false);
	SetColor(color_);
	connect(this, &QPushButton::clicked, this, [this, title]() {
		const QColor chosen = QColorDialog::getColor(color, this, title);
		if (chosen.isValid()) {
			SetColor(chosen);
			emit Changed();
		}
	});
}

void ColorButton::SetColor(const QColor &color_)
{
	color = color_;
	QPixmap sample(32, 16);
	sample.fill(color);
	setIcon(sample);
	setIconSize(sample.size());
	setText(color.name());
}

PictureField::PictureField(QWidget *parent, const QString &path_, const QString &empty_)
	: QWidget(parent),
	  empty(empty_)
{
	name = new QLabel(this);
	/* A long name must not make the window wider. */
	name->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
	name->setMinimumWidth(110);

	auto choose = new QPushButton(QTStr("JCStream.Ready.Choose"), this);
	choose->setAutoDefault(false);
	connect(choose, &QPushButton::clicked, this, [this]() {
		PictureDialog dialog(this, path);
		if (dialog.exec() == QDialog::Accepted && !dialog.Selected().isEmpty()) {
			SetPath(dialog.Selected());
			emit Changed();
		}
	});

	clear = new QToolButton(this);
	clear->setProperty("class", "icon-trash");
	clear->setToolTip(QTStr("JCStream.Destination.Remove"));
	connect(clear, &QToolButton::clicked, this, [this]() {
		SetPath(QString());
		emit Changed();
	});

	auto layout = new QHBoxLayout(this);
	layout->setContentsMargins(0, 0, 0, 0);
	layout->addWidget(name, 1);
	layout->addWidget(choose);
	layout->addWidget(clear);

	SetPath(path_);
}

void PictureField::SetPath(const QString &path_)
{
	path = path_;
	const QFileInfo file(path);
	const bool missing = !path.isEmpty() && !file.exists();
	name->setText(path.isEmpty() ? empty
		      : missing      ? QTStr("JCStream.Ready.Missing").arg(file.fileName())
				     : file.fileName());
	name->setToolTip(path);
	setClasses(name, missing ? "text-warning" : "");
	clear->setEnabled(!path.isEmpty());
}

} // namespace JCStream
