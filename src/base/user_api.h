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

    ~UserApiClient();

    bool isBusy() const;

    // False if the request could not be started.
    // Otherwise completion runs on the event loop.
    bool request(
        const std::string& operation,
        json::Value::Object parameters,
        Completion completion);

    // Request a user-authorized resource capability.
    bool requestCapability(
        const std::string& capability,
        const std::string& resourceKind,
        const std::string& access,
        const std::string& duration,
        Completion completion);

private:
    std::string application_;
    std::string executable_;
    EventLoop* loop_;
    Process process_;

    bool sessionAdvertised_ = false;
    bool sessionActive_ = false;
    bool sessionAcceptsLargeResponse_ = false;
    int sessionFd_ = -1;
    int sessionWatch_ = 0;
    int sessionTimer_ = 0;
    Completion sessionCompletion_;

    bool requestSession(
        const std::string& payload,
        Completion completion,
        bool acceptLargeResponse);

    void receiveSession(uint32_t events);
    void clearSession(bool invalidate);
    void finishSession(Result result, bool invalidate);
};

} // namespace nord::base
