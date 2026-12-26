#include "SceneButton.hpp"

#include <OBSApp.hpp>

#include <QHBoxLayout>
#include <QInputDialog>
#include <QMenu>
#include <QPushButton>
#include <QToolButton>

#include <algorithm>

#include "moc_SceneButton.cpp"

namespace JCStream {

namespace {

constexpr int maxTextWidth = 170;

} // namespace

SceneButton::SceneButton(QWidget *parent) : QWidget(parent)
{
	button = new QPushButton(this);
	button->setCheckable(true);
	button->setMinimumHeight(44);
	button->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
	connect(button, &QPushButton::clicked, this, &SceneButton::Clicked);

	menu = new QMenu(this);
	auto more = new QToolButton(this);
	more->setProperty("class", "icon-gear");
	more->setToolTip(QTStr("JCStream.Buttons.Change"));
	more->setMinimumHeight(button->minimumHeight());
	/* Not with setMenu, because it draws an arrow over the icon. */
	connect(more, &QToolButton::clicked, this,
		[this, more]() { menu->popup(more->mapToGlobal(QPoint(0, more->height()))); });

	auto layout = new QHBoxLayout(this);
	layout->setContentsMargins(0, 0, 0, 0);
	layout->addWidget(button, 1);
	layout->addWidget(more);
}

void SceneButton::SetText(const QString &text)
{
	button->setText(QString(text).replace("&", "&&"));
	/* The panel grows for a normal name, but not for a very long one. */
	button->setMinimumWidth(std::min(button->sizeHint().width(), maxTextWidth));
}

void SceneButton::SetHelp(const QString &text)
{
	button->setToolTip(text);
}

void SceneButton::SetOnAir(bool onAir)
{
	button->setChecked(onAir);
}

bool SceneButton::AskLabel(QWidget *parent, QString &label)
{
	bool accepted = false;
	const QString text = QInputDialog::getText(parent, QTStr("JCStream.Buttons.Rename"),
						   QTStr("JCStream.Buttons.Rename.Help"), QLineEdit::Normal, label,
						   &accepted);
	if (accepted) {
		label = text.trimmed().left(60);
	}
	return accepted;
}

} // namespace JCStream
