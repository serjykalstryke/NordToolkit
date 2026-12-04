#include <cstdlib>
// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "ui/data_grid.h"
#include "ui/tree_view.h"
#include "ui/data_grid_records.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "base/event_loop.h"
#include "ui/animation.h"
#include "ui/application.h"
#include "ui/button.h"
#include "ui/menu.h"
#include "ui/check_box.h"
#include "ui/combo_box.h"
#include "ui/dialog_window.h"
#include "ui/file_chooser.h"
#include "ui/icon.h"
#include "ui/keys.h"
#include "ui/label.h"
#include "ui/layout.h"
#include "ui/progress_bar.h"
#include "ui/scroll_view.h"
#include "ui/segmented_control.h"
#include "ui/slider.h"
#include "ui/search_field.h"
#include "ui/rotary_knob.h"
#include "ui/switch.h"
#include "ui/text_area.h"
#include "ui/text_field.h"
#include "ui/theme.h"
#include "ui/color_provider.h"
#include "ui/nord_appearance.h"
#include "ui/softglass_palette.h"
#include "ui/softglass_material.h"
#include "ui/painter.h"
#include "ui/window.h"
#include "ui/window_controls.h"
#include "ui/window_perimeter.h"
#include "ui/header_button.h"
#include "ui/sidebar.h"
#include "ui/split_view.h"
#include "ui/floating_canvas.h"

using namespace nord::ui;

// A fixed frame time, so captures show animations at one phase.
static constexpr uint64_t kCaptureFrameNs = 1000000000;

static Label* heading(Column* column, const std::string& text)
{
    Label* label = column->addChild<Label>(text);
    label->setWeight(600);
    return label;
}

static Row* row(Column* column)
{
    Row* row = column->addChild<Row>();
    row->setSpacing(Theme::current().largeSpacing);
    row->setLayoutHints({.fillWidth = true});
    return row;
}

namespace {

// Every control of the toolkit on one page, for looking at and for pixel
// regression captures.

class MaterialHousing : public View
{
public:
    void setMargins(const Margins& margins)
    {
        m_margins = margins;
        requestLayout();
    }

    void setSpacing(double spacing)
    {
        m_spacing = spacing;
        requestLayout();
    }

    SizeF sizeHint() const override
    {
        const double width =
            6 * 88. + 5 * m_spacing +
            m_margins.horizontal();

        return {width, heightForWidth(width)};
    }

    double heightForWidth(double width) const override
    {
        if (children().empty())
            return m_margins.vertical();

        const auto metrics = measure(width);

        const int rows =
            (int(children().size()) +
             metrics.columns - 1) / metrics.columns;

        return m_margins.vertical() +
            rows * metrics.rowHeight +
            (rows - 1) * m_spacing;
    }

private:
    struct Metrics
    {
        int columns;
        double cellWidth;
        double rowHeight;
    };

    Margins m_margins = Margins::all(16);
    double m_spacing = 16.;

    Metrics measure(double width) const
    {
        const double available = std::max(
            0., width - m_margins.horizontal());

        int columns = 1;

        // Reflow before the samples become too narrow.
        for (int candidate : {6, 3, 2, 1}) {
            if (available >=
                candidate * 72. +
                (candidate - 1) * m_spacing) {
                columns = candidate;
                break;
            }
        }

        const double cellWidth = std::clamp(
            (available -
             (columns - 1) * m_spacing) / columns,
            0., 88.);

        double rowHeight = 0.;

        for (const auto& child : children())
            rowHeight = std::max(
                rowHeight,
                child->heightForWidth(cellWidth));

        return {columns, cellWidth, rowHeight};
    }

protected:
    void layout() override
    {
        const auto metrics = measure(localRect().width);

        const double usedWidth =
            metrics.columns * metrics.cellWidth +
            (metrics.columns - 1) * m_spacing;

        const double left = std::max(
            m_margins.left,
            (localRect().width - usedWidth) / 2);

        int i = 0;

        for (const auto& child : children()) {
            const int column = i % metrics.columns;
            const int row = i / metrics.columns;

            child->setGeometry({
                left + column *
                    (metrics.cellWidth + m_spacing),
                m_margins.top + row *
                    (metrics.rowHeight + m_spacing),
                metrics.cellWidth,
                metrics.rowHeight
            });

            ++i;
        }
    }

    void paint(Painter& painter) override
    {
        const auto& theme = Theme::current();

        const auto roles = softGlassColors(
            theme.palette.value_or(
                SoftGlassPalette::Boreal),
            theme.darkMode);

        const auto rect = localRect();

        paintSoftGlassMaterial(
            painter, rect, 18,
            SoftGlassMaterial::Toolbar, theme);

        if (!theme.reduceTransparency) {
            painter.fillRoundedRect(
                rect, 18,
                LinearGradient::vertical(
                    rect,
                    roles.pigment.withAlpha(.32),
                    roles.pigment.withAlpha(.12)));
        }

        painter.strokeRoundedRect(
            rect, 18, roles.rim.withAlpha(.35));
    }
};

class MaterialSample : public View
{
public:
    explicit MaterialSample(
        SoftGlassMaterial material, bool focused = false)
        : m_material(material), m_focused(focused)
    {
        m_glyph = addChild<Label>("B");
        m_glyph->setFontSize(36);
        m_glyph->setWeight(600);
        m_glyph->setTextAlignment(
            Label::TextAlignment::Center);
        m_glyph->setVerticallyCentered(true);
        m_glyph->setRecessed(true);
        m_glyph->setFadesWhenDisabled(false);
    }

    SizeF sizeHint() const override
    {
        return {88, 76};
    }

protected:
    void layout() override
    {
        m_glyph->setGeometry(localRect());

        const auto& theme = Theme::current();

        const auto roles = softGlassColors(
            theme.palette.value_or(SoftGlassPalette::Boreal),
            theme.darkMode);

        if (m_material == SoftGlassMaterial::Engaged)
            m_glyph->setColor(roles.engraved);
        else if (m_material == SoftGlassMaterial::Disabled) {
            m_glyph->setColor(theme.disabledText);
            m_glyph->setRecessed(false);
        } else
            m_glyph->setColor(theme.text);
    }

    void paint(Painter& painter) override
    {
        const auto& theme = Theme::current();

        paintSoftGlassMaterial(
            painter, localRect(), 16,
            m_material, theme);

        if (m_focused)
            paintSoftGlassFocus(
                painter, localRect(), 16, theme);
    }

private:
    Label* m_glyph = nullptr;
    SoftGlassMaterial m_material;
    bool m_focused;
};

class Gallery
{
public:
    explicit Gallery(Window& window);

    std::unique_ptr<View> takeRoot() { return std::move(m_root); }
    // The header and the whole page, unscrolled.
    double contentHeight(double width) const;

private:
    Window& m_window;
    ButtonGroup m_group;
    Animation m_motion;
    std::unique_ptr<ConfirmDialog> m_confirm;
    std::unique_ptr<DialogWindow> m_details;
    std::unique_ptr<FileChooser> m_fileChooser;
    std::unique_ptr<View> m_root;
    Sidebar* m_header = nullptr;
    SplitView* m_split = nullptr;
    Column* m_page = nullptr;
};

} // namespace

class GallerySplitView final : public SplitView
{
public:
    void setSidebar(Sidebar* sidebar)
    {
        m_sidebar = sidebar;
    }

protected:
    void layout() override
    {
        SplitView::layout();

        auto* owner = window();

        if (!owner || !m_sidebar)
            return;

        const auto& theme = Theme::current();

        const bool available =
            theme.palette.has_value() &&
            !theme.reduceTransparency &&
            owner->backgroundGlassAvailable();

        m_sidebar->setBackdropAvailable(available);

        if (available != m_glassActive) {
            m_glassActive = available;

            if (available) {
                owner->setBackgroundColor(
                    Color::rgb(0x000000).withAlpha(0));

                owner->setTranslucentSubpixelText(false);
            } else {
                owner->setBackgroundGlass(std::nullopt);
                owner->setBackgroundColor(std::nullopt);
                owner->setTranslucentSubpixelText(true);

                m_lastGlass.reset();
                m_lastBounds.reset();
            }
        }

        if (!available)
            return;

        const auto roles = softGlassColors(
            *theme.palette, theme.darkMode);

        const char* frost =
            std::getenv("NORD_SIDEBAR_FROST");

        const bool extraFrost =
            !frost || std::string(frost) != "0";

        GlassMaterial glass;

        glass.blurSigma =
            extraFrost ? 24. : 18.;

        if (const char* value =
                std::getenv("NORD_SIDEBAR_BLUR_SIGMA")) {
            const double sigma = std::atof(value);

            if (sigma >= 8. && sigma <= 48.)
                glass.blurSigma = sigma;
        }

        if (const char* value =
                std::getenv("NORD_SIDEBAR_BLUR_SIGMA")) {
            const double sigma = std::atof(value);

            if (sigma >= 8. && sigma <= 48.)
                glass.blurSigma = sigma;
        }

        if (const char* value =
                std::getenv("NORD_SIDEBAR_BLUR_SIGMA")) {
            const double sigma = std::atof(value);

            if (sigma >= 8. && sigma <= 48.)
                glass.blurSigma = sigma;
        }
        glass.bevel = 8.;
        glass.depth = 10.;
        glass.displacement = 4.;
        glass.chroma = .01;
        glass.saturation =
            extraFrost ? .78 : .85;

        glass.tintRed = roles.navigation.r / 255.;
        glass.tintGreen = roles.navigation.g / 255.;
        glass.tintBlue = roles.navigation.b / 255.;

        glass.tintAlpha = .16;

        if (!m_lastGlass || *m_lastGlass != glass) {
            owner->setBackgroundGlass(glass);
            m_lastGlass = glass;
        }

        const auto bounds = localRect();

        if (!m_lastBounds || *m_lastBounds != bounds) {
            owner->setBackgroundBlur(bounds, 14.);
            m_lastBounds = bounds;
        }
    }

    void paint(Painter& painter) override
    {
        // Working surfaces are opaque even when the
        // surrounding window housing is translucent.
        painter.fillRect(
            contentPane()->geometry(),
            Theme::current().background);
    }

private:
    Sidebar* m_sidebar = nullptr;

    bool m_glassActive = false;

    std::optional<GlassMaterial> m_lastGlass;
    std::optional<RectF> m_lastBounds;
};

Gallery::Gallery(Window& window)
    : m_window(window)
    , m_motion(&window)
{
    auto root = std::make_unique<GallerySplitView>();

    m_split = root.get();

    m_window.setTopDragHeight(42);

    m_header =
        root->leadingPane()->addChild<Sidebar>();

    root->setSidebar(m_header);

    m_header->setLayoutHints({
        .fillWidth = true,
        .fillHeight = true
    });

    m_header->setMargins({12, 50, 12, 12});

    auto* controls = root->topLeadingControls();

    controls->addChild<WindowControls>();

    auto* collapse =
        controls->addChild<HeaderButton>("", 26);

    collapse->setGlyph("chevron-left", 16);
    collapse->setMovesWindow(false);
    collapse->setToolTip("Hide sidebar");

    m_header->addDestination("Controls", "folder");

    auto* toolkit =
        m_header->addGroup("Toolkit");

    toolkit->addDestination(
        "About", "info");

    auto* examples =
        toolkit->addGroup("Examples");

    examples->addDestination(
        "Navigation", "folder");

    examples->addDestination(
        "Floating tools", "folder");

    ScrollView* scroll =
        root->contentPane()->addChild<ScrollView>();

    scroll->setLayoutHints({
        .fillWidth = true,
        .fillHeight = true
    });

    Column* page = scroll->setContent<Column>();
    m_page = page;
    page->setMargins(Margins::all(24));
    page->setSpacing(14);


    if (Theme::current().palette) {
        heading(page, "SoftGlass Material Laboratory");

        auto* materials = page->addChild<MaterialHousing>();
        materials->setMargins(Margins::all(16));
        materials->setSpacing(16);

        const auto sample = [&](const char* name,
                                SoftGlassMaterial material,
                                bool focused = false) {
            Column* column = materials->addChild<Column>();
            column->setSpacing(6);
            auto* tile =
                column->addChild<MaterialSample>(
                    material, focused);

            tile->setLayoutHints({.fillWidth = true});

            auto* label = column->addChild<Label>(name);
            label->setLayoutHints({.fillWidth = true});
            label->setTextAlignment(
                Label::TextAlignment::Center);
        };

        sample("Resting", SoftGlassMaterial::Resin);
        sample("Hover", SoftGlassMaterial::Hovered);
        sample("Pressed", SoftGlassMaterial::Pressed);
        sample("Engaged", SoftGlassMaterial::Engaged);
        sample("Disabled", SoftGlassMaterial::Disabled);
        sample("Focus", SoftGlassMaterial::Resin, true);
    }

    heading(page, "Buttons");
    Row* buttons = row(page);
    buttons->addChild<Button>("Button");
    Button* disabled = buttons->addChild<Button>("Disabled");
    disabled->setEnabled(false);
    buttons->addChild<Button>("With a tool tip")->setToolTip("A tool tip over the button");

    heading(page, "Toggles");
    Row* toggles = row(page);
    toggles->addChild<Switch>("Switch")->setChecked(true);
    toggles->addChild<Switch>("Off");
    toggles->addChild<CheckBox>("Check box")->setChecked(true);
    toggles->addChild<CheckBox>("Unchecked");
    Row* radios = row(page);
    for (const char* text : {"First", "Second", "Third"}) {
        RadioButton* radio = radios->addChild<RadioButton>(text);
        radio->setGroup(&m_group);
    }
    static_cast<RadioButton*>(radios->children()[0].get())->setChecked(true);

    Row* unavailable = row(page);

    auto* disabledCheck =
        unavailable->addChild<CheckBox>("Disabled");
    disabledCheck->setEnabled(false);

    auto* disabledRadio =
        unavailable->addChild<RadioButton>("Disabled");
    disabledRadio->setChecked(true);
    disabledRadio->setEnabled(false);

    auto* disabledSwitch =
        unavailable->addChild<Switch>("Disabled");
    disabledSwitch->setEnabled(false);

    heading(page, "Values");
    Slider* slider = page->addChild<Slider>();
    slider->setValue(0.4);
    slider->setLayoutHints({.fillWidth = true});
    Slider* stepped = page->addChild<Slider>();
    stepped->setRange(0, 10);
    stepped->setStepSize(1);
    stepped->setStepped(true);
    stepped->setValue(6);
    stepped->setLayoutHints({.fillWidth = true});
    ProgressBar* progress = page->addChild<ProgressBar>();
    progress->setValue(0.65);
    progress->setLayoutHints({.fillWidth = true});
    heading(page, "Rotary controls");

    Row* dials = row(page);

    auto* knob = dials->addChild<RotaryKnob>();
    knob->setValue(slider->value());

    auto* minimum = dials->addChild<RotaryKnob>();
    minimum->setValue(0.);

    auto* maximum = dials->addChild<RotaryKnob>();
    maximum->setValue(1.);

    auto* unavailableKnob =
        dials->addChild<RotaryKnob>();

    unavailableKnob->setValue(.65);
    unavailableKnob->setEnabled(false);

    progress->setValue(slider->value());

    slider->onMoved = [progress, knob](double value) {
        progress->setValue(value);
        knob->setValue(value);
    };

    knob->onMoved = [progress, slider](double value) {
        progress->setValue(value);
        slider->setValue(value);
    };
    Row* busy = row(page);
    busy->addChild<BusyIndicator>();
    busy->addChild<Label>("Working");

    heading(page, "Choices");
    Row* choices = row(page);
    choices->addChild<SegmentedControl>(std::vector<std::string>{"Day", "Week", "Month"});
    choices->addChild<ComboBox>(std::vector<std::string>{"Automatic", "Light", "Dark"});
    TabBar* tabs = page->addChild<TabBar>(std::vector<std::string>{"General", "Display", "Sound"});
    tabs->setLayoutHints({.fillWidth = true});

    auto* disabledSegments =
        page->addChild<SegmentedControl>(
            std::vector<std::string>{
                "Day", "Week", "Month"
            });

    disabledSegments->setCurrentIndex(1);
    disabledSegments->setEnabled(false);

    heading(page, "Dewdrop surfaces");

    auto* search =
        page->addChild<SearchField>("Search documents");

    search->setLayoutHints({.fillWidth = true});

    auto* disabledField =
        page->addChild<TextField>("Unavailable input");

    disabledField->setEnabled(false);
    disabledField->setLayoutHints({.fillWidth = true});

    Row* drops = row(page);

    drops->addChild<ComboBox>(
        std::vector<std::string>{
            "Boreal", "Arctic", "Tundra"
        });

    auto* disabledDrop =
        drops->addChild<ComboBox>(
            std::vector<std::string>{
                "Unavailable", "Second option"
            });

    disabledDrop->setEnabled(false);

    heading(page, "Data Grid");

    {
        auto model = std::make_shared<SimpleDataGridModel>(
            std::vector<DataGridColumn>{
                {"process", "Process", 180, true},
                {"estimated", "Est. (min)", 110, true},
                {"actual", "Actual (min)", 120, true},
                {"complete", "Complete", 100, true},
                {"details", "Details", 140, false}
            });

        model->appendRow({
            {std::string("Ordering metal")},
            {30.0},
            {25.0},
            {true},
            {DataGridLink{"Open record", "ordering"}, false}
        });

        model->appendRow({
            {std::string("Cutting")},
            {45.0},
            {40.0},
            {true},
            {DataGridLink{"Open record", "cutting"}, false}
        });

        model->appendRow({
            {std::string("Bending")},
            {60.0},
            {48.0},
            {false},
            {DataGridLink{"Open record", "bending"}, false}
        });

        model->appendRow({
            {std::string("Welding")},
            {90.0},
            {std::monostate{}},
            {false},
            {DataGridLink{"Open record", "welding"}, false}
        });

        model->appendRow({
            {std::string("Powder coating")},
            {120.0},
            {std::monostate{}},
            {false},
            {DataGridLink{"Open record", "coating"}, false}
        });

        auto* grid = page->addChild<DataGrid>();

        grid->setModel(model);
        grid->setRowHeight(42);
        grid->setHeaderHeight(42);

        auto* feedback = page->addChild<Label>(
            "Select a cell or activate a linked record.");

        grid->onCellSelected =
            [feedback](DataGridIndex index) {
                feedback->setText(
                    "Selected row " +
                    std::to_string(index.row + 1) +
                    ", column " +
                    std::to_string(index.column + 1));
            };

        grid->onCellActivated =
            [feedback](DataGridIndex index) {
                feedback->setText(
                    "Activated row " +
                    std::to_string(index.row + 1) +
                    ", column " +
                    std::to_string(index.column + 1));
            };

        grid->onLinkActivated =
            [feedback](const DataGridLink& link) {
                feedback->setText(
                    "Linked record: " + link.target);
            };
    }

    heading(page, "Nested Data Grid");

    {
        auto navigator =
            std::make_shared<DataGridRecordNavigator>();

        const auto makeModel = [] {
            return std::make_shared<SimpleDataGridModel>(
                std::vector<DataGridColumn>{
                    {"operation", "Operation", 200, true},
                    {"estimated", "Est. (min)", 110, true,
                        DataGridAlignment::Right,
                        DataGridValueType::Number},
                    {"actual", "Actual (min)", 120, true,
                        DataGridAlignment::Right,
                        DataGridValueType::Number},
                    {"details", "Details", 140, false}
                });
        };

        auto metal = makeModel();

        metal->appendRow({
            {std::string("Ordering metal")},
            {30.}, {25.}, {std::monostate{}}
        });

        metal->appendRow({
            {std::string("Cutting")},
            {45.}, {40.},
            {DataGridLink{"Open record", "cutting"}}
        });

        metal->appendRow({
            {std::string("Bending")},
            {60.}, {48.}, {std::monostate{}}
        });

        metal->appendRow({
            {std::string("Welding")},
            {90.}, {std::monostate{}}, {std::monostate{}}
        });

        auto cutting = makeModel();

        cutting->appendRow({
            {std::string("Machine setup")},
            {10.}, {8.},
            {DataGridLink{"Open record", "setup"}}
        });

        cutting->appendRow({
            {std::string("Cut material")},
            {30.}, {28.}, {std::monostate{}}
        });

        cutting->appendRow({
            {std::string("Inspection")},
            {5.}, {4.}, {std::monostate{}}
        });

        auto setup = makeModel();

        setup->appendRow({
            {std::string("Load material")},
            {5.}, {4.}, {std::monostate{}}
        });

        setup->appendRow({
            {std::string("Configure machine")},
            {3.}, {2.}, {std::monostate{}}
        });

        setup->appendRow({
            {std::string("Test cut")},
            {2.}, {2.}, {std::monostate{}}
        });

        navigator->addRecord({
            "metal", "Metal shop", metal
        });

        navigator->addRecord({
            "cutting", "Cutting", cutting
        });

        navigator->addRecord({
            "setup", "Machine setup", setup
        });

        navigator->openRoot("metal");

        auto* navigation = page->addChild<Row>();
        navigation->setSpacing(8);

        auto* back = navigation->addChild<Button>("Back");
        auto* breadcrumb = navigation->addChild<Label>(
            "Metal shop");

        breadcrumb->setLayoutHints({.fillWidth = true});

        auto* grid = page->addChild<DataGrid>();
        grid->setLayoutHints({.fillWidth = true});
        grid->setRowHeight(42);
        grid->setHeaderHeight(42);

        const auto refresh = [
            navigator, grid, back, breadcrumb
        ] {
            const auto* record = navigator->current();

            if (!record)
                return;

            grid->setModel(record->model);

            std::string title;

            for (const auto& part :
                 navigator->breadcrumbTitles()) {
                if (!title.empty())
                    title += "  ›  ";

                title += part;
            }

            breadcrumb->setText(title);
            back->setEnabled(navigator->canGoBack());
        };

        grid->onLinkActivated = [
            navigator, refresh
        ](const DataGridLink& link) {
            if (navigator->open(link))
                refresh();
        };

        back->onClicked = [navigator, refresh] {
            if (navigator->goBack())
                refresh();
        };

        refresh();
    }

    heading(page, "Tree View");

    {
        auto model = std::make_shared<TreeModel>();

        model->addNode({
            "manufacturing", "Manufacturing", ""
        });

        model->addNode({
            "metal", "Metal shop", "manufacturing"
        });

        model->addNode({
            "ordering", "Material ordering", "metal"
        });

        model->addNode({
            "cutting", "Cutting", "metal"
        });

        model->addNode({
            "setup", "Machine setup", "cutting"
        });

        model->addNode({
            "inspection", "Inspection", "cutting"
        });

        model->addNode({
            "bending", "Bending", "metal"
        });

        model->addNode({
            "welding", "Welding", "metal"
        });

        model->addNode({
            "coating", "Powder coating", "metal"
        });

        model->addNode({
            "wood", "Wood shop", "manufacturing"
        });

        model->addNode({
            "wood-cutting", "Cutting", "wood"
        });

        model->addNode({
            "fiberglass", "Fiberglass shop",
            "manufacturing"
        });

        model->addNode({
            "molding", "Molding", "fiberglass"
        });

        model->addNode({
            "soft-goods", "Soft goods", "manufacturing"
        });

        auto* tree = page->addChild<TreeView>();

        tree->setLayoutHints({.fillWidth = true});
        tree->setModel(model);

        tree->setExpanded("manufacturing", true);
        tree->setExpanded("metal", true);
        tree->setExpanded("cutting", true);

        tree->setCurrentId("setup");

        auto* status = page->addChild<Label>(
            "Selected: Machine setup");

        tree->onNodeSelected = [model, status](
            const std::string& id) {

            const auto* node = model->node(id);

            status->setText(node
                ? "Selected: " + node->title
                : "No selection");
        };

        tree->onNodeActivated = [model, status](
            const std::string& id) {

            const auto* node = model->node(id);

            if (node)
                status->setText(
                    "Activated: " + node->title);
        };
    }

    heading(page, "Text");
    TextField* field = page->addChild<TextField>();
    field->setPlaceholder("Search");
    field->setLayoutHints({.fillWidth = true});
    TextArea* area = page->addChild<TextArea>("Notes that run on to a second line\nand a third");
    area->setPlaceholder("Notes");
    area->setPadding(Margins::all(12));
    area->setLayoutHints({.fillWidth = true});

    heading(page, "File Choosers");

    auto* fileButtons = row(page);
    auto* fileResult = page->addChild<Label>(
        "No file selected");

    const auto addFileChooser = [
        this, fileButtons, fileResult
    ](const char* name, FileChooser::Mode mode) {

        auto* button =
            fileButtons->addChild<Button>(name);

        button->onClicked = [
            this, fileResult, mode
        ] {
            if (m_fileChooser &&
                m_fileChooser->isOpen())
                return;

            m_fileChooser =
                std::make_unique<FileChooser>(&m_window);

            m_fileChooser->setMode(mode);

            if (mode != FileChooser::Mode::OpenFolder) {
                m_fileChooser->setFilters({
                    FileChooser::Filter::fromNameFilter(
                        "Text files (*.txt *.md)"),
                    FileChooser::Filter::fromNameFilter(
                        "All files (*)")
                });
            }

            if (mode == FileChooser::Mode::SaveFile)
                m_fileChooser->setCurrentFile(
                    "Untitled.txt");

            m_fileChooser->onAccepted = [
                fileResult
            ](const std::vector<std::string>& paths,
              const std::string&) {

                fileResult->setText(
                    std::to_string(paths.size()) +
                    " selected");

                for (const auto& path : paths)
                    std::fprintf(stderr,
                        "Selected: %s\\n", path.c_str());
            };

            m_fileChooser->onRejected = [
                fileResult
            ] {
                fileResult->setText(
                    "File selection canceled or unavailable");
            };

            m_fileChooser->open();
        };
    };

    addFileChooser(
        "Open file", FileChooser::Mode::OpenFile);
    addFileChooser(
        "Open multiple", FileChooser::Mode::OpenFiles);
    addFileChooser(
        "Open folder", FileChooser::Mode::OpenFolder);
    addFileChooser(
        "Save file", FileChooser::Mode::SaveFile);

    heading(page, "Dialogs");
    Row* dialogs = row(page);
    Button* confirmButton = dialogs->addChild<Button>("Confirm dialog");
    confirmButton->onClicked = [this] {
        m_confirm = std::make_unique<ConfirmDialog>(&m_window, "Move the file to the trash?",
                                                    "It can be put back from the trash later.");
        m_confirm->setConfirmText("Move to Trash");
        m_confirm->show();
    };
    Button* detailsButton = dialogs->addChild<Button>("Dialog window");
    detailsButton->onClicked = [this] {
        m_details = std::make_unique<DialogWindow>(&m_window, "Network details", 360);
        auto content = std::make_unique<Column>();
        content->setSpacing(8);
        for (const char* line : {"Address 192.168.1.20", "Gateway 192.168.1.1", "DNS 1.1.1.1"})
            content->addChild<Label>(line);
        m_details->setContentView(std::move(content));
        m_details->show();
    };


    // Contextual menu demonstration.
    heading(page, "Contextual menus");

    auto* menuRow = row(page);

    auto* menuButton =
        menuRow->addChild<Button>("Open menu");

    auto* menuResult =
        menuRow->addChild<Label>("Choose an action");

    auto contextMenu = std::make_shared<Menu>();

    const auto openItem = contextMenu->addItem(
        "Open document",
        [menuResult] {
            menuResult->setText("Open selected");
        },
        "Ctrl+O");

    contextMenu->setItemGlyph(openItem, "folder");

    contextMenu->addItem(
        "Save document",
        [menuResult] {
            menuResult->setText("Save selected");
        },
        "Ctrl+S");

    contextMenu->addSeparator();

    const auto checkedItem =
        contextMenu->addItem(
            "Word wrap",
            [menuResult] {
                menuResult->setText("Word wrap selected");
            });

    contextMenu->setItemChecked(checkedItem, true);

    auto* submenu =
        contextMenu->addSubmenu("Export as");

    submenu->addItem(
        "Plain text",
        [menuResult] {
            menuResult->setText("Plain text selected");
        });

    submenu->addItem(
        "Rich text",
        [menuResult] {
            menuResult->setText("Rich text selected");
        });

    const auto disabledItem =
        contextMenu->addItem("Unavailable", [] {});

    contextMenu->setItemEnabled(disabledItem, false);

    menuButton->onClicked = [menuButton, contextMenu] {
        contextMenu->popupFor(menuButton);
    };

    heading(page, "Layers");
    Row* layers = row(page);
    Button* animate = layers->addChild<Button>("Animate");
    // Slides, shrinks and fades as one texture, without repainting.
    Row* card = layers->addChild<Row>();
    card->setSpacing(Theme::current().mediumSpacing);
    card->addChild<ThemeIcon>("folder", 32);
    card->addChild<Label>("Moves as one texture");
    m_motion.setDuration(std::chrono::milliseconds(600));
    m_motion.setEasing(Animation::Easing::InOutCubic);
    m_motion.setLoops(2);
    m_motion.setAlternating(true);
    m_motion.onUpdate = [card](double value) {
        card->setTransform({{160 * value, 0}, 1 - 0.1 * value});
        card->setOpacity(1 - 0.4 * value);
    };
    animate->onClicked = [this] { m_motion.start(); };

    heading(page, "Icons");
    Row* glyphs = row(page);
    for (const char* name : {"check", "chevron-down", "chevron-right", "close", "search", "refresh",
                             "info", "lock", "folder", "network-wireless-connected-100"})
        glyphs->addChild<Icon>(name, 16);
    Row* themeIcons = row(page);
    for (const char* name : {"system-file-manager", "utilities-terminal", "preferences-system",
                             "folder", "folder-documents", "user-trash"})
        themeIcons->addChild<ThemeIcon>(name, 32);

    auto* about = root->contentPane()->addChild<Column>();

    about->setLayoutHints({
        .fillWidth = true,
        .fillHeight = true
    });

    about->setMargins(Margins::all(24));
    about->setSpacing(14);

    heading(about, "Nord Toolkit");

    auto* description = about->addChild<Label>(
        "A native application toolkit built around "
        "the Nord SoftGlass design language.");

    description->setWrap(true);
    description->setLayoutHints({.fillWidth = true});

    auto* navigation =
        root->contentPane()->addChild<Column>();

    navigation->setLayoutHints({
        .fillWidth = true,
        .fillHeight = true
    });

    navigation->setMargins(Margins::all(24));
    navigation->setSpacing(14);

    heading(navigation, "Hierarchical navigation");

    auto* explanation =
        navigation->addChild<Label>(
            "Expand and collapse navigation groups "
            "without interrupting the active content.");

    explanation->setWrap(true);
    explanation->setLayoutHints({.fillWidth = true});

    auto* canvas =
        root->contentPane()->addChild<FloatingCanvas>();

    canvas->setLayoutHints({
        .fillWidth = true,
        .fillHeight = true
    });

    auto* editor = canvas->content()->addChild<TextArea>();

    editor->setLayoutHints({
        .fillWidth = true,
        .fillHeight = true
    });

    editor->setPadding(Margins::all(24));

    std::string manuscript =
        "Chapter One\\n\\n";

    for (int i = 0; i < 20; ++i) {
        manuscript +=
            "The morning came slowly over the water. "
            "Beyond the harbor, the hills were still "
            "covered in a familiar mist.\\n\\n";
    }


    editor->setText(manuscript);

    editor->onCaretGeometryChanged = [editor, canvas] {
        if (!editor->hasFocus())
            return;

        auto caret = editor->caretRectangle();

        const auto position = canvas->mapFromWindow(
            editor->mapToWindow(caret.topLeft()));

        caret.x = position.x;
        caret.y = position.y;

        canvas->setProtectedRect(caret);
    };


    auto* tools =
        canvas->addCollapsiblePanel(
            FloatingAnchor::TopCenter,
            "Tools");

    auto* actions =
        tools->expandedContent()->addChild<Row>();
    actions->setSpacing(4.);

    auto* status =
        canvas->addPanel(FloatingAnchor::BottomRight);

    auto* statusText =
        status->addChild<Label>("Writing canvas");

    auto* toggle =
        actions->addChild<Button>("Status");

    toggle->onClicked = [status] {
        status->setRequestedVisible(
            !status->requestedVisible());
    };

    auto* position =
        actions->addChild<Button>("Move");

    position->onClicked = [tools] {
        tools->setAnchor(
            tools->anchor() == FloatingAnchor::TopCenter
                ? FloatingAnchor::BottomCenter
                : FloatingAnchor::TopCenter);
    };

    collapse->onClicked = [
        split = root.get(),
        collapse, page, about, navigation, canvas
    ] {
        const bool collapsed = !split->isCollapsed();

        split->setCollapsed(collapsed);

        collapse->setGlyph(
            collapsed ? "chevron-right"
                      : "chevron-left",
            16);

        collapse->setToolTip(
            collapsed ? "Show sidebar"
                      : "Hide sidebar");

        // Keep the gallery's first content clear of
        // the fixed window controls when collapsed.
        const Margins padding{
            24., collapsed ? 50. : 24., 24., 24.
        };

        page->setMargins(padding);
        about->setMargins(padding);
        navigation->setMargins(padding);

        canvas->setTopInset(
            collapsed ? 50. : 12.);
    };

    m_header->onCurrentChanged = [
        scroll, about, navigation, canvas
    ](int index) {
        scroll->setVisible(index == 0);
        about->setVisible(index == 1);
        navigation->setVisible(index == 2);
        canvas->setVisible(index == 3);
    };

    m_header->setCurrentIndex(0);

    m_root = std::move(root);
}

double Gallery::contentHeight(double width) const
{
    const double leading =
        m_split->leadingWidthFor(width);

    const double content = std::max(
        0., width - leading);

    return std::max(
        m_header->heightForWidth(leading),
        m_page->heightForWidth(content));
}

// Renders the gallery headless, light and dark, at the scales the desktop
// offers, into PNGs to compare before and after a change.
static int capture(const std::string& directory)
{
    constexpr double width = 760;
    const Theme original = Theme::current();
    const Theme light = ColorProvider::forMode(false).theme();
    const Theme dark = ColorProvider::forMode(true).theme();

    int failures = 0;
    for (const auto& [name, theme] : {
        std::pair{"light", light},
        std::pair{"dark", dark}
    }) {
        Theme::setCurrent(theme);
        for (const double scale : {1.0, 1.25, 1.5, 2.0}) {
            Window window;
            Gallery gallery(window);
            window.setScale(scale);
            window.setContentView(gallery.takeRoot());
            window.overlay()->addChild<WindowPerimeter>();
            // Measured in the window, at its scale.
            window.resize({width, std::ceil(gallery.contentHeight(width))});
            window.show();
            char file[64];
            snprintf(file, sizeof(file), "/gallery-%s-%g.png", name, scale);
            if (!window.grab(kCaptureFrameNs).savePng(directory + file)) {
                fprintf(stderr, "cutefish-toolkit-gallery: cannot write %s%s\n", directory.c_str(), file);
                ++failures;
            }
        }
    }
    Theme::setCurrent(original);
    return failures ? 1 : 0;
}

int main(int argc, char** argv)
{
    std::string captureDirectory;
    for (int i = 1; i < argc; ++i) {
        const std::string argument = argv[i];
        if (argument.starts_with("--capture="))
            captureDirectory = argument.substr(10);
    }
    Application application(
        argc, argv,
        captureDirectory.empty()
            ? Application::Platform::Automatic
            : Application::Platform::Headless);
    double quitAfter = 0;
    auto theme = loadNordAppearance();
    auto selectedTheme = builtinThemeId(theme);
    bool dark = theme.darkMode;

    for (const auto& argument : application.arguments()) {
        if (argument.starts_with("--quit-after="))
            quitAfter = std::stod(argument.substr(13));
        else if (argument == "--dark")
            dark = true;
        else if (argument == "--light")
            dark = false;
        else if (argument.starts_with("--palette=")) {
            if (const auto id =
                findBuiltinTheme(argument.substr(10)))
                selectedTheme = *id;
        }
    }

    Theme::setCurrent(
        applyBuiltinTheme(theme, selectedTheme, dark));

    if (!captureDirectory.empty())
        return capture(captureDirectory);

    Window window;
    window.setTitle("Nord Toolkit Gallery");
    window.resize({760, 720});
    window.addShortcut(ControlModifier, key::letter('q'), [&application] { application.quit(); });
    Gallery gallery(window);
    window.setContentView(gallery.takeRoot());
    window.overlay()->addChild<WindowPerimeter>();
    window.show();

    if (quitAfter > 0) {
        application.loop().startTimer(std::chrono::nanoseconds(int64_t(quitAfter * 1e9)), false,
                                      [&application] { application.quit(); });
    }
    return application.run();
}
