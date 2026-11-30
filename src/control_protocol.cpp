#include "rtp/control_protocol.hpp"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
#include <cstring>

namespace rtp::control {

namespace {
bool write_all(int fd, const uint8_t* data, size_t len) {
  while (len != 0) {
    ssize_t written = ::send(fd, data, len, 0);
    if (written <= 0) return false;
    data += written;
    len -= static_cast<size_t>(written);
  }
  return true;
}

bool read_all(int fd, uint8_t* data, size_t len) {
  while (len != 0) {
    ssize_t read = ::recv(fd, data, len, 0);
    if (read <= 0) return false;
    data += read;
    len -= static_cast<size_t>(read);
  }
  return true;
}
}  // namespace

std::vector<uint8_t> encode(const Message& message) {
  const size_t frame_len = 1 + message.payload.size();
  if (frame_len > kMaxFrameBytes) return {};
  std::vector<uint8_t> frame(4 + frame_len);
  const uint32_t net_len = htonl(static_cast<uint32_t>(frame_len));
  std::memcpy(frame.data(), &net_len, sizeof(net_len));
  frame[4] = static_cast<uint8_t>(message.type);
  std::memcpy(frame.data() + 5, message.payload.data(), message.payload.size());
  return frame;
}

bool decode(const uint8_t* data, size_t len, Message& message) {
  if (data == nullptr || len < 5) return false;
  uint32_t net_len = 0;
  std::memcpy(&net_len, data, sizeof(net_len));
  const uint32_t frame_len = ntohl(net_len);
  if (frame_len < 1 || frame_len > kMaxFrameBytes || len != frame_len + 4) return false;
  message.type = static_cast<MessageType>(data[4]);
  message.payload.assign(reinterpret_cast<const char*>(data + 5), frame_len - 1);
  return true;
}

bool send_message(int fd, const Message& message) {
  const std::vector<uint8_t> frame = encode(message);
  return !frame.empty() && write_all(fd, frame.data(), frame.size());
}

bool receive_message(int fd, Message& message) {
  uint8_t header[4];
  if (!read_all(fd, header, sizeof(header))) return false;
  uint32_t net_len = 0;
  std::memcpy(&net_len, header, sizeof(net_len));
  const uint32_t frame_len = ntohl(net_len);
  if (frame_len < 1 || frame_len > kMaxFrameBytes) return false;
  std::vector<uint8_t> frame(4 + frame_len);
  std::memcpy(frame.data(), header, sizeof(header));
  if (!read_all(fd, frame.data() + 4, frame_len)) return false;
  return decode(frame.data(), frame.size(), message);
}

int connect_to(const std::string& host, uint16_t port) {
  int fd = ::socket(AF_INET, SOCK_STREAM, 0);
  if (fd < 0) return -1;
  sockaddr_in address{};
  address.sin_family = AF_INET;
  address.sin_port = htons(port);
  if (::inet_pton(AF_INET, host.c_str(), &address.sin_addr) != 1 ||
      ::connect(fd, reinterpret_cast<sockaddr*>(&address), sizeof(address)) < 0) {
    ::close(fd);
    return -1;
  }
  return fd;
}

int listen_on(uint16_t port, const std::string& bind_host) {
  int fd = ::socket(AF_INET, SOCK_STREAM, 0);
  if (fd < 0) return -1;
  int reuse = 1;
  ::setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
  sockaddr_in address{};
  address.sin_family = AF_INET;
  address.sin_port = htons(port);
  if (::inet_pton(AF_INET, bind_host.c_str(), &address.sin_addr) != 1 ||
      ::bind(fd, reinterpret_cast<sockaddr*>(&address), sizeof(address)) < 0 ||
      ::listen(fd, 16) < 0) {
    ::close(fd);
    return -1;
  }
  return fd;
}

const char* message_type_name(MessageType type) {
  switch (type) {
    case MessageType::Hello: return "HELLO";
    case MessageType::SessionCreate: return "SESSION_CREATE";
    case MessageType::CodecNegotiation: return "CODEC_NEGOTIATION";
    case MessageType::StreamStart: return "STREAM_START";
    case MessageType::SessionAccept: return "SESSION_ACCEPT";
    case MessageType::SupportedCodecs: return "SUPPORTED_CODECS";
    case MessageType::StreamReady: return "STREAM_READY";
    case MessageType::Start: return "START";
    case MessageType::Stop: return "STOP";
    case MessageType::Statistics: return "STATISTICS";
    case MessageType::Keepalive: return "KEEPALIVE";
    case MessageType::Teardown: return "TEARDOWN";
    case MessageType::Error: return "ERROR";
  }
  return "UNKNOWN";
}

}  // namespace rtp::control
