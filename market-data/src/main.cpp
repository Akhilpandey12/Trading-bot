// main.cpp
// Simple Binance kline (candlestick) websocket client using Boost.Beast + Boost.Asio + OpenSSL
// Prints normalized candle info to console.

#include <boost/beast/core.hpp>
#include <boost/beast/websocket.hpp>
#include <boost/beast/ssl.hpp>
#include <boost/asio/ssl.hpp>
#include <boost/asio/connect.hpp>
#include <boost/asio/ip/tcp.hpp>
#include <iostream>
#include <string>
#include <thread>
#include <chrono>

// nlohmann/json single-header. The Dockerfile will fetch it to include path.
#include <nlohmann/json.hpp>

namespace beast = boost::beast;           // from <boost/beast.hpp>
namespace http  = beast::http;            // not used but handy
namespace websocket = beast::websocket;   // from <boost/beast/websocket.hpp>
namespace net = boost::asio;              // from <boost/asio.hpp>
namespace ssl = boost::asio::ssl;         // from <boost/asio/ssl.hpp>
using tcp = boost::asio::ip::tcp;
using json = nlohmann::json;

struct Candle {
    std::string symbol;
    uint64_t start_time;
    uint64_t end_time;
    double open;
    double high;
    double low;
    double close;
    double volume;
    bool is_closed;
};

int main() {
    try {
        // Binance websocket endpoint details
        const std::string host = "stream.binance.com";
        const std::string port = "9443";
        // This is the path for 1-second kline stream on BTCUSDT
        const std::string path = "/ws/btcusdt@kline_1s";

        net::io_context ioc;
        ssl::context ctx{ssl::context::tlsv12_client};

        // Set default verify paths so certificate verification works in most environments
        ctx.set_default_verify_paths();

        // Look up the domain name
        tcp::resolver resolver{ioc};
        auto const results = resolver.resolve(host, port);

        // Make the SSL stream (tcp -> ssl -> websocket)
        beast::ssl_stream<beast::tcp_stream> ssl_stream{ioc, ctx};

        // Set SNI Hostname (many hosts need this)
        if(!SSL_set_tlsext_host_name(ssl_stream.native_handle(), host.c_str())) {
            beast::error_code ec{static_cast<int>(::ERR_get_error()), net::error::get_ssl_category()};
            throw beast::system_error{ec};
        }

        // Connect the underlying TCP socket
        beast::get_lowest_layer(ssl_stream).connect(results);

        // Perform the SSL handshake
        ssl_stream.handshake(ssl::stream_base::client);

        // Construct the websocket stream using the SSL stream
        websocket::stream<beast::ssl_stream<beast::tcp_stream>> ws{std::move(ssl_stream)};

        // Set a reasonable timeout
        ws.set_option(websocket::stream_base::timeout::suggested(beast::role_type::client));

        // Set the Host header (required by some servers)
        std::string host_header = host + ":" + port;

        // Perform the websocket handshake
        ws.handshake(host_header, path);

        std::cout << "[connected] " << host << path << std::endl;
        std::cout << "Listening for btcusdt 1s klines. Press Ctrl+C to exit.\n";

        // Read loop
        while (true) {
            beast::flat_string_buffer buffer;
            ws.read(buffer); // blocking read

            // convert buffer to string
            std::string msg = beast::buffers_to_string(buffer.data());

            // parse JSON
            json j = json::parse(msg);

            // Binance kline payload structure: see docs -> the kline is in j["k"]
            if (j.contains("k")) {
                json k = j["k"];
                Candle c;
                c.symbol = j.value("s", "BTCUSDT");
                // Binance kline fields: t (start time), T (close time), o,o,h,l,c,v,x (is closed)
                c.start_time = k.value("t", 0ULL);
                c.end_time = k.value("T", 0ULL);
                c.open = std::stod(k.value("o", "0"));
                c.high = std::stod(k.value("h", "0"));
                c.low = std::stod(k.value("l", "0"));
                c.close = std::stod(k.value("c", "0"));
                c.volume = std::stod(k.value("v", "0"));
                c.is_closed = k.value("x", false);

                // Print normalized line
                std::time_t st = c.start_time / 1000;
                char tsbuf[64];
                std::strftime(tsbuf, sizeof(tsbuf), "%Y-%m-%d %H:%M:%S", std::gmtime(&st));

                std::cout
                    << "[" << tsbuf << "] "
                    << c.symbol << " | open=" << c.open
                    << " high=" << c.high
                    << " low=" << c.low
                    << " close=" << c.close
                    << " vol=" << c.volume
                    << " closed=" << (c.is_closed ? "Y" : "N")
                    << std::endl;
            } else {
                // not a kline message -- print raw for debugging
                std::cout << "[raw] " << msg << std::endl;
            }
        }

        // Close (never reached in this minimal loop)
        ws.close(websocket::close_code::normal);
    } catch (const std::exception &ex) {
        std::cerr << "ERROR: " << ex.what() << std::endl;
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
