#include "rtp/control_protocol.hpp"

#include <sys/socket.h>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <string>

namespace {
void usage(const char* name) {
  std::fprintf(stderr, "usage: %s [--bind IP] [--port P]\n", name);
}
}

int main(int argc, char** argv) {
  std::string bind = "0.0.0.0";
  uint16_t port = 6000;
  for (int i = 1; i < argc; ++i) {
    const std::string arg = argv[i];
    if (i + 1 >= argc) { usage(argv[0]); return 1; }
    if (arg == "--bind") bind = argv[++i];
    else if (arg == "--port") port = static_cast<uint16_t>(std::atoi(argv[++i]));
    else { usage(argv[0]); return 1; }
  }

  const int listener = rtp::control::listen_on(port, bind);
  if (listener < 0) { std::perror("control listen"); return 1; }
  std::fprintf(stderr, "control server listening on %s:%u\n", bind.c_str(), port);
  const int client = ::accept(listener, nullptr, nullptr);
  if (client < 0) { std::perror("control accept"); ::close(listener); return 1; }

  rtp::control::Message message;
  while (rtp::control::receive_message(client, message)) {
    std::fprintf(stderr, "control <- %s %s\n", rtp::control::message_type_name(message.type),
                 message.payload.c_str());
    using rtp::control::MessageType;
    if (message.type == MessageType::Hello) {
      rtp::control::send_message(client, {MessageType::SessionAccept, "pulsecast/1"});
      rtp::control::send_message(client, {MessageType::SupportedCodecs, "pcm,ulaw,adpcm"});
    } else if (message.type == MessageType::SessionCreate) {
      rtp::control::send_message(client, {MessageType::StreamReady, "udp-media-ready"});
    } else if (message.type == MessageType::CodecNegotiation) {
      rtp::control::send_message(client, {MessageType::StreamReady, "codec=" + message.payload});
    } else if (message.type == MessageType::StreamStart) {
      rtp::control::send_message(client, {MessageType::StreamReady, "stream-started"});
    } else if (message.type == MessageType::Keepalive) {
      rtp::control::send_message(client, {MessageType::Statistics,
                                          "packets_received=0 packets_lost=0 jitter_ms=0"});
    } else if (message.type == MessageType::Stop || message.type == MessageType::Teardown) {
      rtp::control::send_message(client, {MessageType::Teardown, "ok"});
      break;
    }
  }
  ::close(client);
  ::close(listener);
  return 0;
}
