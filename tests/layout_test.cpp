// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include <gtest/gtest.h>

#include "test_views.h"
#include "ui/cell_layout.h"
#include "ui/label.h"
#include "ui/layout.h"
#include "ui/keys.h"
#include "ui/button.h"
#include "ui/scroll_view.h"
#include "ui/floating_canvas.h"
#include "ui/test_input.h"
#include "ui/window.h"

using namespace nord::ui;
using test::Box;

// A view whose size hint changes, counting its measurements and layouts.
class CountingView : public View
{
public:
    explicit CountingView(SizeF size)
        : m_size(size)
    {
    }

    // Without asking for layout, as a view should not.
    void setSizeQuietly(SizeF size) { m_size = size; }

    void setSize(SizeF size)
    {
        m_size = size;
        requestLayout();
    }

    SizeF sizeHint() const override
    {
        ++measurements;
        return m_size;
    }

    mutable int measurements = 0;
    int layouts = 0;

protected:
    void layout() override { ++layouts; }

private:
    SizeF m_size;
};

// Lays the content out at the given size by rendering it once.
template<typename T>
static T* host(Window& window, std::unique_ptr<T> content, SizeF size)
{
    T* view = content.get();
    window.resize(size);
    window.setContentView(std::move(content));
    window.show();
    window.grab();
    return view;
}

TEST(LayoutTest, ColumnStacksPreferredSizes)
{
    Window window;
    auto content = std::make_unique<Column>();
    content->setSpacing(5);
    content->setMargins(Margins::all(10));
    Box* first = content->addChild<Box>(SizeF{50, 10});
    Box* second = content->addChild<Box>(SizeF{60, 20});
    Box* third = content->addChild<Box>(SizeF{70, 30});
    Column* column = host(window, std::move(content), {200, 200});

    EXPECT_EQ(first->geometry(), (RectF{10, 10, 50, 10}));
    EXPECT_EQ(second->geometry(), (RectF{10, 25, 60, 20}));
    EXPECT_EQ(third->geometry(), (RectF{10, 50, 70, 30}));
    EXPECT_EQ(column->sizeHint(), (SizeF{90, 90}));
}

TEST(LayoutTest, ColumnSharesLeftoverByStretch)
{
    Window window;
    auto content = std::make_unique<Column>();
    Box* top = content->addChild<Box>(SizeF{10, 20});
    Box* one = content->addChild<Box>(SizeF{10, 0});
    one->setLayoutHints({.fillWidth = true, .fillHeight = true, .stretch = 1});
    Box* two = content->addChild<Box>(SizeF{10, 0});
    two->setLayoutHints({.fillHeight = true, .stretch = 2});
    host(window, std::move(content), {100, 110});

    EXPECT_EQ(top->geometry(), (RectF{0, 0, 10, 20}));
    EXPECT_EQ(one->geometry(), (RectF{0, 20, 100, 30}));
    EXPECT_EQ(two->geometry(), (RectF{0, 50, 10, 60}));
}

TEST(LayoutTest, RowCentresAcrossByDefault)
{
    Window window;
    auto content = std::make_unique<Row>();
    content->setSpacing(4);
    Box* small = content->addChild<Box>(SizeF{20, 10});
    Box* tall = content->addChild<Box>(SizeF{30, 30});
    View* stretch = content->addStretch();
    Box* end = content->addChild<Box>(SizeF{10, 10});
    end->setLayoutHints({.alignment = Alignment::End});
    host(window, std::move(content), {100, 50});

    EXPECT_EQ(small->geometry(), (RectF{0, 20, 20, 10}));
    EXPECT_EQ(tall->geometry(), (RectF{24, 10, 30, 30}));
    EXPECT_EQ(stretch->geometry().width, 100 - 20 - 30 - 10 - 3 * 4);
    EXPECT_EQ(end->geometry(), (RectF{90, 40, 10, 10}));
}

TEST(LayoutTest, HiddenChildrenTakeNoSpace)
{
    Window window;
    auto content = std::make_unique<Column>();
    content->setSpacing(10);
    content->addChild<Box>(SizeF{10, 10});
    Box* hidden = content->addChild<Box>(SizeF{10, 10});
    hidden->setVisible(false);
    Box* last = content->addChild<Box>(SizeF{10, 10});
    host(window, std::move(content), {100, 100});

    EXPECT_EQ(last->geometry().y, 20);
}

TEST(LayoutTest, GridSizesTracksByLargestChild)
{
    Window window;
    auto content = std::make_unique<Grid>(2);
    content->setColumnSpacing(10);
    content->setRowSpacing(5);
    Box* a = content->addChild<Box>(SizeF{40, 10});
    Box* b = content->addChild<Box>(SizeF{20, 20});
    b->setLayoutHints({.fillWidth = true});
    Box* c = content->addChild<Box>(SizeF{60, 30});
    Box* d = content->addChild<Box>(SizeF{10, 10});
    host(window, std::move(content), {200, 100});

    EXPECT_EQ(a->geometry(), (RectF{0, 5, 40, 10}));
    EXPECT_EQ(b->geometry(), (RectF{70, 0, 130, 20}));
    EXPECT_EQ(c->geometry(), (RectF{0, 25, 60, 30}));
    EXPECT_EQ(d->geometry(), (RectF{70, 35, 10, 10}));
}

TEST(LayoutTest, WrappedLabelGrowsWhenNarrow)
{
    Window window;
    auto content = std::make_unique<Column>();
    Label* label = content->addChild<Label>(
        "Several words that will not fit on one line once the column gets narrow");
    label->setWrap(true);
    label->setLayoutHints({.fillWidth = true});
    host(window, std::move(content), {600, 200});

    const double wide = label->heightForWidth(600);
    const double narrow = label->heightForWidth(120);
    EXPECT_GT(narrow, wide * 2);
    EXPECT_EQ(label->geometry().height, wide);
}

TEST(LayoutTest, DumpListsLogicalAndDeviceGeometry)
{
    Window window;
    window.setScale(1.5);
    auto content = std::make_unique<Column>();
    content->setName("content");
    content->setMargins(Margins::all(5));
    content->addChild<Box>(SizeF{11, 11})->setName("box");
    host(window, std::move(content), {21, 21});

    EXPECT_EQ(window.layoutDump(),
              "Column \"content\" logical 0 0 21 21 device 0 0 32 32\n"
              "  test::Box \"box\" logical 5 5 11 11 device 8 8 16 16\n");
}

TEST(LayoutTest, RequestLayoutLaysOutTheViewAndItsAncestorsOnly)
{
    Window window;
    auto content = std::make_unique<ColumnLayout>();
    auto* changing = content->addChild<RowLayout>()->addChild<CountingView>(SizeF{20, 10});
    auto* other = content->addChild<ColumnLayout>()->addChild<CountingView>(SizeF{30, 10});
    host(window, std::move(content), {100, 100});
    changing->layouts = 0;
    other->layouts = 0;
    other->measurements = 0;
    const PointF position = other->mapToWindow({});

    changing->setSize({40, 20});
    window.grab();

    EXPECT_EQ(changing->layouts, 1);
    EXPECT_EQ(changing->geometry().size(), (SizeF{40, 20}));
    // Its column moved but kept its size and measurements.
    EXPECT_NE(other->mapToWindow({}), position);
    EXPECT_EQ(other->layouts, 0);
    EXPECT_EQ(other->measurements, 0);
}

TEST(LayoutTest, ResizedViewsLayOutTheirChildren)
{
    Window window;
    auto content = std::make_unique<ColumnLayout>();
    auto* row = content->addChild<RowLayout>();
    row->setLayoutHints({.fillWidth = true});
    auto* filling = row->addChild<CountingView>(SizeF{10, 10});
    filling->setLayoutHints({.fillWidth = true});
    auto* fixed = content->addChild<CountingView>(SizeF{10, 10});
    host(window, std::move(content), {100, 100});
    filling->layouts = 0;
    fixed->layouts = 0;

    TestInput::configure(window, 150, 100, {});
    window.grab();

    EXPECT_EQ(filling->geometry().width, 150);
    EXPECT_EQ(filling->layouts, 1);
    EXPECT_EQ(fixed->layouts, 0);
}

TEST(LayoutTest, ParentPlacesAViewResizedOutsideAPass)
{
    Window window;
    auto content = std::make_unique<ColumnLayout>();
    auto* box = content->addChild<CountingView>(SizeF{20, 10});
    host(window, std::move(content), {100, 100});
    const RectF placed = box->geometry();

    box->setGeometry({0, 0, 50, 50});
    window.grab();

    EXPECT_EQ(box->geometry(), placed);
}

TEST(LayoutTest, ScaleChangeMeasuresEveryViewAgain)
{
    Window window;
    auto content = std::make_unique<ColumnLayout>();
    auto* box = content->addChild<ColumnLayout>()->addChild<CountingView>(SizeF{20, 10});
    host(window, std::move(content), {100, 100});
    box->measurements = 0;

    window.setScale(1.5);
    window.grab();

    EXPECT_GT(box->measurements, 0);
}

TEST(LayoutTest, MovedSubtreeMeasuresAgain)
{
    Window first;
    auto firstContent = std::make_unique<ColumnLayout>();
    auto* moving = firstContent->addChild<ColumnLayout>();
    auto* box = moving->addChild<CountingView>(SizeF{20, 10});
    ColumnLayout* firstRoot = host(first, std::move(firstContent), {100, 100});
    Window second;
    ColumnLayout* secondRoot = host(second, std::make_unique<ColumnLayout>(), {100, 100});
    box->measurements = 0;
    box->layouts = 0;

    secondRoot->addChild(firstRoot->takeChild(moving));
    second.grab();

    EXPECT_GT(box->measurements, 0);
    EXPECT_EQ(box->layouts, 1);
}

TEST(LayoutTest, VerifierReportsSizeHintsChangedWithoutLayout)
{
    Window window;
    auto content = std::make_unique<ColumnLayout>();
    auto* quiet = content->addChild<ColumnLayout>()->addChild<CountingView>(SizeF{20, 10});
    auto* other = content->addChild<CountingView>(SizeF{20, 10});
    host(window, std::move(content), {100, 100});
    const bool verified = TestInput::verifiesLayout();
    const int before = TestInput::layoutMismatches();
    TestInput::setVerifiesLayout(true);

    quiet->setSizeQuietly({40, 10});
    other->setSize({30, 10});
    window.grab();
    const int mismatches = TestInput::layoutMismatches() - before;
    TestInput::setVerifiesLayout(verified);

    EXPECT_GT(mismatches, 0);
}

TEST(LayoutTest, RaisedChildMovesToTheEndOfAFlow)
{
    Window window;
    auto content = std::make_unique<ColumnLayout>();
    auto* first = content->addChild<CountingView>(SizeF{20, 10});
    auto* second = content->addChild<CountingView>(SizeF{20, 10});
    ColumnLayout* column = host(window, std::move(content), {100, 100});
    ASSERT_LT(first->geometry().y, second->geometry().y);

    column->raiseChild(first);
    window.grab();

    EXPECT_GT(first->geometry().y, second->geometry().y);
}

// Places its child at an offset that the child sets from its own layout.
class OffsetParent : public View
{
public:
    double offset = 0;

protected:
    void layout() override
    {
        for (const auto& child : children())
            child->setGeometry({offset, 0, 10, 10});
    }
};

class OffsetChild : public View
{
protected:
    void layout() override
    {
        auto* parent = static_cast<OffsetParent*>(this->parent());
        if (parent->offset != 30) {
            parent->offset = 30;
            parent->requestLayout();
        }
    }
};

TEST(LayoutTest, ParentAskedFromAChildsLayoutLaysOutInTheSameFrame)
{
    Window window;
    auto content = std::make_unique<OffsetParent>();
    auto* child = content->addChild<OffsetChild>();
    host(window, std::move(content), {100, 100});

    EXPECT_EQ(child->geometry().x, 30);
}

// Asks its child for layout from its own, as a view filling its children does.
class FillingParent : public View
{
public:
    int layouts = 0;

protected:
    void layout() override
    {
        ++layouts;
        for (const auto& child : children()) {
            child->setGeometry(localRect());
            child->requestLayout();
        }
    }
};

TEST(LayoutTest, ChildrenAskedFromTheParentsLayoutLayOutInTheSamePass)
{
    Window window;
    auto content = std::make_unique<FillingParent>();
    auto* child = content->addChild<CountingView>(SizeF{10, 10});
    FillingParent* parent = host(window, std::move(content), {100, 100});
    parent->layouts = 0;
    child->layouts = 0;

    parent->requestLayout();
    window.grab();

    EXPECT_EQ(parent->layouts, 1);
    EXPECT_EQ(child->layouts, 1);
}

// Places a marker under the last view of its column, which the column
// places after this view's layout().
class FollowingParent : public View
{
public:
    FollowingParent()
    {
        column = addChild<ColumnLayout>();
        marker = addChild<CountingView>(SizeF{10, 2});
    }

    ColumnLayout* column;
    CountingView* marker;

protected:
    void layout() override { column->setGeometry(localRect()); }

    void childrenLaidOut() override
    {
        const View* last = column->children().back().get();
        marker->setGeometry({0, last->geometry().bottom(), 10, 2});
    }
};

TEST(LayoutTest, ChildrenLaidOutSeesTheirGeometry)
{
    Window window;
    auto content = std::make_unique<FollowingParent>();
    content->column->addChild<CountingView>(SizeF{20, 10});
    auto* growing = content->column->addChild<CountingView>(SizeF{20, 10});
    FollowingParent* parent = host(window, std::move(content), {100, 100});

    growing->setSize({20, 30});
    window.grab();

    EXPECT_EQ(parent->marker->geometry().y, growing->geometry().bottom());
}


TEST(LayoutTest, FlowWrapsControls)
{
    Window window;
    auto content = std::make_unique<FlowLayout>();

    content->setSpacing(5);
    content->setMargins(Margins::all(5));

    auto* a = content->addChild<Box>(SizeF{30, 30});
    auto* b = content->addChild<Box>(SizeF{30, 30});
    auto* c = content->addChild<Box>(SizeF{30, 30});
    auto* d = content->addChild<Box>(SizeF{30, 30});

    auto* flow = host(
        window, std::move(content), {110, 150});

    EXPECT_EQ(a->geometry(), (RectF{5, 5, 30, 30}));
    EXPECT_EQ(b->geometry(), (RectF{40, 5, 30, 30}));
    EXPECT_EQ(c->geometry(), (RectF{75, 5, 30, 30}));
    EXPECT_EQ(d->geometry(), (RectF{5, 40, 30, 30}));

    EXPECT_DOUBLE_EQ(
        flow->heightForWidth(110), 75.);
}

TEST(LayoutTest, FlowReflowsWhenResized)
{
    Window window;
    auto content = std::make_unique<FlowLayout>();

    content->setSpacing(5);

    auto* a = content->addChild<Box>(SizeF{30, 30});
    auto* b = content->addChild<Box>(SizeF{30, 30});
    auto* c = content->addChild<Box>(SizeF{30, 30});
    auto* d = content->addChild<Box>(SizeF{30, 30});

    auto* flow = host(
        window, std::move(content), {135, 150});

    EXPECT_EQ(d->geometry(), (RectF{105, 0, 30, 30}));

    TestInput::configure(window, 65, 150, {});
    window.grab();

    EXPECT_EQ(a->geometry(), (RectF{0, 0, 30, 30}));
    EXPECT_EQ(b->geometry(), (RectF{35, 0, 30, 30}));
    EXPECT_EQ(c->geometry(), (RectF{0, 35, 30, 30}));
    EXPECT_EQ(d->geometry(), (RectF{35, 35, 30, 30}));

    EXPECT_DOUBLE_EQ(
        flow->heightForWidth(65), 65.);

    TestInput::configure(window, 135, 150, {});
    window.grab();

    EXPECT_EQ(d->geometry(), (RectF{105, 0, 30, 30}));
}

TEST(LayoutTest, FlowAdaptsToAddedAndHiddenControls)
{
    Window window;
    auto content = std::make_unique<FlowLayout>();

    content->setSpacing(5);

    auto* a = content->addChild<Box>(SizeF{30, 30});
    auto* b = content->addChild<Box>(SizeF{30, 30});

    auto* flow = host(
        window, std::move(content), {65, 150});

    auto* c = flow->addChild<Box>(SizeF{30, 30});

    window.grab();

    EXPECT_EQ(c->geometry(), (RectF{0, 35, 30, 30}));

    b->setVisible(false);

    window.grab();

    EXPECT_EQ(a->geometry(), (RectF{0, 0, 30, 30}));
    EXPECT_EQ(c->geometry(), (RectF{35, 0, 30, 30}));

    EXPECT_DOUBLE_EQ(
        flow->heightForWidth(65), 30.);
}

TEST(LayoutTest, FlowSupportsMixedControlSizes)
{
    Window window;
    auto content = std::make_unique<FlowLayout>();

    content->setSpacing(5);

    auto* small =
        content->addChild<Box>(SizeF{30, 20});

    auto* wide =
        content->addChild<Box>(SizeF{100, 40});

    auto* next =
        content->addChild<Box>(SizeF{30, 30});

    host(window, std::move(content), {135, 150});

    EXPECT_EQ(small->geometry(),
              (RectF{0, 10, 30, 20}));

    EXPECT_EQ(wide->geometry(),
              (RectF{35, 0, 100, 40}));

    EXPECT_EQ(next->geometry(),
              (RectF{0, 45, 30, 30}));
}

TEST(LayoutTest, FlowSupportsFullWidthControls)
{
    Window window;
    auto content = std::make_unique<FlowLayout>();

    content->setSpacing(5);

    content->addChild<Box>(SizeF{30, 30});

    auto* field =
        content->addChild<Box>(SizeF{40, 20});

    field->setLayoutHints({.fillWidth = true});

    auto* next =
        content->addChild<Box>(SizeF{30, 30});

    host(window, std::move(content), {135, 150});

    EXPECT_EQ(field->geometry(),
              (RectF{0, 35, 135, 20}));

    EXPECT_EQ(next->geometry(),
              (RectF{0, 60, 30, 30}));
}

TEST(LayoutTest, FlowLimitsPreferredWidth)
{
    FlowLayout flow;

    flow.setSpacing(5);
    flow.setPreferredMaximumWidth(100);

    for (int i = 0; i < 12; ++i)
        flow.addChild<Box>(SizeF{30, 30});

    EXPECT_DOUBLE_EQ(
        flow.sizeHint().width, 100.);

    EXPECT_DOUBLE_EQ(
        flow.sizeHint().height, 135.);
}


TEST(LayoutTest, AdaptivePanelGrowsWithControls)
{
    Window window;

    auto content =
        std::make_unique<FloatingCanvas>();

    auto* panel = content->addCollapsiblePanel(
        FloatingAnchor::TopRight, "Tools");

    panel->enableAdaptiveContent(240., 300.);

    auto* group = panel->addControlGroup();

    group->addChild<Box>(SizeF{34, 32});

    host(window, std::move(content), {600, 500});

    const double initialWidth =
        panel->geometry().width;

    for (int i = 0; i < 4; ++i)
        group->addChild<Box>(SizeF{34, 32});

    window.grab();

    EXPECT_GT(
        panel->geometry().width,
        initialWidth);

    EXPECT_LE(
        panel->geometry().width, 240.);
}

TEST(LayoutTest, AdaptivePanelScrollsLongMenus)
{
    Window window;

    auto content =
        std::make_unique<FloatingCanvas>();

    auto* panel = content->addCollapsiblePanel(
        FloatingAnchor::TopRight, "Tools");

    panel->enableAdaptiveContent(220., 120.);

    auto* group = panel->addControlGroup();

    Box* last = nullptr;

    for (int i = 0; i < 40; ++i)
        last = group->addChild<Box>(
            SizeF{34, 32});

    host(window, std::move(content), {600, 500});

    auto* viewport =
        panel->contentViewport();

    ASSERT_NE(viewport, nullptr);

    EXPECT_FALSE(panel->isSuppressed());

    EXPECT_LE(
        panel->geometry().height, 120.);

    EXPECT_GT(
        viewport->contentSize().height,
        viewport->geometry().height);

    const auto before = last->mapToWindow({});

    viewport->setScrollPosition({0., 10000.});

    window.grab();

    EXPECT_GT(
        viewport->scrollPosition().y, 0.);

    EXPECT_LT(
        last->mapToWindow({}).y,
        before.y);

    EXPECT_LE(
        last->mapToWindow({}).y +
            last->geometry().height,
        viewport->mapToWindow({}).y +
            viewport->geometry().height + .01);
}

TEST(LayoutTest, AdaptivePanelKeepsGroupsSeparate)
{
    Window window;

    auto content =
        std::make_unique<FloatingCanvas>();

    auto* panel = content->addCollapsiblePanel(
        FloatingAnchor::TopRight, "Tools");

    panel->enableAdaptiveContent(240., 300.);

    auto* first = panel->addControlGroup();
    auto* second = panel->addControlGroup();

    for (int i = 0; i < 8; ++i)
        first->addChild<Box>(SizeF{34, 32});

    second->addChild<Box>(SizeF{100, 32});

    host(window, std::move(content), {600, 500});

    EXPECT_GE(
        second->geometry().y,
        first->geometry().bottom() + 5.);
}

TEST(LayoutTest, AdaptivePanelCanCollapseAndReopen)
{
    Window window;

    auto content =
        std::make_unique<FloatingCanvas>();

    auto* panel = content->addCollapsiblePanel(
        FloatingAnchor::TopRight, "Tools");

    auto* group = panel->addControlGroup();

    for (int i = 0; i < 20; ++i)
        group->addChild<Box>(SizeF{34, 32});

    host(window, std::move(content), {600, 500});

    const auto expanded =
        panel->geometry().size();

    panel->setCollapsed(true);

    window.grab();

    EXPECT_TRUE(panel->isCollapsed());

    EXPECT_LT(
        panel->geometry().height,
        expanded.height);

    panel->setCollapsed(false);

    window.grab();

    EXPECT_FALSE(panel->isCollapsed());

    EXPECT_EQ(
        panel->geometry().size(),
        expanded);

    EXPECT_EQ(group->children().size(), 20u);
}


TEST(LayoutTest, AdaptivePanelFitsNarrowWindow)
{
    Window window;

    auto content =
        std::make_unique<FloatingCanvas>();

    auto* panel = content->addCollapsiblePanel(
        FloatingAnchor::TopRight, "Tools");

    auto* group = panel->addControlGroup();

    for (int i = 0; i < 18; ++i)
        group->addChild<Box>(SizeF{34, 32});

    host(window, std::move(content), {600, 500});

    const double wide =
        panel->geometry().width;

    TestInput::configure(window, 200, 300, {});
    window.grab();

    EXPECT_FALSE(panel->isCollapsed());
    EXPECT_FALSE(panel->isSuppressed());

    EXPECT_LT(
        panel->geometry().width, wide);

    EXPECT_LE(
        panel->geometry().right(), 188.);

    for (const auto& child : group->children())
        EXPECT_GE(child->geometry().width, 34.);

    TestInput::configure(window, 600, 500, {});
    window.grab();

    EXPECT_DOUBLE_EQ(
        panel->geometry().width, wide);
}

TEST(LayoutTest, AdaptivePanelFitsShortWindow)
{
    Window window;

    auto content =
        std::make_unique<FloatingCanvas>();

    auto* panel = content->addCollapsiblePanel(
        FloatingAnchor::TopRight, "Tools");

    auto* group = panel->addControlGroup();

    for (int i = 0; i < 80; ++i)
        group->addChild<Box>(SizeF{34, 32});

    host(window, std::move(content), {600, 180});

    EXPECT_FALSE(panel->isCollapsed());
    EXPECT_FALSE(panel->isSuppressed());

    EXPECT_LE(
        panel->geometry().height, 156.);

    auto* viewport =
        panel->contentViewport();

    EXPECT_GT(
        viewport->contentSize().height,
        viewport->geometry().height);

    viewport->setScrollPosition({0., 100000.});

    window.grab();

    EXPECT_GT(
        viewport->scrollPosition().y, 0.);
}

TEST(LayoutTest, AdaptivePanelAvoidsProtectedRegion)
{
    Window window;

    auto content =
        std::make_unique<FloatingCanvas>();

    content->setProtectedRect(
        RectF{0., 0., 350., 500.});

    auto* panel = content->addCollapsiblePanel(
        FloatingAnchor::TopRight, "Tools");

    auto* group = panel->addControlGroup();

    for (int i = 0; i < 30; ++i)
        group->addChild<Box>(SizeF{34, 32});

    host(window, std::move(content), {600, 500});

    EXPECT_FALSE(panel->isCollapsed());
    EXPECT_FALSE(panel->isSuppressed());

    EXPECT_GE(
        panel->geometry().x, 362.);

    EXPECT_LE(
        panel->geometry().right(), 588.);
}

TEST(LayoutTest, AdaptivePanelCollapsesWhenTooNarrow)
{
    Window window;

    auto content =
        std::make_unique<FloatingCanvas>();

    auto* panel = content->addCollapsiblePanel(
        FloatingAnchor::TopRight, "Tools");

    auto* group = panel->addControlGroup();

    auto* control =
        group->addChild<Box>(SizeF{180, 32});

    host(window, std::move(content), {600, 300});

    EXPECT_FALSE(panel->isCollapsed());

    TestInput::configure(window, 150, 300, {});
    window.grab();

    EXPECT_TRUE(panel->isCollapsed());
    EXPECT_FALSE(panel->isSuppressed());

    TestInput::configure(window, 600, 300, {});
    window.grab();

    panel->setCollapsed(false);

    window.grab();

    EXPECT_FALSE(panel->isCollapsed());
    EXPECT_FALSE(panel->isSuppressed());

    EXPECT_DOUBLE_EQ(
        control->geometry().width, 180.);
}

TEST(LayoutTest, AdaptivePanelsDoNotOverlap)
{
    Window window;

    auto content =
        std::make_unique<FloatingCanvas>();

    auto* first = content->addCollapsiblePanel(
        FloatingAnchor::TopRight, "First");

    auto* second = content->addCollapsiblePanel(
        FloatingAnchor::TopRight, "Second");

    first->enableAdaptiveContent(220., 300.);
    second->enableAdaptiveContent(220., 300.);

    auto* firstGroup = first->addControlGroup();
    auto* secondGroup = second->addControlGroup();

    for (int i = 0; i < 40; ++i) {
        firstGroup->addChild<Box>(SizeF{34, 32});
        secondGroup->addChild<Box>(SizeF{34, 32});
    }

    host(window, std::move(content), {600, 220});

    EXPECT_FALSE(first->isCollapsed());
    EXPECT_FALSE(second->isCollapsed());

    EXPECT_FALSE(first->isSuppressed());
    EXPECT_FALSE(second->isSuppressed());

    const auto a = first->geometry();
    const auto b = second->geometry();

    EXPECT_TRUE(
        a.right() <= b.x ||
        b.right() <= a.x ||
        a.bottom() <= b.y ||
        b.bottom() <= a.y);
}


TEST(LayoutTest, AdaptivePanelRevealsKeyboardFocus)
{
    Window window;

    auto content =
        std::make_unique<FloatingCanvas>();

    auto* panel = content->addCollapsiblePanel(
        FloatingAnchor::TopRight, "Tools");

    panel->enableAdaptiveContent(240., 120.);

    auto* group = panel->addControlGroup();

    std::vector<Button*> buttons;

    for (int i = 0; i < 20; ++i) {
        auto* button = group->addChild<Button>(
            "Control " + std::to_string(i));

        button->setLayoutHints({
            .preferredWidth = 140.,
            .preferredHeight = 32.
        });

        buttons.push_back(button);
    }

    host(window, std::move(content), {600, 500});

    auto* viewport = panel->contentViewport();

    ASSERT_TRUE(viewport->revealsFocusedChild());

    buttons.front()->setFocus(
        FocusReason::Keyboard);

    EXPECT_DOUBLE_EQ(
        viewport->scrollPosition().y, 0.);

    buttons.back()->setFocus(
        FocusReason::Keyboard);

    window.grab();

    EXPECT_GT(
        viewport->scrollPosition().y, 0.);

    EXPECT_EQ(
        window.focusView(), buttons.back());

    const auto position =
        buttons.back()->mapToWindow({});

    const auto viewportPosition =
        viewport->mapToWindow({});

    EXPECT_GE(
        position.y, viewportPosition.y);

    EXPECT_LE(
        position.y +
            buttons.back()->geometry().height,
        viewportPosition.y +
            viewport->geometry().height + .01);

    // Move backwards through the control group.

    TestInput::typeKey(
        window, key::Tab, ShiftModifier);

    window.grab();

    EXPECT_EQ(
        window.focusView(),
        buttons[buttons.size() - 2]);

    // Tab forwards again.

    TestInput::typeKey(window, key::Tab);

    window.grab();

    EXPECT_EQ(
        window.focusView(), buttons.back());

    // Returning to the first control reveals
    // the beginning of the menu.

    buttons.front()->setFocus(
        FocusReason::Keyboard);

    window.grab();

    EXPECT_DOUBLE_EQ(
        viewport->scrollPosition().y, 0.);
}

TEST(LayoutTest, ScrollFocusBehaviorIsOptIn)
{
    Window window;

    auto content =
        std::make_unique<ScrollView>();

    auto* column = content->setContent<Column>();

    Button* last = nullptr;

    for (int i = 0; i < 20; ++i) {
        last = column->addChild<Button>(
            "Control " + std::to_string(i));
    }

    auto* viewport = host(
        window, std::move(content), {240, 120});

    EXPECT_FALSE(
        viewport->revealsFocusedChild());

    last->setFocus(FocusReason::Keyboard);

    window.grab();

    EXPECT_DOUBLE_EQ(
        viewport->scrollPosition().y, 0.);

    viewport->setRevealFocusedChild(true);

    column->children().front()->setFocus(
        FocusReason::Keyboard);

    last->setFocus(FocusReason::Keyboard);

    window.grab();

    EXPECT_GT(
        viewport->scrollPosition().y, 0.);
}


TEST(LayoutTest, VerticalCommandsKeepCompactWidth)
{
    FlowLayout flow;

    flow.setPreferredMaximumWidth(320.);

    for (int i = 0; i < 20; ++i) {
        auto* item = flow.addChild<Box>(
            SizeF{140., 32.});

        item->setLayoutHints({
            .fillWidth = true
        });
    }

    EXPECT_DOUBLE_EQ(
        flow.sizeHint().width, 140.);
}

TEST(LayoutTest, AdaptivePanelUsesFullContentWidth)
{
    Window window;

    auto content =
        std::make_unique<FloatingCanvas>();

    auto* panel = content->addCollapsiblePanel(
        FloatingAnchor::TopRight, "Format");

    panel->enableAdaptiveContent(320., 420.);

    auto* group = panel->addControlGroup();

    std::vector<Box*> controls;

    for (int i = 0; i < 6; ++i)
        controls.push_back(
            group->addChild<Box>(
                SizeF{34., 32.}));

    host(window, std::move(content), {600, 500});

    ASSERT_FALSE(panel->isSuppressed());

    // All six controls fit on the same row.

    for (auto* control : controls) {
        EXPECT_DOUBLE_EQ(
            control->geometry().y,
            controls.front()->geometry().y);

        EXPECT_DOUBLE_EQ(
            control->geometry().width, 34.);
    }

    // A narrower window causes natural reflow.

    TestInput::configure(window, 200, 500, {});
    window.grab();

    ASSERT_FALSE(panel->isCollapsed());

    EXPECT_GT(
        controls.back()->geometry().y,
        controls.front()->geometry().y);
}

TEST(LayoutTest, AdaptiveHeaderStaysAboveViewport)
{
    Window window;

    auto content =
        std::make_unique<FloatingCanvas>();

    auto* panel = content->addCollapsiblePanel(
        FloatingAnchor::TopRight, "Format");

    panel->enableAdaptiveContent(240., 150.);

    auto* group = panel->addControlGroup();

    for (int i = 0; i < 40; ++i)
        group->addChild<Box>(SizeF{34., 32.});

    host(window, std::move(content), {600, 500});

    auto* viewport =
        panel->contentViewport();

    const auto position =
        viewport->mapToWindow({});

    EXPECT_GT(
        position.y,
        panel->mapToWindow({}).y + 20.);

    viewport->setScrollPosition({0., 10000.});

    window.grab();

    EXPECT_GT(viewport->scrollPosition().y, 0.);

    EXPECT_EQ(
        viewport->mapToWindow({}),
        position);
}
