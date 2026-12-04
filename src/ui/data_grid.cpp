// SPDX-License-Identifier: BSD-3-Clause

#include "ui/data_grid.h"

#include <algorithm>
#include <cmath>
#include <charconv>
#include <string_view>
#include <sstream>
#include <utility>

#include "include/core/SkCanvas.h"
#include "include/core/SkRect.h"
#include "modules/skparagraph/include/Paragraph.h"
#include "modules/skparagraph/include/ParagraphBuilder.h"
#include "modules/skparagraph/include/ParagraphStyle.h"

#include "ui/application.h"
#include "ui/color_provider.h"
#include "ui/control_renderer.h"
#include "ui/keys.h"
#include "ui/painter.h"
#include "ui/scroll_view.h"
#include "ui/softglass_material.h"
#include "ui/softglass_palette.h"
#include "ui/text_context.h"
#include "ui/text_field.h"
#include "ui/theme.h"

namespace textlayout = skia::textlayout;

namespace nord::ui {

namespace {

std::string displayValue(const DataGridValue& value)
{
    if (const auto* text = std::get_if<std::string>(&value))
        return *text;

    if (const auto* number = std::get_if<double>(&value)) {
        std::ostringstream stream;
        stream << *number;
        return stream.str();
    }

    if (const auto* flag = std::get_if<bool>(&value))
        return *flag ? "✓" : "—";

    if (const auto* link = std::get_if<DataGridLink>(&value))
        return link->label + "  ›";

    return {};
}

DataGridValueType typeOf(const DataGridValue& value)
{
    if (std::holds_alternative<double>(value))
        return DataGridValueType::Number;

    if (std::holds_alternative<bool>(value))
        return DataGridValueType::Boolean;

    if (std::holds_alternative<std::string>(value))
        return DataGridValueType::Text;

    return DataGridValueType::Automatic;
}

std::string editValue(const DataGridValue& value)
{
    if (const auto* number = std::get_if<double>(&value)) {
        char buffer[128];

        const auto result = std::to_chars(
            buffer, buffer + sizeof(buffer), *number);

        if (result.ec == std::errc{})
            return std::string(buffer, result.ptr);
    }

    if (const auto* flag = std::get_if<bool>(&value))
        return *flag ? "true" : "false";

    return displayValue(value);
}

std::optional<DataGridValue> parseValue(
    const std::string& input,
    DataGridValueType type)
{
    if (type == DataGridValueType::Text ||
        type == DataGridValueType::Automatic)
        return DataGridValue{input};

    std::string_view text(input);

    constexpr std::string_view whitespace = " \t\r\n";

    const auto first = text.find_first_not_of(whitespace);

    if (first == std::string_view::npos)
        return DataGridValue{std::monostate{}};

    text = text.substr(
        first,
        text.find_last_not_of(whitespace) - first + 1);

    if (type == DataGridValueType::Number) {
        if (text.front() == '+') {
            text.remove_prefix(1);

            if (text.empty() || text.front() == '-')
                return std::nullopt;
        }

        double value = 0.;

        const auto result = std::from_chars(
            text.data(),
            text.data() + text.size(),
            value);

        if (result.ec != std::errc{} ||
            result.ptr != text.data() + text.size() ||
            !std::isfinite(value))
            return std::nullopt;

        return DataGridValue{value};
    }

    if (type == DataGridValueType::Boolean) {
        std::string normalized(text);

        for (auto& c : normalized) {
            if (c >= 'A' && c <= 'Z')
                c = char(c - 'A' + 'a');
        }

        if (normalized == "true" || normalized == "1")
            return DataGridValue{true};

        if (normalized == "false" || normalized == "0")
            return DataGridValue{false};
    }

    return std::nullopt;
}

void paintText(
    Painter& painter,
    const RectF& bounds,
    const std::string& text,
    Color color,
    int weight,
    DataGridAlignment alignment)
{
    if (text.empty() || bounds.width <= 0)
        return;

    const auto& context = Application::instance()->text();
    const auto style = context.style(0, weight, color, {});

    textlayout::ParagraphStyle paragraphStyle;
    paragraphStyle.setTextStyle(style);
    paragraphStyle.setMaxLines(1);
    paragraphStyle.setEllipsis(SkString("…"));
    paragraphStyle.setApplyRoundingHack(false);

    if (alignment == DataGridAlignment::Right)
        paragraphStyle.setTextAlign(
            textlayout::TextAlign::kRight);
    else if (alignment == DataGridAlignment::Center)
        paragraphStyle.setTextAlign(
            textlayout::TextAlign::kCenter);

    auto builder = textlayout::ParagraphBuilder::make(
        paragraphStyle,
        context.fontCollection(),
        context.unicode());

    builder->pushStyle(style);
    builder->addText(text.data(), text.size());
    builder->pop();

    auto paragraph = builder->Build();
    paragraph->layout(SkScalar(bounds.width));

    painter.save();
    painter.clip(bounds);

    auto* canvas = painter.canvas();
    const auto offset = painter.offset();
    const double scale = painter.scale();

    canvas->save();
    canvas->translate(
        SkScalar(offset.x * scale),
        SkScalar(offset.y * scale));
    canvas->scale(SkScalar(scale), SkScalar(scale));

    paragraph->paint(
        canvas,
        SkScalar(bounds.x),
        SkScalar(bounds.y +
            (bounds.height - paragraph->getHeight()) / 2));

    canvas->restore();
    painter.restore();
}

} // namespace

// Scrollable extent and pointer target. The grid paints only
// the visible content, keeping its header outside this viewport.
class DataGrid::Body final : public View
{
public:
    explicit Body(DataGrid* grid)
        : grid_(grid)
    {
    }

    SizeF sizeHint() const override
    {
        return {
            grid_->totalWidth(),
            grid_->rowHeight_ *
                double(grid_->model_
                    ? grid_->model_->rowCount() : 0)
        };
    }

    bool acceptsPointer() const override
    {
        return true;
    }

protected:
    void pointerPress(const PointerEvent& event) override
    {
        auto forwarded = event;

        forwarded.position = grid_->mapFromWindow(
            mapToWindow(event.position));

        grid_->pointerPress(forwarded);
    }

private:
    DataGrid* grid_;
};

class DataGrid::Editor final : public TextField
{
public:
    explicit Editor(DataGrid* grid)
        : grid_(grid)
    {
        setFrameVisible(false);
        setVisible(false);
    }

protected:
    bool keyPress(const KeyEvent& event) override
    {
        if (event.modifiers == NoModifier) {
            switch (event.key) {
            case key::Escape:
                grid_->cancelEdit();
                return true;

            case key::Return:
            case key::KeypadEnter:
                if (!preedit().empty())
                    return TextField::keyPress(event);

                grid_->commitEdit();
                return true;

            default:
                break;
            }
        }

        if ((event.key == key::Tab ||
             event.key == key::Backtab) &&
            !(event.modifiers & ~ShiftModifier)) {

            grid_->advanceEditor(
                event.key == key::Backtab ||
                (event.modifiers & ShiftModifier));

            return true;
        }

        return TextField::keyPress(event);
    }

    void focusOut() override
    {
        TextField::focusOut();

        if (grid_->isEditing())
            grid_->finishEdit(true, false);
    }

private:
    DataGrid* grid_;
};

DataGrid::DataGrid()
{
    setClipsChildren(true);

    scrollView_ = addChild<ScrollView>();
    scrollView_->setScrollDirections(true, true);
    scrollView_->setElastic(false);
    auto* body = scrollView_->setContent<Body>(this);

    editor_ = body->addChild<Editor>(this);

    scrollView_->onScrolled = [this] {
        requestPaint();
    };
}

void DataGrid::layout()
{
    const auto bounds = localRect();

    scrollView_->setGeometry({
        4.0,
        4.0 + headerHeight_,
        std::max(0.0, bounds.width - 8.0),
        std::max(0.0,
            bounds.height - headerHeight_ - 8.0)
    });

    positionEditor();
}

bool DataGrid::canEdit(DataGridIndex index) const
{
    if (!isEnabled() || !model_ ||
        index.row >= model_->rowCount() ||
        index.column >= model_->columnCount())
        return false;

    const auto column = model_->column(index.column);
    const auto cell = model_->cell(index.row, index.column);

    return column.editable &&
           cell.editable &&
           !std::holds_alternative<DataGridLink>(cell.value);
}

DataGridValueType DataGrid::valueType(
    DataGridIndex index) const
{
    const auto column = model_->column(index.column);

    if (column.valueType != DataGridValueType::Automatic)
        return column.valueType;

    const auto type = typeOf(
        model_->cell(index.row, index.column).value);

    if (type != DataGridValueType::Automatic)
        return type;

    // Empty cells inherit a homogeneous column's type.
    // Mixed or entirely empty columns default to text.
    auto inferred = DataGridValueType::Automatic;

    for (std::size_t r = 0; r < model_->rowCount(); ++r) {
        const auto candidate = typeOf(
            model_->cell(r, index.column).value);

        if (candidate == DataGridValueType::Automatic)
            continue;

        if (inferred != DataGridValueType::Automatic &&
            inferred != candidate)
            return DataGridValueType::Text;

        inferred = candidate;
    }

    return inferred == DataGridValueType::Automatic
        ? DataGridValueType::Text
        : inferred;
}

bool DataGrid::isEditing() const
{
    return editing_.has_value();
}

void DataGrid::positionEditor()
{
    if (!editing_ || !model_)
        return;

    auto rect = cellRect(*editing_);

    // Editor is inside the scrolling content.
    rect.x -= 4.;
    rect.y -= 4. + headerHeight_;

    editor_->setGeometry(
        rect.adjusted(2, 2, -2, -2));
}

bool DataGrid::beginEdit()
{
    if (editing_)
        return true;

    if (!current_ || !canEdit(*current_))
        return false;

    editing_ = current_;
    editingType_ = valueType(*editing_);

    const auto cell = model_->cell(
        editing_->row, editing_->column);

    const auto column = model_->column(editing_->column);

    editor_->setText(editValue(cell.value));

    editor_->setRightAligned(false);
    editor_->setHorizontallyCentered(false);

    if (column.alignment == DataGridAlignment::Right ||
        (column.alignment == DataGridAlignment::Automatic &&
         editingType_ == DataGridValueType::Number))
        editor_->setRightAligned(true);

    if (column.alignment == DataGridAlignment::Center ||
        (column.alignment == DataGridAlignment::Automatic &&
         editingType_ == DataGridValueType::Boolean))
        editor_->setHorizontallyCentered(true);

    positionEditor();

    auto rect = cellRect(*editing_);
    rect.x -= 4.;
    rect.y -= 4. + headerHeight_;

    scrollView_->ensureVisible(rect);

    editor_->setVisible(true);
    editor_->setFocus();
    editor_->selectAll();

    requestPaint();

    return true;
}

bool DataGrid::finishEdit(
    bool commit, bool restoreFocus)
{
    if (!editing_)
        return true;

    const auto index = *editing_;

    bool saved = false;

    if (commit && canEdit(index)) {
        const auto value = parseValue(
            editor_->text(), editingType_);

        if (value)
            saved = model_->setCell(
                index.row, index.column, *value);
    }

    if (commit && !saved && restoreFocus) {
        // Keep invalid input available for correction.
        editor_->selectAll();
        return false;
    }

    // Clear editing state before changing focus:
    // the TextField's focusOut handler may run again.
    editing_.reset();

    if (restoreFocus)
        setFocus();

    editor_->setVisible(false);

    requestPaint();

    if (saved && onCellEdited)
        onCellEdited(index);

    return !commit || saved;
}

bool DataGrid::commitEdit()
{
    return finishEdit(true, true);
}

void DataGrid::cancelEdit()
{
    if (editing_)
        finishEdit(false, editor_->hasFocus());
}

void DataGrid::advanceEditor(bool backwards)
{
    if (!editing_ || !model_)
        return;

    auto index = *editing_;

    if (!commitEdit())
        return;

    if (!model_)
        return;

    const auto rows = model_->rowCount();
    const auto columns = model_->columnCount();

    if (!rows || !columns ||
        index.row >= rows ||
        index.column >= columns)
        return;

    while (true) {
        if (backwards) {
            if (index.column > 0) {
                --index.column;
            } else {
                if (index.row == 0)
                    return;

                --index.row;
                index.column = columns - 1;
            }
        } else {
            ++index.column;

            if (index.column == columns) {
                index.column = 0;
                ++index.row;
            }

            if (index.row >= rows)
                return;
        }

        if (canEdit(index)) {
            setCurrentCell(index);
            beginEdit();
            return;
        }
    }
}

DataGrid::~DataGrid() = default;

void DataGrid::setModel(
    std::shared_ptr<DataGridModel> model)
{
    cancelEdit();
    model_ = std::move(model);
    current_.reset();
    scrollView_->setScrollPosition({});
    reload();
}

std::shared_ptr<DataGridModel> DataGrid::model() const
{
    return model_;
}

void DataGrid::reload()
{
    cancelEdit();
    if (current_ &&
        (!model_ ||
         current_->row >= model_->rowCount() ||
         current_->column >= model_->columnCount()))
        current_.reset();

    scrollView_->contentView()->requestLayout();
    scrollView_->requestLayout();

    requestLayout();
    requestPaint();
}

void DataGrid::setRowHeight(double height)
{
    if (!std::isfinite(height))
        return;

    rowHeight_ = std::max(24.0, height);
    reload();
}

void DataGrid::setHeaderHeight(double height)
{
    if (!std::isfinite(height))
        return;

    headerHeight_ = std::max(24.0, height);
    reload();
}

double DataGrid::columnWidth(std::size_t column) const
{
    const double width = model_->column(column).width;
    return std::isfinite(width)
        ? std::max(48.0, width)
        : 160.0;
}

double DataGrid::totalWidth() const
{
    double width = 0;

    if (model_) {
        for (std::size_t c = 0; c < model_->columnCount(); ++c)
            width += columnWidth(c);
    }

    return width;
}

SizeF DataGrid::sizeHint() const
{
    return {
        std::clamp(
            totalWidth() + 8.0,
            320.0, 760.0),
        headerHeight_ + rowHeight_ *
            double(model_
                ? std::min<std::size_t>(model_->rowCount(), 8)
                : 4)
            + 8.0
    };
}

RectF DataGrid::cellRect(DataGridIndex index) const
{
    double x = 4.0;

    for (std::size_t c = 0; c < index.column; ++c)
        x += columnWidth(c);

    return {
        x,
        4.0 + headerHeight_ + index.row * rowHeight_,
        columnWidth(index.column),
        rowHeight_
    };
}

std::optional<DataGridIndex> DataGrid::currentCell() const
{
    return current_;
}

void DataGrid::setCurrentCell(
    std::optional<DataGridIndex> index)
{
    if (index &&
        (!model_ ||
         index->row >= model_->rowCount() ||
         index->column >= model_->columnCount()))
        return;

    if (current_ == index)
        return;

    cancelEdit();
    current_ = index;

    if (current_) {
        auto rect = cellRect(*current_);

        rect.x -= 4.0;
        rect.y -= 4.0 + headerHeight_;

        scrollView_->ensureVisible(rect);
    }

    requestPaint();

    if (current_ && onCellSelected)
        onCellSelected(*current_);
}

std::optional<DataGridIndex> DataGrid::indexAt(
    PointF position) const
{
    if (!model_ || !localRect().contains(position))
        return std::nullopt;

    if (!scrollView_->geometry().contains(position))
        return std::nullopt;

    const auto offset = scrollView_->scrollPosition();

    position.x += offset.x;

    const double y =
        position.y - 4.0 - headerHeight_ + offset.y;

    if (y < 0 || position.x < 4.0)
        return std::nullopt;

    const auto row = std::size_t(y / rowHeight_);

    if (row >= model_->rowCount())
        return std::nullopt;

    double x = 4.0;

    for (std::size_t c = 0; c < model_->columnCount(); ++c) {
        x += columnWidth(c);

        if (position.x < x)
            return DataGridIndex{row, c};
    }

    return std::nullopt;
}

void DataGrid::paint(Painter& painter)
{
    const auto& theme = Theme::current();
    const auto& colors = ColorProvider::current();
    const auto& renderers = controlRenderersFor(theme);

    const auto bounds = localRect();

    // Reuse the established recessed input material.
    renderers.paintTextArea(
        painter,
        bounds,
        TextAreaRenderState{
            .enabled = isEnabled(),
            .focused = hasFocus(),
            .bottomPadding = 0.0
        },
        colors);

    if (!model_)
        return;

    painter.save();
    painter.clip(bounds.adjusted(4, 4, -4, -4));

    const double padding = theme.largeSpacing;

    const auto offset = scrollView_->scrollPosition();

    double x = 4.0 - offset.x;

    painter.save();
    painter.clip({
        4.0, 4.0,
        std::max(0.0, bounds.width - 8.0),
        headerHeight_
    });

    // Sculpted column headers.
    for (std::size_t c = 0; c < model_->columnCount(); ++c) {
        const auto column = model_->column(c);
        const double width = columnWidth(c);

        if (x >= bounds.width - 4.0)
            break;

        if (x + width <= 4.0) {
            x += width;
            continue;
        }

        const RectF header{
            x + 2, 6, width - 4, headerHeight_ - 4
        };

        renderers.paintButton(
            painter,
            header,
            ButtonRenderState{
                .enabled = isEnabled(),
                .hovered = false,
                .pressed = false,
                .focused = false
            },
            colors);

        paintText(
            painter,
            header.adjusted(padding, 0, -padding, 0),
            column.title,
            isEnabled() ? theme.text : theme.disabledText,
            600,
            DataGridAlignment::Left);

        x += width;
    }

    painter.restore();

    painter.save();
    painter.clip(scrollView_->geometry());

    // Skip rows outside the visible scrolling viewport.
    const auto firstRow = std::size_t(
        std::max(0.0, std::floor(offset.y / rowHeight_)));

    for (std::size_t r = firstRow;
         r < model_->rowCount(); ++r) {

        const double y =
            4.0 + headerHeight_
            + r * rowHeight_ - offset.y;

        if (y >= bounds.height - 4.0)
            break;

        x = 4.0 - offset.x;

        for (std::size_t c = 0; c < model_->columnCount(); ++c) {
            if (x >= bounds.width - 4.0)
                break;

            const double width = columnWidth(c);

            if (x + width <= 4.0) {
                x += width;
                continue;
            }

            const RectF rect{x, y, width, rowHeight_};

            const auto cell = model_->cell(r, c);
            const auto column = model_->column(c);

            const bool selected =
                current_ && *current_ == DataGridIndex{r, c};

            // Restrained material separation between cells.
            painter.fillRect(
                {x, y + rowHeight_ - 1, width, 1},
                theme.text.withAlpha(0.10));

            painter.fillRect(
                {x + width - 1, y, 1, rowHeight_},
                theme.text.withAlpha(0.08));

            const bool editing =
                editing_ && *editing_ == DataGridIndex{r, c};

            if (editing) {
                painter.strokeRoundedRect(
                    rect.adjusted(2, 2, -2, -2),
                    4.,
                    theme.highlight);
            }

            if (selected && !editing &&
                theme.palette && !theme.reduceTransparency) {

                // Illuminated translucent SoftGlass selection.
                paintSoftGlassMaterial(
                    painter,
                    rect.adjusted(2, 2, -2, -2),
                    theme.smallRadius,
                    SoftGlassMaterial::Engaged,
                    theme);

            } else if (selected && !editing) {
                const auto area = painter.deviceRect(
                    rect.adjusted(3, 3, -3, -3));

                const auto inputStyle =
                    renderers.inputTextStyle(colors);

                renderers.paintSelection(
                    *painter.canvas(),
                    SkRect::MakeXYWH(
                        SkScalar(area.x),
                        SkScalar(area.y),
                        SkScalar(area.width),
                        SkScalar(area.height)),
                    painter.scale(),
                    theme.highlight.withAlpha(
                        inputStyle.selectionOpacity),
                    colors);
            }

            auto alignment = column.alignment;

            if (alignment == DataGridAlignment::Automatic) {
                if (std::holds_alternative<double>(cell.value))
                    alignment = DataGridAlignment::Right;
                else if (std::holds_alternative<bool>(cell.value))
                    alignment = DataGridAlignment::Center;
                else
                    alignment = DataGridAlignment::Left;
            }

            Color ink = isEnabled()
                ? theme.text
                : theme.disabledText;

            if (selected && isEnabled())
                ink = (
                    theme.palette &&
                    !theme.reduceTransparency &&
                    true
                        ? softGlassColors(
                            *theme.palette, false).engraved
                        : theme.highlightedText
                );
            else if (isEnabled() &&
                     std::holds_alternative<DataGridLink>(cell.value))
                ink = theme.highlight;

            if (!editing) {
                paintText(
                    painter,
                    rect.adjusted(padding, 0, -padding, 0),
                    displayValue(cell.value),
                    ink,
                    400,
                    alignment);
            }

            x += width;
        }
    }

    painter.restore();
    painter.restore();
}

void DataGrid::pointerPress(const PointerEvent& event)
{
    if (event.button != MouseButton::Left)
        return;

    const auto index = indexAt(event.position);

    if (!index)
        return;

    setFocus(FocusReason::Mouse);
    setCurrentCell(index);

    if (event.clickCount >= 2)
        activateCurrent();
}

void DataGrid::activateCurrent()
{
    if (!current_ || !model_)
        return;

    const auto index = *current_;
    const auto cell = model_->cell(index.row, index.column);

    if (const auto* link = std::get_if<DataGridLink>(&cell.value)) {
        if (onLinkActivated)
            onLinkActivated(*link);
        return;
    }

    if (beginEdit())
        return;

    if (onCellActivated)
        onCellActivated(index);
}

bool DataGrid::keyPress(const KeyEvent& event)
{
    if (editing_)
        return false;

    if (!model_ ||
        model_->rowCount() == 0 ||
        model_->columnCount() == 0)
        return false;

    if (event.modifiers != NoModifier)
        return false;

    auto index = current_.value_or(DataGridIndex{0, 0});

    switch (event.key) {
    case key::F2:
        if (!current_)
            setCurrentCell(index);

        beginEdit();
        return true;

    case key::Left:
        if (index.column > 0)
            --index.column;
        break;

    case key::Right:
        if (index.column + 1 < model_->columnCount())
            ++index.column;
        break;

    case key::Up:
        if (index.row > 0)
            --index.row;
        break;

    case key::Down:
        if (index.row + 1 < model_->rowCount())
            ++index.row;
        break;

    case key::Return:
    case key::KeypadEnter:
        if (!current_)
            setCurrentCell(index);

        activateCurrent();
        return true;

    default:
        return false;
    }

    setCurrentCell(index);
    return true;
}

} // namespace nord::ui
