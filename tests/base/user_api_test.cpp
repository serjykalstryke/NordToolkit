#include <gtest/gtest.h>

#include "base/event_loop.h"
#include "base/file.h"
#include "base/timer.h"
#include "base/user_api.h"

#include <chrono>
#include <filesystem>
#include <fstream>

using namespace nord::base;
using namespace std::chrono_literals;

namespace fs = std::filesystem;

namespace {

class UserApiClientTest : public testing::Test {
protected:
    EventLoop loop;

    file::TemporaryDirectory directory{
        fs::temp_directory_path().string()
    };

    std::string executable;

    void SetUp() override
    {
        ASSERT_TRUE(directory.isValid());

        executable = directory.path() + "/user-api";

        std::ofstream script(executable);

        script << R"PY(#!/usr/bin/python3
import json
import sys

request = json.load(sys.stdin)

assert sys.argv[1:] == ["request"]
assert request["version"] == 1
assert request["application"] == "nord-write"

operation = request["operation"]

if operation == "documents.export_text":
    print(json.dumps({
        "version": 1,
        "ok": True,
        "result": {
            "filename": request["filename"],
            "text": request["text"]
        }
    }))
elif operation == "denied":
    print(json.dumps({
        "version": 1,
        "ok": False,
        "error": "Permission denied."
    }))
    sys.exit(1)
elif operation == "malformed":
    print("not JSON")
else:
    print(json.dumps({
        "version": 99,
        "ok": True,
        "result": {}
    }))
)PY";

        script.close();

        fs::permissions(
            executable,
            fs::perms::owner_all,
            fs::perm_options::replace);
    }

    UserApiClient::Result run(
        UserApiClient& client,
        const std::string& operation,
        json::Value::Object parameters = {})
    {
        UserApiClient::Result result;
        bool completed = false;

        const bool started = client.request(
            operation,
            std::move(parameters),
            [&](auto response) {
                result = std::move(response);
                completed = true;
                loop.quit();
            });

        EXPECT_TRUE(started);

        if (!started)
            return result;

        Timer timeout(&loop);
        timeout.setSingleShot(true);
        timeout.onTimeout = [&] { loop.quit(); };
        timeout.start(5s);

        loop.run();

        EXPECT_TRUE(completed);

        return result;
    }
};

}

TEST_F(UserApiClientTest, ExportRequest)
{
    UserApiClient client(
        "nord-write", executable, &loop);

    const std::string text =
        "# Chapter One\n\nA winter morning.";

    auto response = run(client,
        "documents.export_text", {
            {"filename", "Chapter One.md"},
            {"text", text},
            {"version", 99},
            {"application", "other"},
            {"operation", "denied"}
        });

    EXPECT_TRUE(response.ok);

    EXPECT_EQ(
        response.data["filename"].toString(),
        "Chapter One.md");

    EXPECT_EQ(
        response.data["text"].toString(),
        text);
}

TEST_F(UserApiClientTest, PermissionDenied)
{
    UserApiClient client(
        "nord-write", executable, &loop);

    auto response = run(client, "denied");

    EXPECT_FALSE(response.ok);
    EXPECT_EQ(response.error, "Permission denied.");
}

TEST_F(UserApiClientTest, InvalidResponse)
{
    UserApiClient client(
        "nord-write", executable, &loop);

    auto response = run(client, "malformed");

    EXPECT_FALSE(response.ok);
    EXPECT_FALSE(response.error.empty());
}

TEST_F(UserApiClientTest, UnsupportedVersion)
{
    UserApiClient client(
        "nord-write", executable, &loop);

    auto response = run(client, "unknown");

    EXPECT_FALSE(response.ok);
    EXPECT_FALSE(response.error.empty());
}

TEST_F(UserApiClientTest, UnavailableService)
{
    UserApiClient client(
        "nord-write",
        "/nonexistent/nord-user-api",
        &loop);

    EXPECT_FALSE(client.request(
        "documents.export_text", {},
        [](auto) {}));
}
