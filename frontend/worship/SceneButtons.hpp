#pragma once

#include "ReadyScene.hpp"

#include <obs-frontend-api.h>
#include <obs.hpp>

#include <QObject>

#include <map>
#include <optional>
#include <vector>

namespace JCStream {

/**
 * The scenes of the current collection that have a button in the panel of the
 * service, besides the four moments. They can be ready-made cards or any other.
 *
 * A card is a scene with a picture that this program draws, one for each
 * format. What the person wrote is in the private settings of the picture. The
 * label of the button is in the ones of the scene, so it can repeat a name.
 */
class SceneButtons : public QObject {
	Q_OBJECT

public:
	struct Item {
		OBSSource scene;
		/** The source with the picture, only for the ready-made ones. */
		OBSSource card;
		QString label;

		QString Uuid() const { return QString::fromUtf8(obs_source_get_uuid(scene)); }
	};

private:
	static void FrontendEvent(enum obs_frontend_event event, void *data);
	/** Draws what is missing and updates the vertical versions. */
	void ResetCards();
	static void SourceRenamed(void *data, calldata_t *);

	OBSSignal renamed;
	/** By the id of the card, to avoid loading the pictures again with each change. */
	std::map<QString, OBSSource> verticalCards;
	bool adding = false;

	bool Redraw(obs_source_t *card, const ReadyScene &scene);

public:
	explicit SceneButtons(QObject *parent = nullptr);
	~SceneButtons();

	std::vector<Item> List() const;
	/** By the id of the scene, because keeping the scene would stop it from closing. */
	static std::optional<Item> Find(const QString &uuid);
	/** All the scenes, with the moments of the service first. */
	static std::vector<Item> Everything();
	/** Whether there is no room for the frame of the overlays: a card, the verse or the countdown. */
	static bool FillsScreen(obs_source_t *scene);
	/** Scenes that have no button. */
	std::vector<Item> Available() const;

	/** The text of the button of any scene, or an empty one if nobody has changed it. */
	static QString Label(obs_source_t *scene);
	/** An empty text brings back the original one. */
	void SetLabel(obs_source_t *scene, const QString &label);
	/** The scene stays in the list of scenes. */
	void SetInPanel(obs_source_t *scene, bool inPanel);

	/** With the texts in the language of the program, and the logo of the person. */
	static ReadyScene FromDesign(const ReadySceneDesign &design);

	void Add(const std::vector<const ReadySceneDesign *> &designs);
	static ReadyScene Read(const Item &item);
	/** Returns false if the picture could not be saved. */
	bool Update(const Item &item, const ReadyScene &scene);
	/** Puts the logo in all the scenes, and in the ones that are added later. */
	bool SetLogoForAll(const ReadyScene &from);
	static void Show(obs_source_t *scene);

signals:
	void ListChanged();
	void CurrentChanged();
};

} // namespace JCStream
