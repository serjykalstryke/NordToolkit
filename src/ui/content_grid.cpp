#include "ui/content_grid.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "ui/button.h"
#include "ui/label.h"
#include "ui/theme.h"

namespace nord::ui {

ContentGrid::ContentGrid(
    int maximumColumns,
    double minimumCellWidth,
    double maximumItemWidth)
    : m_maximumColumns(std::max(1, maximumColumns)),
      m_minimumCellWidth(std::max(1., minimumCellWidth)),
      m_maximumItemWidth(std::max(0., maximumItemWidth))
{
}

ContentGrid::Measurement ContentGrid::measure(
    double width) const
{
    Measurement result;
    std::vector<View*> visible;

    for (const auto& child : children()) {
        if (child->isVisible())
            visible.push_back(child.get());
    }

    if (visible.empty() || width <= 0.)
        return result;

    const double gap = Theme::current().smallSpacing;

    const int columns = std::max(
        1,
        std::min({
            m_maximumColumns,
            static_cast<int>(visible.size()),
            static_cast<int>(std::floor(
                (width + gap) /
                (m_minimumCellWidth + gap)))
        }));

    const double cellWidth =
        (width - gap * (columns - 1)) / columns;

    const double itemWidth =
        m_maximumItemWidth > 0.
            ? std::min(cellWidth, m_maximumItemWidth)
            : cellWidth;

    double y = 0.;
    double rowHeight = 0.;

    for (size_t i = 0; i < visible.size(); ++i) {
        auto* view = visible[i];

        const int column = static_cast<int>(
            i % columns);

        const double x =
            column * (cellWidth + gap)
            + (cellWidth - itemWidth) / 2.;

        const auto& hints = view->layoutHints();

        const double height = std::max(
            0.,
            hints.preferredHeight >= 0.
                ? hints.preferredHeight
                : view->heightForWidth(itemWidth));

        result.items.push_back({
            view,
            {x, y, itemWidth, height}
        });

        rowHeight = std::max(rowHeight, height);

        if (column == columns - 1 ||
            i + 1 == visible.size()) {

            y += rowHeight;

            if (i + 1 < visible.size())
                y += gap;

            rowHeight = 0.;
        }
    }

    result.height = y;
    return result;
}

SizeF ContentGrid::sizeHint() const
{
    int visible = 0;

    for (const auto& child : children()) {
        if (child->isVisible())
            ++visible;
    }

    if (!visible)
        return {};

    const int columns =
        std::min(visible, m_maximumColumns);

    const double gap =
        Theme::current().smallSpacing;

    const double width =
        columns * m_minimumCellWidth
        + (columns - 1) * gap;

    return {width, heightForWidth(width)};
}

double ContentGrid::heightForWidth(
    double width) const
{
    return measure(width).height;
}

void ContentGrid::layout()
{
    const auto result =
        measure(localRect().width);

    for (const auto& item : result.items)
        item.view->setGeometry(item.bounds);
}

ContentSection::ContentSection(
    std::string title,
    int maximumColumns,
    double minimumCellWidth,
    double maximumItemWidth,
    bool showViewAll)
{
    const auto& theme = Theme::current();

    setSpacing(theme.smallSpacing);

    auto* header = addChild<Row>();
    header->setSpacing(theme.smallSpacing);
    header->setLayoutHints({.fillWidth = true});

    auto* label =
        header->addChild<Label>(std::move(title));

    label->setWeight(600);
    label->setFontSize(theme.fontSize() * 1.10);

    header->addStretch();

    if (showViewAll) {
        auto* action = header->addChild<Button>(
            "View all \u203a");

        action->setLayoutHints({
            .preferredHeight = 24.
        });

        action->onClicked = [this] {
            if (auto callback = onViewAll)
                callback();
        };
    }

    m_grid = addChild<ContentGrid>(
        maximumColumns,
        minimumCellWidth,
        maximumItemWidth);

    m_grid->setLayoutHints({.fillWidth = true});
}

} // namespace nord::ui
