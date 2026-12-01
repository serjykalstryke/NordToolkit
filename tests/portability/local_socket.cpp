#include "base/event_loop.h"
#include "base/local_socket.h"
#include "base/uuid.h"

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

    const auto endpoint =
        "nord-ipc-test-" + Uuid::generate().toString();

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

    LocalServer duplicate(&loop);

    check(!duplicate.listen(endpoint),
          "Duplicate listener rejected");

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

    std::cout << "ALL LOCAL IPC TESTS PASSED\n";
}
