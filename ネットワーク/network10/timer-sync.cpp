// Network Systems 10: synchronous wait with Boost.Asio.
// Three independent tasks. wait() blocks this one thread.
// Official: https://www.boost.org/latest/doc/html/boost_asio/tutorial/tuttimer1.html
#include <boost/asio.hpp>
#include <array>
#include <chrono>
#include <fstream>
#include <iostream>
#include <string>

int main() {
    boost::asio::io_context io;
    const std::array<int, 3> waitsMs = {1200, 800, 1500};
    const std::array<std::string, 3> names = {"A", "B", "C"};
    const auto start = std::chrono::steady_clock::now();

    std::ofstream csv("timer10-sync.csv"); // Recreated each run
    if (!csv) {
        std::cerr << "Cannot create timer10-sync.csv\n";
        return 1;
    }
    csv << "mode,event,job,elapsed_ms\n";

    const auto log = [&](const std::string& event, const std::string& job) {
        const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - start).count();
        std::cout << elapsed << "ms  " << event << "  " << job << '\n';
        csv << "sync," << event << ',' << job << ',' << elapsed << '\n';
    };

    log("begin", "-");
    for (std::size_t i = 0; i < waitsMs.size(); ++i) {
        boost::asio::steady_timer timer(io);
        timer.expires_after(std::chrono::milliseconds(waitsMs[i]));
        log("start", names[i]);
        timer.wait();  // Wait here. The next task cannot start yet.
        log("done", names[i]);
    }
    log("end", "-");
}
