// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "ui/view.h"
#include "ui/data_grid_model.h"

#include <memory>
#include <optional>

namespace nord::ui {

class ScrollView;

struct DataGridIndex
{
    std::size_t row;
    std::size_t column;

    bool operator==(const DataGridIndex&) const = default;
};

class DataGrid : public View
{
public:
    DataGrid();
    ~DataGrid() override;

    void setModel(std::shared_ptr<DataGridModel> model);
    std::shared_ptr<DataGridModel> model() const;

    void reload();

    void setRowHeight(double height);
    void setHeaderHeight(double height);

    std::optional<DataGridIndex> currentCell() const;
    void setCurrentCell(
        std::optional<DataGridIndex> index);

    bool beginEdit();
    bool commitEdit();
    void cancelEdit();
    bool isEditing() const;

    SizeF sizeHint() const override;

    bool acceptsPointer() const override { return true; }
    bool acceptsFocus() const override { return true; }

    std::function<void(DataGridIndex)> onCellSelected;
    std::function<void(DataGridIndex)> onCellActivated;
    std::function<void(DataGridIndex)> onCellEdited;
    std::function<void(const DataGridLink&)> onLinkActivated;

protected:
    void layout() override;
    void paint(Painter& painter) override;
    void pointerPress(const PointerEvent& event) override;
    bool keyPress(const KeyEvent& event) override;

private:
    class Body;
    class Editor;

    Editor* editor_ = nullptr;

    std::optional<DataGridIndex> editing_;
    DataGridValueType editingType_ =
        DataGridValueType::Automatic;

    bool canEdit(DataGridIndex index) const;
    DataGridValueType valueType(DataGridIndex index) const;

    void positionEditor();
    bool finishEdit(bool commit, bool restoreFocus);
    void advanceEditor(bool backwards);
    ScrollView* scrollView_ = nullptr;

    std::shared_ptr<DataGridModel> model_;
    std::optional<DataGridIndex> current_;

    double rowHeight_ = 35.0;
    double headerHeight_ = 38.0;

    double columnWidth(std::size_t column) const;
    double totalWidth() const;

    RectF cellRect(DataGridIndex index) const;

    std::optional<DataGridIndex> indexAt(
        PointF position) const;

    void activateCurrent();
};

} // namespace nord::ui
