#pragma once

#include "ui/layout.h"

namespace nord::ui {

class SplitView : public View
{
public:
    SplitView();

    Column* leadingPane() const { return m_leading; }
    Column* contentPane() const { return m_content; }

    // Fixed window controls, independent of either pane.
    Row* topLeadingControls() const { return m_topControls; }


    void setLeadingWidth(double width);
    double leadingWidth() const { return m_width; }

    void setCollapsed(bool collapsed);
    bool isCollapsed() const { return m_collapsed; }

    double leadingWidthFor(double available) const;

    static constexpr double dividerWidth = 8.;

    SizeF sizeHint() const override;

protected:
    void layout() override;

private:
    class Divider;

    Column* m_leading;
    Column* m_content;
    Divider* m_divider;
    Row* m_topControls;

    double m_width = 180.;
    bool m_collapsed = false;
};

} // namespace nord::ui
