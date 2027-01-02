#include "SceneButton.hpp"

#include <studio/Card.hpp>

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

SceneButton::SceneButton(QWidget *parent, Style style) : QWidget(parent)
{
	menu = new QMenu(this);

	auto layout = new QHBoxLayout(this);
	layout->setContentsMargins(0, 0, 0, 0);

	if (style != Style::Button) {
		card = new Card(this, style == Style::SceneCard ? Card::Shape::Tile : Card::Shape::Note);
		connect(card, &Card::clicked, this, &SceneButton::Clicked);
		connect(card, &Card::MenuRequested, this, [this](const QPoint &position) { menu->popup(position); });
		layout->addWidget(card);
		QSizePolicy policy(QSizePolicy::Expanding, QSizePolicy::Fixed);
		policy.setHeightForWidth(card->hasHeightForWidth());
		setSizePolicy(policy);
		return;
	}

	button = new QPushButton(this);
	button->setCheckable(true);
	button->setMinimumHeight(44);
	button->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
	connect(button, &QPushButton::clicked, this, &SceneButton::Clicked);

	auto more = new QToolButton(this);
	more->setProperty("class", "icon-gear");
	more->setToolTip(QTStr("JCStream.Buttons.Change"));
	more->setMinimumHeight(button->minimumHeight());
	/* Not with setMenu, because it draws an arrow over the icon. */
	connect(more, &QToolButton::clicked, this,
		[this, more]() { menu->popup(more->mapToGlobal(QPoint(0, more->height()))); });

	layout->addWidget(button, 1);
	layout->addWidget(more);
}

void SceneButton::SetText(const QString &text)
{
	if (card) {
		card->setText(text);
		return;
	}
	button->setText(QString(text).replace("&", "&&"));
	/* The panel grows for a normal name, but not for a very long one. */
	button->setMinimumWidth(std::min(button->sizeHint().width(), maxTextWidth));
}

void SceneButton::SetHelp(const QString &text)
{
	(card ? static_cast<QWidget *>(card) : button)->setToolTip(text);
}

void SceneButton::SetOnAir(bool onAir)
{
	if (card) {
		card->SetState(onAir ? Card::State::OnAir : Card::State::Idle);
	} else {
		button->setChecked(onAir);
	}
}

void SceneButton::SetScene(const QString &uuid)
{
	if (card) {
		card->SetScene(uuid);
	}
}

void SceneButton::SetDetail(const QString &text)
{
	if (card) {
		card->SetDetail(text);
	}
}

void SceneButton::SetKey(int key)
{
	if (card) {
		card->SetKey(key);
	}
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
