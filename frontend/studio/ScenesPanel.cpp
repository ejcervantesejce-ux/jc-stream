#include "ScenesPanel.hpp"
#include "Card.hpp"
#include "Look.hpp"

#include <worship/SceneButtons.hpp>

#include <OBSApp.hpp>

#include <qt-wrappers.hpp>

#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

#include "moc_ScenesPanel.cpp"

namespace JCStream {

ScenesPanel::ScenesPanel(QWidget *parent) : QWidget(parent)
{
	auto add = Look::IconButton(this, "plus", QTStr("AddScene"));
	connect(add, &QPushButton::clicked, this, &ScenesPanel::AddRequested);

	auto header = new QHBoxLayout;
	header->addWidget(Look::Label(this, "title", QTStr("JCStream.Studio.Scenes")));
	header->addStretch();
	header->addWidget(add);

	auto content = new QWidget(this);
	list = new QVBoxLayout(content);
	list->setContentsMargins(0, 0, 4, 0);
	list->setSpacing(3);
	list->addStretch();

	auto scroll = new QScrollArea(this);
	scroll->setWidgetResizable(true);
	scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	scroll->setWidget(content);

	auto layout = new QVBoxLayout(this);
	layout->setContentsMargins(0, 0, 0, 0);
	layout->setSpacing(4);
	layout->addLayout(header);
	layout->addWidget(scroll, 1);
}

void ScenesPanel::Rebuild()
{
	for (const auto &[uuid, card] : cards) {
		card->hide();
		/* The change may come from the menu of the card. */
		card->deleteLater();
	}
	cards.clear();

	obs_frontend_source_list scenes = {};
	obs_frontend_get_scenes(&scenes);
	for (size_t i = 0; i < scenes.sources.num; i++) {
		obs_source_t *scene = scenes.sources.array[i];
		const QString uuid = QT_UTF8(obs_source_get_uuid(scene));
		const QString name = QT_UTF8(obs_source_get_name(scene));
		const QString label = SceneButtons::Label(scene);
		auto card = new Card(list->parentWidget(), Card::Shape::Row);
		card->setText(label.isEmpty() ? name : label);
		card->setToolTip(name);
		card->SetScene(uuid);
		connect(card, &Card::clicked, this, [uuid]() {
			OBSSourceAutoRelease scene = obs_get_source_by_uuid(QT_TO_UTF8(uuid));
			if (scene) {
				obs_frontend_set_current_preview_scene(scene);
			}
		});
		connect(card, &Card::MenuRequested, this, [this, uuid]() {
			OBSSourceAutoRelease scene = obs_get_source_by_uuid(QT_TO_UTF8(uuid));
			if (scene) {
				emit MenuRequested(QT_UTF8(obs_source_get_name(scene)));
			}
		});
		list->insertWidget(list->count() - 1, card);
		cards[uuid] = card;
	}
	obs_frontend_source_list_free(&scenes);
	UpdateCurrent();
}

void ScenesPanel::UpdateCurrent()
{
	OBSSourceAutoRelease program = obs_frontend_get_current_scene();
	OBSSourceAutoRelease preview = obs_frontend_get_current_preview_scene();
	const QString onAir = program ? QT_UTF8(obs_source_get_uuid(program)) : QString();
	const QString next = preview ? QT_UTF8(obs_source_get_uuid(preview)) : QString();
	for (const auto &[uuid, card] : cards) {
		card->SetState(uuid == onAir  ? Card::State::OnAir
			       : uuid == next ? Card::State::Preview
					      : Card::State::Idle);
	}
}

} // namespace JCStream
