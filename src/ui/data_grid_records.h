// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "ui/data_grid_model.h"

#include <algorithm>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace nord::ui {

struct DataGridRecord
{
    std::string id;
    std::string title;
    std::shared_ptr<DataGridModel> model;
};

class DataGridRecordNavigator
{
public:
    bool addRecord(DataGridRecord record)
    {
        if (record.id.empty() || !record.model)
            return false;

        const auto id = record.id;

        return records_.emplace(
            id, std::move(record)).second;
    }

    bool openRoot(const std::string& id)
    {
        if (!records_.contains(id))
            return false;

        path_ = {id};
        return true;
    }

    bool open(const std::string& id)
    {
        if (path_.empty() || !records_.contains(id))
            return false;

        // Prevent circular navigation.
        if (std::find(path_.begin(), path_.end(), id)
            != path_.end())
            return false;

        path_.push_back(id);
        return true;
    }

    bool open(const DataGridLink& link)
    {
        return open(link.target);
    }

    bool canGoBack() const
    {
        return path_.size() > 1;
    }

    bool goBack()
    {
        if (!canGoBack())
            return false;

        path_.pop_back();
        return true;
    }

    bool navigateTo(std::size_t level)
    {
        if (level >= path_.size())
            return false;

        path_.resize(level + 1);
        return true;
    }

    const DataGridRecord* current() const
    {
        if (path_.empty())
            return nullptr;

        return &records_.at(path_.back());
    }

    const std::vector<std::string>& path() const
    {
        return path_;
    }

    std::vector<std::string> breadcrumbTitles() const
    {
        std::vector<std::string> titles;

        for (const auto& id : path_)
            titles.push_back(records_.at(id).title);

        return titles;
    }

private:
    std::map<std::string, DataGridRecord> records_;
    std::vector<std::string> path_;
};

} // namespace nord::ui
