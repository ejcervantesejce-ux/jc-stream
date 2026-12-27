#pragma once

#include "LowerThirds.hpp"

#include <QDialog>

class QComboBox;
class QLineEdit;
class QPushButton;
class QSpinBox;

namespace JCStream {

class LowerThirdDialog : public QDialog {
	Q_OBJECT

	LowerThird lowerThird;

	QLineEdit *name;
	QLineEdit *detail;
	QComboBox *style;
	QPushButton *color;
	QComboBox *place;
	QSpinBox *seconds;

	void ChooseColor();
	void UpdateColor();

public:
	LowerThirdDialog(QWidget *parent, const LowerThird &lowerThird);

	LowerThird Get() const;
};

} // namespace JCStream
