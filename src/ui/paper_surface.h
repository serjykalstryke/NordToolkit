#pragma once

#include "ui/layout.h"
#include "ui/theme.h"

namespace nord::ui {

enum class PaperStock {
    Manuscript,
    Office,
    Drawing
};

struct PaperStyle {
    PaperStock stock = PaperStock::Manuscript;

    std::optional<Color> color;

    double texture = 1.;
    double cornerRadius = 2.;
    double thickness = 1.5;

    bool shadow = true;
    bool edge = true;
};

void paintPaperSurface(
    Painter& painter,
    RectF rect,
    const PaperStyle& style = {},
    const Theme& theme = Theme::current());

class PaperSurface : public Column
{
public:
    explicit PaperSurface(PaperStyle style = {});

    void setPaperStyle(PaperStyle style);

    const PaperStyle& paperStyle() const
    {
        return m_style;
    }

    RectF visualRect() const override;

protected:
    void paint(Painter& painter) override;

private:
    PaperStyle m_style;
};

} // namespace nord::ui
