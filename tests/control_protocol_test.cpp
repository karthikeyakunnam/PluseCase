#include "rtp/control_protocol.hpp"
#include "test_util.hpp"

#include <cstdint>
#include <vector>

int main() {
  rtp::control::Message source{rtp::control::MessageType::CodecNegotiation, "ulaw"};
  const std::vector<uint8_t> encoded = rtp::control::encode(source);
  RTP_CHECK(!encoded.empty());

  rtp::control::Message decoded;
  RTP_CHECK(rtp::control::decode(encoded.data(), encoded.size(), decoded));
  RTP_CHECK(decoded.type == source.type);
  RTP_CHECK(decoded.payload == source.payload);

  uint8_t truncated[] = {0, 0, 0, 10, 1};
  RTP_CHECK(!rtp::control::decode(truncated, sizeof(truncated), decoded));

  std::string oversized(rtp::control::kMaxFrameBytes, 'x');
  RTP_CHECK(rtp::control::encode({rtp::control::MessageType::Hello, oversized}).empty());

  std::puts("control_protocol_test OK");
  return 0;
}
