#pragma once

#include "MultistreamEngine.hpp"

#include <QDialog>

class QComboBox;
class QSpinBox;

namespace JCStream {

class QualityDialog : public QDialog {
	Q_OBJECT

	QComboBox *encoder;
	QComboBox *verticalSize;
	QSpinBox *horizontalKbps;
	QSpinBox *verticalKbps;
	QComboBox *audioKbps;

public:
	QualityDialog(QWidget *parent, const Quality &quality);

	Quality GetQuality() const;
};

} // namespace JCStream
