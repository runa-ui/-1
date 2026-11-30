// Network Systems 10: asynchronous chat server; compatible with lesson 09.
// A single io.run() thread manages all localhost:8081 connections.
#include <boost/asio.hpp>
#include <algorithm>
#include <csignal>
#include <deque>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

namespace asio = boost::asio;
using tcp = asio::ip::tcp;
constexpr unsigned short PORT = 8081;
constexpr std::size_t MAX_NAME = 16, MAX_TEXT = 200, MAX_QUEUE = 2048;

class Session;
class ChatServer {
public:
    explicit ChatServer(asio::io_context& io)
        : acceptor_(io, tcp::endpoint(asio::ip::address_v4::loopback(), PORT)) {
        acceptor_.set_option(asio::socket_base::reuse_address(true));
    }
    void start();
    void add(const std::shared_ptr<Session>&);
    void remove(const Session*);
    void broadcast(const std::string&);
private:
    tcp::acceptor acceptor_;
    int nextId_ = 0;  // Assigned once per accepted TCP connection.
    std::vector<std::shared_ptr<Session>> clients_;
};

class Session : public std::enable_shared_from_this<Session> {
public:
    Session(tcp::socket socket, ChatServer& server, int id)
        : socket_(std::move(socket)), input_(512), server_(server), id_(id) {}
    void start() {
        logEvent("connected");
        readLine();
    }
    void send(const std::string& msg) {
        if (closed_) return;
        if (output_.size() >= MAX_QUEUE) { stop(); return; }
        const bool alreadyWriting = !output_.empty();
        output_.push_back(msg + "\n");
        if (!alreadyWriting) writeNext();
    }
    void stop() {
        if (closed_) return;
        closed_ = true;
        const bool wasJoined = !name_.empty();
        server_.remove(this);
        if (wasJoined) server_.broadcast("INFO LEAVE " + name_);
        boost::system::error_code ignored;
        socket_.shutdown(tcp::socket::shutdown_both, ignored);
        socket_.close(ignored);
        logEvent("disconnected");
    }
private:
    // All handlers run on one io.run() thread, so no log mutex is needed.
    void logEvent(const char* event) {
        std::cout << "Client #" << id_ << " " << event << std::endl;
    }
    static bool validName(const std::string& s) {
        if (s.empty() || s.size() > MAX_NAME) return false;
        for (unsigned char c : s)
            if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                  (c >= '0' && c <= '9') || c == '_')) return false;
        return true;
    }
    static bool validText(const std::string& s) {
        if (s.empty() || s.size() > MAX_TEXT) return false;
        for (unsigned char c : s)
            if (c < 0x20 || c == 0x7f) return false;
        return true;
    }
    void readLine() {
        auto self = shared_from_this();
        asio::async_read_until(socket_, input_, '\n',
            [self](const boost::system::error_code& ec, std::size_t) {
                if (ec) { self->stop(); return; }
                std::istream in(&self->input_);
                std::string line;
                std::getline(in, line);
                if (!line.empty() && line.back() == '\r') line.pop_back();
                if (line.size() > 256) {
                    self->send("ERR TOO_LONG");
                    self->stop();
                    return;
                }
                self->process(line);
                if (!self->closed_ && !self->finishing_) self->readLine();
            });
    }
    void process(const std::string& line) {
        if (line == "QUIT") {
            finishing_ = true;
            send("BYE");
        } else if (line.empty()) {
            send("ERR EMPTY");
        } else if (line == "JOIN" || line == "SAY" || line.rfind("QUIT ", 0) == 0) {
            send("ERR BAD_FORMAT");
        } else if (line.rfind("JOIN ", 0) == 0) {
            if (!name_.empty()) { send("ERR ALREADY_JOINED"); return; }
            auto requested = line.substr(5);
            if (!validName(requested)) { send("ERR BAD_NAME"); return; }
            name_ = requested;
            send("OK JOIN " + name_);
            server_.add(shared_from_this());
            server_.broadcast("INFO JOIN " + name_);
        } else if (line.rfind("SAY ", 0) == 0) {
            if (name_.empty()) { send("ERR NOT_JOINED"); return; }
            const auto text = line.substr(4);
            if (text.size() > MAX_TEXT) { send("ERR TEXT_TOO_LONG"); return; }
            if (!validText(text)) { send("ERR BAD_FORMAT"); return; }
            server_.broadcast("MSG " + name_ + " " + text);
        } else {
            send("ERR UNKNOWN_COMMAND");
        }
    }
    void writeNext() {
        auto self = shared_from_this();
        // Keep the oldest queued message alive until this write completes.
        asio::async_write(socket_, asio::buffer(output_.front()),
            [self](const boost::system::error_code& ec, std::size_t) {
                if (ec) { self->stop(); return; }
                self->output_.pop_front();
                if (!self->output_.empty()) self->writeNext();
                else if (self->finishing_) self->stop();
            });
    }
    tcp::socket socket_;
    asio::streambuf input_;
    ChatServer& server_;
    const int id_;
    std::deque<std::string> output_;
    std::string name_;
    bool finishing_ = false, closed_ = false;
};
void ChatServer::start() {
    // [10 ADD] Repeat async_accept, not std::thread-per-client.
    auto socket = std::make_shared<tcp::socket>(acceptor_.get_executor());
    acceptor_.async_accept(*socket, [this, socket](const boost::system::error_code& ec) {
        if (!ec) {
            std::make_shared<Session>(std::move(*socket), *this, ++nextId_)->start();
        }
        start();
    });
}
void ChatServer::add(const std::shared_ptr<Session>& s) { clients_.push_back(s); }
void ChatServer::remove(const Session* s) {
    clients_.erase(std::remove_if(clients_.begin(), clients_.end(),
        [s](const std::shared_ptr<Session>& p) { return p.get() == s; }), clients_.end());
}
void ChatServer::broadcast(const std::string& line) {
    // Copy list: a failed write can remove a session from clients_.
    auto recipients = clients_;
    for (const auto& p : recipients) p->send(line);
}
int main() {
    std::signal(SIGPIPE, SIG_IGN);
    try {
        asio::io_context io;
        ChatServer server(io);
        server.start();
        std::cout << "Async chat at 127.0.0.1:" << PORT
                  << " (one io.run thread)\n";
        io.run();
    } catch (const std::exception& e) {
        std::cerr << "Server error: " << e.what() << '\n';
        return 1;
    }
}
