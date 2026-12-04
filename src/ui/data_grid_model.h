// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef>
#include <functional>
#include <stdexcept>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace nord::ui {

struct DataGridLink
{
    std::string label;
    std::string target;
};

using DataGridValue = std::variant<
    std::monostate,
    std::string,
    double,
    bool,
    DataGridLink
>;

enum class DataGridAlignment
{
    Automatic,
    Left,
    Center,
    Right
};

enum class DataGridValueType
{
    Automatic,
    Text,
    Number,
    Boolean
};

struct DataGridColumn
{
    std::string id;
    std::string title;
    double width = 160.0;
    bool editable = true;
    DataGridAlignment alignment = DataGridAlignment::Automatic;
    DataGridValueType valueType = DataGridValueType::Automatic;
};

struct DataGridCell
{
    DataGridValue value;
    bool editable = true;
};

class DataGridModel
{
public:
    virtual ~DataGridModel() = default;

    virtual std::size_t rowCount() const = 0;
    virtual std::size_t columnCount() const = 0;

    virtual DataGridColumn column(
        std::size_t index) const = 0;

    virtual DataGridCell cell(
        std::size_t row,
        std::size_t column) const = 0;

    virtual bool setCell(
        std::size_t row,
        std::size_t column,
        DataGridValue value) = 0;
};

class SimpleDataGridModel final : public DataGridModel
{
public:
    using Row = std::vector<DataGridCell>;

    explicit SimpleDataGridModel(
        std::vector<DataGridColumn> columns = {})
        : columns_(std::move(columns))
    {
    }

    std::size_t rowCount() const override
    {
        return rows_.size();
    }

    std::size_t columnCount() const override
    {
        return columns_.size();
    }

    DataGridColumn column(
        std::size_t index) const override
    {
        return columns_.at(index);
    }

    DataGridCell cell(
        std::size_t row,
        std::size_t column) const override
    {
        return rows_.at(row).at(column);
    }

    bool setCell(
        std::size_t row,
        std::size_t column,
        DataGridValue value) override
    {
        if (row >= rowCount() ||
            column >= columnCount())
            return false;

        auto& target = rows_[row][column];

        if (!columns_[column].editable ||
            !target.editable)
            return false;

        target.value = std::move(value);
        return true;
    }

    void appendRow(Row row)
    {
        if (row.size() != columnCount())
            throw std::invalid_argument(
                "DataGrid row does not match column count");

        rows_.push_back(std::move(row));
    }

    void clear()
    {
        rows_.clear();
    }

private:
    std::vector<DataGridColumn> columns_;
    std::vector<Row> rows_;
};

} // namespace nord::ui
