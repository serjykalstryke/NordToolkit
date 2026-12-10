#pragma once

#include <functional>
#include <string>
#include <vector>

#include "ui/layout.h"

namespace nord::ui {

class ContentGrid : public View
{
public:
    explicit ContentGrid(
        int maximumColumns = 6,
        double minimumCellWidth = 68.,
        double maximumItemWidth = 0.);

    SizeF sizeHint() const override;
    double heightForWidth(double width) const override;

protected:
    void layout() override;

private:
    struct Placement {
        View* view;
        RectF bounds;
    };

    struct Measurement {
        std::vector<Placement> items;
        double height = 0.;
    };

    Measurement measure(double width) const;

    int m_maximumColumns;
    double m_minimumCellWidth;
    double m_maximumItemWidth;
};

class ContentSection : public Column
{
public:
    explicit ContentSection(
        std::string title,
        int maximumColumns,
        double minimumCellWidth,
        double maximumItemWidth = 0.,
        bool showViewAll = false);

    ContentGrid* grid() const { return m_grid; }

    std::function<void()> onViewAll;

private:
    ContentGrid* m_grid = nullptr;
};

} // namespace nord::ui
