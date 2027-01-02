#include "CardLayout.hpp"

#include <QWidget>

#include <algorithm>

#include "moc_CardLayout.cpp"

namespace JCStream {

namespace {
constexpr int gap = 10;
/** Room for the frame that is drawn around the card on air. */
constexpr int edge = 2;
} // namespace

CardLayout::CardLayout(QWidget *parent, int cardWidth_, int fewestColumns_)
	: QLayout(parent),
	  cardWidth(cardWidth_),
	  fewestColumns(fewestColumns_)
{
	setContentsMargins(edge, edge, edge, edge);
}

CardLayout::~CardLayout()
{
	for (QLayoutItem *item : items) {
		delete item;
	}
}

QLayoutItem *CardLayout::itemAt(int index) const
{
	return index >= 0 && index < (int)items.size() ? items[index] : nullptr;
}

QLayoutItem *CardLayout::takeAt(int index)
{
	QLayoutItem *item = itemAt(index);
	if (item) {
		items.erase(items.begin() + index);
	}
	return item;
}

int CardLayout::Arrange(const QRect &rect, bool apply) const
{
	const QRect area = rect.marginsRemoved(contentsMargins());
	const int columns = std::max((area.width() + gap) / (cardWidth + gap), 1);
	const int shared = columns < fewestColumns ? columns : std::max(fewestColumns, std::min(columns, count()));
	const int width = (area.width() - gap * (shared - 1)) / shared;

	int index = 0;
	int y = area.top();
	int rowHeight = 0;
	for (QLayoutItem *item : items) {
		if (item->isEmpty()) {
			continue;
		}
		const int column = index++ % shared;
		if (column == 0 && index > 1) {
			y += rowHeight + gap;
			rowHeight = 0;
		}
		const int height = item->hasHeightForWidth() ? item->heightForWidth(width) : item->sizeHint().height();
		if (apply) {
			item->setGeometry(QRect(area.left() + column * (width + gap), y, width, height));
		}
		rowHeight = std::max(rowHeight, height);
	}
	return y + rowHeight - rect.top() + contentsMargins().bottom();
}

void CardLayout::setGeometry(const QRect &rect)
{
	QLayout::setGeometry(rect);
	Arrange(rect, true);
}

} // namespace JCStream
