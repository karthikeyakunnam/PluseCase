#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace rtp::control {

// Small length-prefixed control protocol. TCP is a byte stream, so every
// message is [uint32_be length][uint8 type][UTF-8/ASCII payload]. The length
// includes the type byte and is bounded to avoid uncontrolled allocation.
enum class MessageType : uint8_t {
  Hello = 1,
  SessionCreate = 2,
  CodecNegotiation = 3,
  StreamStart = 4,
  SessionAccept = 5,
  SupportedCodecs = 6,
  StreamReady = 7,
  Start = 8,
  Stop = 9,
  Statistics = 10,
  Keepalive = 11,
  Teardown = 12,
  Error = 255,
};

struct Message {
  MessageType type = MessageType::Error;
  std::string payload;
};

constexpr uint32_t kMaxFrameBytes = 64 * 1024;

std::vector<uint8_t> encode(const Message& message);
bool decode(const uint8_t* data, size_t len, Message& message);

// Blocking helpers used only on the TCP control path, never on the UDP/media
// or playout threads.
bool send_message(int fd, const Message& message);
bool receive_message(int fd, Message& message);
int connect_to(const std::string& host, uint16_t port);
int listen_on(uint16_t port, const std::string& bind_host = "0.0.0.0");

const char* message_type_name(MessageType type);

}  // namespace rtp::control
