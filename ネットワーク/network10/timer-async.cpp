// Network Systems 10: asynchronous wait with Boost.Asio.
// Timers are registered together; io.run() invokes completion callbacks.
// No extra threads are created in this example.
// Official: https://www.boost.org/latest/doc/html/boost_asio/tutorial/tuttimer2.html
#include <boost/asio.hpp>
#include <array>
#include <chrono>
#include <fstream>
#include <functional>
#include <iostream>
#include <string>

int main() {
    boost::asio::io_context io;
    const std::array<int, 3> waitsMs = {1200, 800, 1500};
    const std::array<std::string, 3> names = {"A", "B", "C"};
    const auto start = std::chrono::steady_clock::now();

    std::ofstream csv("timer10-async.csv"); // Recreated each run
    if (!csv) {
        std::cerr << "Cannot create timer10-async.csv\n";
        return 1;
    }
    csv << "mode,event,job,elapsed_ms\n";

    const auto log = [&](const std::string& event, const std::string& job) {
        const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - start).count();
        std::cout << elapsed << "ms  " << event << "  " << job << '\n';
        csv << "async," << event << ',' << job << ',' << elapsed << '\n';
    };

    std::array<boost::asio::steady_timer, 3> timers = {
        boost::asio::steady_timer(io),
        boost::asio::steady_timer(io),
        boost::asio::steady_timer(io)
    };
    boost::asio::steady_timer heartbeat(io);
    int completed = 0;

    // Register all three waits before starting the event loop.
    for (std::size_t i = 0; i < waitsMs.size(); ++i) {
        timers[i].expires_after(std::chrono::milliseconds(waitsMs[i]));
        log("start", names[i]);
        timers[i].async_wait([&, i](const boost::system::error_code& ec) {
            if (ec) return; // Ignore cancellation/errors in this teaching demo
            log("done", names[i]);
            ++completed;
            if (completed == 3) heartbeat.cancel();
        });
    }

    // Another task is handled while the three waits are outstanding.
    std::function<void(const boost::system::error_code&)> onTick;
    onTick = [&](const boost::system::error_code& ec) {
        if (ec || completed == 3) return;
        log("tick", "-");
        heartbeat.expires_after(std::chrono::milliseconds(250));
        heartbeat.async_wait(onTick);
    };
    heartbeat.expires_after(std::chrono::milliseconds(250));
    heartbeat.async_wait(onTick);

    log("run", "-");
    io.run(); // Dispatch callbacks on this one calling thread.
    log("end", "-");
}
