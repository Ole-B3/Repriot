// chatd terminal client, step 1. Deliberately simple: one thread reads from
// the server and prints, the main thread reads stdin and sends.
#include <asio.hpp>

#include <iostream>
#include <string>
#include <thread>

using asio::ip::tcp;

int main(int argc, char** argv) {
    const std::string host = argc > 1 ? argv[1] : "127.0.0.1";
    const std::string port = argc > 2 ? argv[2] : "5555";

    try {
        asio::io_context io;
        tcp::socket sock(io);
        tcp::resolver resolver(io);
        asio::connect(sock, resolver.resolve(host, port));

        std::cout << "Connected. Commands:\n"
                  << "  LOGIN <email-or-phone>\n"
                  << "  MSG <recipient> <text>\n";

        std::thread reader([&sock] {
            asio::streambuf buf;
            std::error_code ec;
            for (;;) {
                asio::read_until(sock, buf, '\n', ec);
                if (ec) break;
                std::istream is(&buf);
                std::string line;
                std::getline(is, line);
                std::cout << "< " << line << std::endl;
            }
        });

        std::string line;
        while (std::getline(std::cin, line)) {
            asio::write(sock, asio::buffer(line + "\n"));
        }

        std::error_code ignored;
        sock.shutdown(tcp::socket::shutdown_both, ignored);
        sock.close(ignored);
        reader.join();
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << std::endl;
        return 1;
    }
}
