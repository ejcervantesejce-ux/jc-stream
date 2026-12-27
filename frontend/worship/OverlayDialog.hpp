#pragma once

#include "Overlay.hpp"

#include <QDialog>
#include <QTimer>

class QComboBox;
class QFormLayout;
class QLabel;
class QLineEdit;
class QSpinBox;

namespace JCStream {

class ColorButton;
class PictureField;

/** Both formats, over a neutral background. */
class OverlayPreview : public QWidget {
	Q_OBJECT

	QLabel *horizontal;
	QLabel *vertical;

public:
	explicit OverlayPreview(QWidget *parent);

	/** From bottom to top. */
	void Show(const std::vector<Overlay> &overlays, const OverlayStyle &style);
};

/** Changes the text of an overlay and how it is shown. */
class OverlayDialog : public QDialog {
	Q_OBJECT

	Overlay overlay;
	OverlayStyle style;
	QTimer previewTimer;

	QFormLayout *form;
	QLineEdit *label;
	QComboBox *shape;
	QLineEdit *title;
	QLineEdit *detail;
	PictureField *photo;
	QComboBox *place;
	QSpinBox *seconds;
	OverlayPreview *preview;

	void UpdateShape();
	void UpdatePreview();

public:
	OverlayDialog(QWidget *parent, const Overlay &overlay, const OverlayStyle &style);

	Overlay Get() const;
};

/** Changes the kit, the colors and the logo of all the overlays. */
class OverlayStyleDialog : public QDialog {
	Q_OBJECT

	QComboBox *kit;
	ColorButton *background;
	ColorButton *ornament;
	PictureField *logo;
	OverlayPreview *preview;

	void UseKitColors();
	void UpdatePreview();

public:
	OverlayStyleDialog(QWidget *parent, const OverlayStyle &style);

	OverlayStyle Get() const;
};

} // namespace JCStream
