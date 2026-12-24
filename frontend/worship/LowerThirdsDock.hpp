#pragma once

#include "LowerThirds.hpp"

#include <QWidget>

#include <map>

class QLabel;
class QPushButton;
class QVBoxLayout;

namespace JCStream {

/** One button for each lower third: a click shows it, another one takes it off. */
class LowerThirdsDock : public QWidget {
	Q_OBJECT

	LowerThirds lowerThirds;

	QLabel *help;
	QVBoxLayout *rows;
	std::map<QString, QPushButton *> buttons;

	void UpdateList();
	void UpdateShown();
	void Toggle(const QString &id);
	void Edit(const QString &id);
	void Remove(const QString &id);

public:
	explicit LowerThirdsDock(QWidget *parent);
};

} // namespace JCStream
