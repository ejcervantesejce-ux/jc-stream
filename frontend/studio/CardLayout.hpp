#pragma once

#include <QLayout>

#include <vector>

namespace JCStream {

/** Rows of cards with the same width, as many in each row as fit. */
class CardLayout : public QLayout {
	Q_OBJECT

	std::vector<QLayoutItem *> items;
	int cardWidth;
	int fewestColumns;

	int Arrange(const QRect &rect, bool apply) const;

public:
	/**
	 * @param cardWidth the least that a card can measure
	 * @param fewestColumns so that the cards do not get too big when there are few
	 */
	CardLayout(QWidget *parent, int cardWidth, int fewestColumns);
	~CardLayout() override;

	void addItem(QLayoutItem *item) override { items.push_back(item); }
	int count() const override { return (int)items.size(); }
	QLayoutItem *itemAt(int index) const override;
	QLayoutItem *takeAt(int index) override;
	Qt::Orientations expandingDirections() const override { return Qt::Horizontal; }
	bool hasHeightForWidth() const override { return true; }
	int heightForWidth(int width) const override { return Arrange(QRect(0, 0, width, 0), false); }
	QSize sizeHint() const override { return minimumSize(); }
	QSize minimumSize() const override { return QSize(cardWidth, 40); }
	void setGeometry(const QRect &rect) override;
};

} // namespace JCStream
