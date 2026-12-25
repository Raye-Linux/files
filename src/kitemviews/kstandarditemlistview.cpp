/*
 * SPDX-FileCopyrightText: 2012 Peter Penz <peter.penz19@gmail.com>
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include <QApplication>

#include "kstandarditemlistview.h"

#include "kstandarditemlistwidget.h"
#include "ui/tokens.h" // Raye

#include <KIconLoader>

#include <QPixmapCache>

KStandardItemListView::KStandardItemListView(QGraphicsWidget *parent)
    : KItemListView(parent)
    , m_itemLayout(DetailsLayout)
{
    setAcceptDrops(true);
    setScrollOrientation(Qt::Vertical);
    setVisibleRoles({"text"});
    // Raye: no stripes; Windows shows rows on one surface (explorer spec 1.5).
    setAlternateBackgrounds(false);
    // Raye: dark mode brings other icons, often after the other colours. What
    // was drawn in between is forgotten; the items then ask for theirs again.
    connect(KIconLoader::global(), &KIconLoader::iconLoaderSettingsChanged, this, [] {
        QPixmapCache::clear();
    });
}

KStandardItemListView::~KStandardItemListView()
{
}

void KStandardItemListView::setItemLayout(ItemLayout layout)
{
    if (m_itemLayout == layout) {
        return;
    }

    beginTransaction();

    const ItemLayout previous = m_itemLayout;
    m_itemLayout = layout;

    // keep the leading padding option unchanged here
    setHighlightEntireRow(itemLayoutHighlightEntireRow(layout));
    setSupportsItemExpanding(itemLayoutSupportsItemExpanding(layout));
    // Raye: Small icons flow in rows; List keeps Dolphin's columns.
    setScrollOrientation(layout == CompactLayout && !m_rayeFlowRows ? Qt::Horizontal : Qt::Vertical);

    onItemLayoutChanged(layout, previous);

    endTransaction();
}

KStandardItemListView::ItemLayout KStandardItemListView::itemLayout() const
{
    return m_itemLayout;
}

void KStandardItemListView::setRayeMetrics(int rowHeight, int cellWidth, bool flowRows)
{
    if (rowHeight == m_rayeRowHeight && cellWidth == m_rayeCellWidth && flowRows == m_rayeFlowRows) {
        return;
    }
    beginTransaction();
    m_rayeRowHeight = qMax(0, rowHeight);
    m_rayeCellWidth = qMax(0, cellWidth);
    m_rayeFlowRows = flowRows;
    setScrollOrientation(m_itemLayout == CompactLayout && !m_rayeFlowRows ? Qt::Horizontal : Qt::Vertical);
    reapplyItemSize();
    endTransaction();
}

int KStandardItemListView::rayeRowHeight() const
{
    return m_rayeRowHeight;
}

int KStandardItemListView::rayeCellWidth() const
{
    return m_rayeCellWidth;
}

bool KStandardItemListView::rayeFlowRows() const
{
    return m_rayeFlowRows;
}

QSizeF KStandardItemListView::adjustedItemSize(const QSizeF &requested) const
{
    QSizeF size = requested;
    if (m_rayeRowHeight > 0 && (m_itemLayout == DetailsLayout || m_itemLayout == CompactLayout) && size.height() > 0) {
        size.setHeight(qMax<qreal>(size.height(), m_rayeRowHeight));
    }
    if (m_rayeCellWidth > 0 && m_itemLayout != DetailsLayout && size.width() > 0) {
        size.setWidth(m_rayeCellWidth);
    }
    return size;
}

KItemListWidgetCreatorBase *KStandardItemListView::defaultWidgetCreator() const
{
    return new KItemListWidgetCreator<KStandardItemListWidget>();
}

KItemListGroupHeaderCreatorBase *KStandardItemListView::defaultGroupHeaderCreator() const
{
    return new KItemListGroupHeaderCreator<KStandardItemListGroupHeader>();
}

void KStandardItemListView::initializeItemListWidget(KItemListWidget *item)
{
    KStandardItemListWidget *standardItemListWidget = qobject_cast<KStandardItemListWidget *>(item);
    Q_ASSERT(standardItemListWidget);

    switch (itemLayout()) {
    case IconsLayout:
        standardItemListWidget->setLayout(KStandardItemListWidget::IconsLayout);
        break;
    case CompactLayout:
        standardItemListWidget->setLayout(KStandardItemListWidget::CompactLayout);
        break;
    case DetailsLayout:
        standardItemListWidget->setLayout(KStandardItemListWidget::DetailsLayout);
        break;
    default:
        Q_ASSERT(false);
        break;
    }

    standardItemListWidget->setHighlightEntireRow(highlightEntireRow());
    standardItemListWidget->setSupportsItemExpanding(supportsItemExpanding());
}

bool KStandardItemListView::itemSizeHintUpdateRequired(const QSet<QByteArray> &changedRoles) const
{
    // The only thing that can modify the item's size hint is the amount of space
    // needed to display the text for the visible roles.
    // Even if the icons have a different size they are always aligned within
    // the area defined by KItemStyleOption.iconSize and hence result in no
    // change of the item-size.
    const auto roles = visibleRoles();
    for (const QByteArray &role : roles) {
        if (changedRoles.contains(role)) {
            return true;
        }
    }
    return false;
}

bool KStandardItemListView::itemLayoutHighlightEntireRow(ItemLayout layout) const
{
    return layout == DetailsLayout;
}

bool KStandardItemListView::itemLayoutSupportsItemExpanding(ItemLayout layout) const
{
    return layout == DetailsLayout;
}

qreal KStandardItemListView::scrollSingleStep() const
{
    // Raye: one notch is the Windows step, about 100 px at 3 lines, whatever
    // the font. Details moves by the number of whole rows closest to it.
    const int lines = qMax(1, QApplication::wheelScrollLines());
    const qreal rowHeight = m_rayeRowHeight > 0 ? m_rayeRowHeight : itemSize().height();
    if (itemLayout() == DetailsLayout && rowHeight > 0) {
        const int rows = qMax(1, qRound(qreal(lines * Raye::Ui::Metrics::wheelLine) / rowHeight));
        return rows * rowHeight / lines;
    }
    return Raye::Ui::Metrics::wheelLine;
}

void KStandardItemListView::onItemLayoutChanged(ItemLayout current, ItemLayout previous)
{
    Q_UNUSED(current)
    Q_UNUSED(previous)
    updateLayoutOfVisibleItems();
}

void KStandardItemListView::onScrollOrientationChanged(Qt::Orientation current, Qt::Orientation previous)
{
    Q_UNUSED(current)
    Q_UNUSED(previous)
    updateLayoutOfVisibleItems();
}

void KStandardItemListView::onSupportsItemExpandingChanged(bool supportsExpanding)
{
    Q_UNUSED(supportsExpanding)
    updateLayoutOfVisibleItems();
}

void KStandardItemListView::polishEvent()
{
    switch (m_itemLayout) {
    case IconsLayout:
        applyDefaultStyleOption(style()->pixelMetric(QStyle::PM_LargeIconSize), 2, 4, 8);
        break;
    case CompactLayout:
        applyDefaultStyleOption(style()->pixelMetric(QStyle::PM_SmallIconSize), 2, 8, 0);
        break;
    case DetailsLayout:
        applyDefaultStyleOption(style()->pixelMetric(QStyle::PM_SmallIconSize), 2, 0, 0);
        break;
    default:
        Q_ASSERT(false);
        break;
    }

    QGraphicsWidget::polishEvent();
}

void KStandardItemListView::applyDefaultStyleOption(int iconSize, int padding, int horizontalMargin, int verticalMargin)
{
    KItemListStyleOption option = styleOption();

    if (option.iconSize < 0) {
        option.iconSize = iconSize;
    }
    if (option.padding < 0) {
        option.padding = padding;
    }
    if (option.horizontalMargin < 0) {
        option.horizontalMargin = horizontalMargin;
    }
    if (option.verticalMargin < 0) {
        option.verticalMargin = verticalMargin;
    }

    setStyleOption(option);
}

void KStandardItemListView::updateLayoutOfVisibleItems()
{
    if (model()) {
        const auto widgets = visibleItemListWidgets();
        for (KItemListWidget *widget : widgets) {
            initializeItemListWidget(widget);
        }
    }
}

#include "moc_kstandarditemlistview.cpp"
