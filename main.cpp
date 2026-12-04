// chatd server, step 1: line-based TCP protocol, routing by identifier.
// Everything runs on a single io_context thread, so no locking is needed yet.
#include <asio.hpp>

#include <deque>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <unordered_map>

using asio::ip::tcp;

class Session;
using SessionPtr = std::shared_ptr<Session>;

// Tracks who is online: identifier (email or phone) -> session.
class Hub {
public:
    void join(const std::string& id, SessionPtr s) { online_[id] = std::move(s); }

    // Only remove the entry if it still belongs to this session
    // (a newer login with the same id may have replaced it).
    void leave(const std::string& id, const Session* s) {
        auto it = online_.find(id);
        if (it != online_.end() && it->second.get() == s) online_.erase(it);
    }

    SessionPtr find(const std::string& id) const {
        auto it = online_.find(id);
        return it == online_.end() ? nullptr : it->second;
    }

private:
    std::unordered_map<std::string, SessionPtr> online_;
};

class Session : public std::enable_shared_from_this<Session> {
public:
    Session(tcp::socket socket, Hub& hub) : socket_(std::move(socket)), hub_(hub) {}

    void start() { read_line(); }

    void deliver(const std::string& line) {
        const bool idle = outbox_.empty();
        outbox_.push_back(line + "\n");
        if (idle) write_next();
    }

private:
    void read_line() {
        auto self = shared_from_this();
        // Cap a single line at 4 KiB so a client can't make us buffer forever.
        asio::async_read_until(
            socket_, asio::dynamic_buffer(inbuf_, 4096), '\n',
            [this, self](std::error_code ec, std::size_t n) {
                if (ec) { disconnect(); return; }
                std::string line = inbuf_.substr(0, n);
                inbuf_.erase(0, n);
                while (!line.empty() && (line.back() == '\n' || line.back() == '\r'))
                    line.pop_back();
                handle(line);
                read_line();
            });
    }

    void write_next() {
        auto self = shared_from_this();
        asio::async_write(socket_, asio::buffer(outbox_.front()),
            [this, self](std::error_code ec, std::size_t) {
                if (ec) { disconnect(); return; }
                outbox_.pop_front();
                if (!outbox_.empty()) write_next();
            });
    }

    void handle(const std::string& line) {
        if (line.empty()) return;
        std::istringstream in(line);
        std::string cmd;
        in >> cmd;

        if (cmd == "LOGIN") {
            std::string id;
            in >> id;
            if (id.empty()) return deliver("ERR usage: LOGIN <email-or-phone>");
            if (!id_.empty()) hub_.leave(id_, this);
            id_ = id;
            hub_.join(id_, shared_from_this());
            deliver("OK logged in as " + id_);
        } else if (cmd == "MSG") {
            if (id_.empty()) return deliver("ERR login first");
            std::string to, text;
            in >> to;
            std::getline(in, text);
            if (!text.empty() && text.front() == ' ') text.erase(0, 1);
            if (to.empty() || text.empty()) return deliver("ERR usage: MSG <recipient> <text>");
            auto peer = hub_.find(to);
            if (!peer) return deliver("ERR " + to + " is offline");
            peer->deliver("FROM " + id_ + " " + text);
        } else {
            deliver("ERR unknown command");
        }
    }

    void disconnect() {
        if (!id_.empty()) hub_.leave(id_, this);
        std::error_code ignored;
        socket_.close(ignored);
    }

    tcp::socket socket_;
    Hub& hub_;
    std::string id_;
    std::string inbuf_;
    std::deque<std::string> outbox_;
};

class Server {
public:
    Server(asio::io_context& io, unsigned short port)
        : acceptor_(io, tcp::endpoint(tcp::v4(), port)) { accept(); }

private:
    void accept() {
        acceptor_.async_accept([this](std::error_code ec, tcp::socket socket) {
            if (!ec) std::make_shared<Session>(std::move(socket), hub_)->start();
            accept();
        });
    }

    tcp::acceptor acceptor_;
    Hub hub_;
};

int main(int argc, char** argv) {
    const unsigned short port = argc > 1 ? static_cast<unsigned short>(std::stoi(argv[1])) : 5555;
    try {
        asio::io_context io;
        Server server(io, port);
        std::cout << "chatd listening on port " << port << std::endl;
        io.run();
    } catch (const std::exception& e) {
        std::cerr << "fatal: " << e.what() << std::endl;
        return 1;
    }
}
