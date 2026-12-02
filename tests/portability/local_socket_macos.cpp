#include "base/event_loop.h"
#include "base/local_socket.h"
#include "base/uuid.h"
#include "base/file.h"

#include <filesystem>
#include <cstring>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include <chrono>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <vector>

using namespace nord::base;
using namespace std::chrono_literals;

static void check(bool result, const char* name)
{
    if (!result)
        throw std::runtime_error(name);

    std::cout << "PASS: " << name << std::endl;
}

int main()
{
    EventLoop loop;

    file::TemporaryDirectory directory("/tmp", "nord-ipc-");

    check(directory.isValid(),
          "Private IPC test directory");

    const auto endpoint = directory.path() + "/socket";

    LocalServer server(&loop);

    std::vector<std::unique_ptr<LocalSocket>> peers;

    bool adopted = true;

    server.onNewConnection = [&](int fd) {
        auto socket =
            std::make_unique<LocalSocket>(&loop);

        if (!socket->adopt(fd)) {
            adopted = false;
            return;
        }

        auto* peer = socket.get();

        peer->onReadyRead = [peer] {
            peer->write(peer->readAll());
        };

        peers.push_back(std::move(socket));
    };

    check(server.listen(endpoint),
          "Local server starts");



    const auto until = [&](auto condition) {
        bool success = false;

        const int timer = loop.startTimer(
            10ms, true, [&] {
                if (condition()) {
                    success = true;
                    loop.quit();
                }
            });

        const int timeout = loop.startTimer(
            10s, false, [&] { loop.quit(); });

        loop.run();

        loop.stopTimer(timer);
        loop.stopTimer(timeout);

        return success;
    };

    LocalSocket first(&loop);

    check(first.connectToPath(endpoint),
          "First local client connects");

    check(until([&] { return peers.size() == 1; }),
          "First connection accepted");

    check(adopted, "Accepted descriptor adopted");

    std::string received;

    first.onReadyRead = [&] {
        received += first.readAll();
    };

    std::string payload(1000000, 'n');

    payload[500000] = '\0';

    check(first.write(payload),
          "Large binary payload queued");

    check(until([&] {
        return received.size() >= payload.size();
    }), "Large payload returned");

    check(received == payload,
          "One megabyte binary IPC round-trip");

    check(first.bytesToWrite() == 0,
          "Write queue drained");

    LocalSocket second(&loop);

    check(second.connectToPath(endpoint),
          "Second client connects");

    check(until([&] { return peers.size() == 2; }),
          "Second connection accepted");

    std::string response;

    second.onReadyRead = [&] {
        response += second.readAll();
    };

    check(second.write("second client"),
          "Second client writes");

    check(until([&] {
        return response == "second client";
    }), "Independent client communication");

    bool disconnected = false;

    first.onDisconnected = [&] {
        disconnected = true;
    };

    peers[0]->abort();

    check(until([&] { return disconnected; }),
          "Peer disconnection notification");

    check(!first.isConnected(),
          "Disconnected socket state");

    check(!first.write("closed"),
          "Writes to closed socket rejected");

    LocalServer duplicate(&loop);

    check(!duplicate.listen(endpoint),
          "Duplicate listener rejected");

    second.abort();
    peers.clear();

    server.close();

    check(!server.isListening(),
          "Server closes");

    LocalSocket missing(&loop);

    check(!missing.connectToPath(endpoint),
          "Missing endpoint rejected");

    check(server.listen(endpoint),
          "Endpoint can be reopened");

    server.close();

    // A raw socket left behind without a listening process.
    sockaddr_un staleAddress{};
    staleAddress.sun_family = AF_UNIX;

    check(endpoint.size() < sizeof(staleAddress.sun_path),
          "Socket path fits platform address");

    std::memcpy(staleAddress.sun_path,
                endpoint.c_str(), endpoint.size() + 1);

    staleAddress.sun_len = SUN_LEN(&staleAddress);

    const int stale = ::socket(AF_UNIX, SOCK_STREAM, 0);

    check(stale >= 0, "Stale socket created");

    check(::bind(
        stale,
        reinterpret_cast<const sockaddr*>(&staleAddress),
        staleAddress.sun_len) == 0,
        "Stale endpoint bound");

    ::close(stale);

    check(server.listen(endpoint),
          "Stale socket recovery");

    server.close();

    check(!std::filesystem::exists(endpoint),
          "Socket file cleaned up");

    check(file::writeAtomically(endpoint, "preserve me"),
          "Regular file at endpoint");

    check(!server.listen(endpoint),
          "Regular file cannot be replaced by listener");

    check(file::read(endpoint) == "preserve me",
          "Existing file contents preserved");

    std::cout << "ALL MACOS LOCAL IPC TESTS PASSED\n";
}
