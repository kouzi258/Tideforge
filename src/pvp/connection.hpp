#pragma once
#include "wire.hpp"
#include <optional>

namespace forge::pvp {
std::string utf8(std::wstring_view text);
std::wstring wide(std::string_view text);
struct Address {
    std::wstring host,path=L"/ws";
    int port=defaultPort;
    bool tls=false;
    std::wstring url()const;
};
std::optional<Address> address(std::wstring_view input);
std::vector<std::wstring> localAddresses();

class LanHost {
    struct Impl;
    std::unique_ptr<Impl> impl;
public:
    LanHost();
    ~LanHost();
    bool start();
    int status(); // -1 failed, 0 starting, 1 listening
};

// A socket owns one worker. Only bounded packet queues cross the UI
// boundary. No networking or local server starts until the player connects.
class Socket {
    struct Pipe;
    std::shared_ptr<Pipe> pipe;
    static void work(std::shared_ptr<Pipe> pipe,Address url);
public:
    Socket(Address url,Bytes hello);
    ~Socket();
    Socket(const Socket&)=delete;
    Socket& operator=(const Socket&)=delete;
    bool send(Bytes message);
    std::deque<Bytes> drain();
    int error()const;
};
}
