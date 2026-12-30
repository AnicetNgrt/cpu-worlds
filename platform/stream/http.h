// A small web server for one address, 127.0.0.1: files, and WebSockets. One thread per connection.
#pragma once
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <sys/types.h>

class Socket { // a WebSocket
public:
  explicit Socket(int fd) : fd(fd) {}
  ~Socket();
  Socket(const Socket &) = delete;
  // Blocks until the network took it. False once the connection is gone.
  bool send(std::string_view head, std::string_view body, bool text);
  bool text(std::string_view s) { return send(s, {}, true); }
  // Next whole message. False once the connection is gone.
  bool receive(std::string &message, bool &text);
  void close(); // wakes both sides

private:
  int fd;
  std::mutex sending;
  bool read(void *to, size_t n);
  bool frame(int opcode, std::string_view head, std::string_view body);
};

struct Reply {
  int status = 200;
  std::string type = "text/plain", body;
  bool keep = false; // the address changes whenever the content does, so browsers may keep it
};

struct Server {
  std::function<Reply(std::string_view path)> get;
  std::function<void(std::shared_ptr<Socket>)> socket; // runs for as long as the player stays
  void serve(int port);                                // never returns
};
