#include "rtp/control_protocol.hpp"

#include <sys/socket.h>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <string>

namespace {
void usage(const char* name) {
  std::fprintf(stderr, "usage: %s --host IP --port P [--codec NAME]\n", name);
}
}

int main(int argc, char** argv) {
  std::string host = "127.0.0.1";
  std::string codec = "ulaw";
  uint16_t port = 6000;
  for (int i = 1; i < argc; ++i) {
    const std::string arg = argv[i];
    if (i + 1 >= argc) { usage(argv[0]); return 1; }
    if (arg == "--host") host = argv[++i];
    else if (arg == "--port") port = static_cast<uint16_t>(std::atoi(argv[++i]));
    else if (arg == "--codec") codec = argv[++i];
    else { usage(argv[0]); return 1; }
  }

  const int fd = rtp::control::connect_to(host, port);
  if (fd < 0) { std::perror("control connect"); return 1; }
  using rtp::control::MessageType;
  const rtp::control::Message messages[] = {
      {MessageType::Hello, "pulsecast-client"},
      {MessageType::SessionCreate, "audio"},
      {MessageType::CodecNegotiation, codec},
      {MessageType::StreamStart, "udp_port=5004"},
  };
  for (const auto& message : messages) {
    if (!rtp::control::send_message(fd, message)) { ::close(fd); return 1; }
    rtp::control::Message response;
    if (!rtp::control::receive_message(fd, response)) { ::close(fd); return 1; }
    std::printf("%s: %s\n", rtp::control::message_type_name(response.type),
                response.payload.c_str());
  }
  rtp::control::send_message(fd, {MessageType::Teardown, "client-done"});
  rtp::control::Message response;
  if (rtp::control::receive_message(fd, response)) {
    std::printf("%s: %s\n", rtp::control::message_type_name(response.type), response.payload.c_str());
  }
  ::close(fd);
  return 0;
}
