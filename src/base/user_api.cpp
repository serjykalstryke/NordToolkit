// SPDX-License-Identifier: BSD-3-Clause

#include "base/user_api.h"

#include <utility>

namespace nord::base {

UserApiClient::UserApiClient(
    std::string application,
    std::string executable,
    EventLoop* loop)
    : application_(std::move(application))
    , executable_(std::move(executable))
    , process_(loop)
{
}

bool UserApiClient::isBusy() const
{
    return process_.isRunning();
}

bool UserApiClient::request(
    const std::string& operation,
    json::Value::Object parameters,
    Completion completion)
{
    if (isBusy() || operation.empty() ||
        application_.empty() || !completion)
        return false;

    auto payload = json::Value::object();

    for (auto& [key, value] : parameters) {
        if (key == "version" ||
            key == "application" ||
            key == "operation")
            continue;

        payload.insert(key, std::move(value));
    }

    payload.insert("version", 1);
    payload.insert("application", application_);
    payload.insert("operation", operation);

    process_.setStandardInput(payload.serialize());

    process_.onFinished = [
        this,
        completion = std::move(completion)
    ](int code, bool crashed) {

        Result result;

        const auto response =
            json::Value::parse(
                process_.standardOutput());

        if (crashed) {
            result.error =
                "The User API stopped unexpectedly.";
        }
        else if (
            !response ||
            !response->isObject() ||
            (*response)["version"].toDouble() != 1 ||
            !(*response)["ok"].isBool()
        ) {
            result.error =
                "Invalid response from the User API.";
        }
        else if (
            code == 0 &&
            (*response)["ok"].toBool() &&
            response->contains("result")
        ) {
            result.ok = true;
            result.data = (*response)["result"];
        }
        else {
            result.error =
                (*response)["error"].toString(
                    "The User API refused or "
                    "could not complete the request.");
        }

        completion(std::move(result));
    };

    if (!process_.start(executable_, {"request"})) {
        process_.onFinished = {};
        return false;
    }

    return true;
}

} // namespace nord::base
