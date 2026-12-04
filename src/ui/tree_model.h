// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <map>
#include <string>
#include <utility>
#include <vector>

namespace nord::ui {

struct TreeNode
{
    std::string id;
    std::string title;
    std::string parent;
};

class TreeModel
{
public:
    bool addNode(TreeNode node)
    {
        if (node.id.empty() || nodes_.contains(node.id))
            return false;

        if (!node.parent.empty() &&
            !nodes_.contains(node.parent))
            return false;

        const auto id = node.id;
        const auto parent = node.parent;

        nodes_.emplace(id, std::move(node));
        children_[parent].push_back(id);

        return true;
    }

    const TreeNode* node(const std::string& id) const
    {
        const auto it = nodes_.find(id);

        return it == nodes_.end()
            ? nullptr : &it->second;
    }

    const std::vector<std::string>& children(
        const std::string& parent = {}) const
    {
        static const std::vector<std::string> empty;

        const auto it = children_.find(parent);

        return it == children_.end()
            ? empty : it->second;
    }

    bool hasChildren(const std::string& id) const
    {
        return !children(id).empty();
    }

private:
    std::map<std::string, TreeNode> nodes_;

    std::map<
        std::string,
        std::vector<std::string>
    > children_;
};

} // namespace nord::ui
