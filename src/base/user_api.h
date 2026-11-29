// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "base/json.h"
#include "base/process.h"

#include <functional>
#include <string>

namespace nord::base {

class UserApiClient
{
public:
    struct Result {
        bool ok = false;
        json::Value data;
        std::string error;
    };

    using Completion = std::function<void(Result)>;

    explicit UserApiClient(
        std::string application,
        std::string executable =
            "/usr/local/bin/nord-user-api",
        EventLoop* loop = nullptr);

    bool isBusy() const;

    // False if the request could not be started.
    // Otherwise completion runs on the event loop.
    bool request(
        const std::string& operation,
        json::Value::Object parameters,
        Completion completion);

private:
    std::string application_;
    std::string executable_;
    Process process_;
};

} // namespace nord::base
