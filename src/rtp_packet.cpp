#include "rtp/rtp_packet.hpp"

#include <arpa/inet.h>

#include <cstring>

namespace rtp::packet {

namespace {

// htons/htonl (RFC 3550's mandated network byte order) operate on the
// integer *value*; memcpy'ing the 2/4-byte result into the wire buffer
// copies its in-memory representation, which is exactly the big-endian
// bytes we want. Note this is memcpy'ing a *scalar*, which is safe --
// memcpy'ing RtpHeader itself would not be, since it has padding between
// its bool/uint8_t/uint16_t/uint32_t fields that doesn't exist on the wire.

void write_u16(uint8_t* p, uint16_t host_value) {
  uint16_t net = htons(host_value);
  std::memcpy(p, &net, sizeof(net));
}

void write_u32(uint8_t* p, uint32_t host_value) {
  uint32_t net = htonl(host_value);
  std::memcpy(p, &net, sizeof(net));
}

uint16_t read_u16(const uint8_t* p) {
  uint16_t net;
  std::memcpy(&net, p, sizeof(net));
  return ntohs(net);
}

uint32_t read_u32(const uint8_t* p) {
  uint32_t net;
  std::memcpy(&net, p, sizeof(net));
  return ntohl(net);
}

}  // namespace

size_t serialize(const RtpHeader& header, const uint8_t* payload, size_t payload_len,
                  uint8_t* out_buffer, size_t out_buffer_len) {
  const size_t total = kHeaderBytes + payload_len;
  if (out_buffer == nullptr || (payload_len != 0 && payload == nullptr) || out_buffer_len < total ||
      header.payload_type > 127) {
    return 0;
  }

  out_buffer[0] = static_cast<uint8_t>(kVersion << 6);  // V=2, P=0, X=0, CC=0
  out_buffer[1] = static_cast<uint8_t>((header.marker ? 0x80 : 0x00) |
                                        (header.payload_type & 0x7F));
  write_u16(out_buffer + 2, header.sequence_number);
  write_u32(out_buffer + 4, header.timestamp);
  write_u32(out_buffer + 8, header.ssrc);

  for (size_t i = 0; i < payload_len; ++i) {
    out_buffer[kHeaderBytes + i] = payload[i];
  }

  return total;
}

std::optional<ParsedPacket> parse(const uint8_t* data, size_t len) {
  if (data == nullptr || len < kHeaderBytes) {
    return std::nullopt;
  }

  uint8_t version = static_cast<uint8_t>(data[0] >> 6);
  if (version != kVersion) {
    return std::nullopt;
  }

  const bool has_padding = (data[0] & 0x20u) != 0;
  const bool has_extension = (data[0] & 0x10u) != 0;
  const uint8_t csrc_count = static_cast<uint8_t>(data[0] & 0x0Fu);

  uint8_t payload_type = static_cast<uint8_t>(data[1] & 0x7F);
  if (payload_type != kPayloadTypePcmu && payload_type != kPayloadTypeAdpcm &&
      payload_type != kPayloadTypePcm) {
    return std::nullopt;
  }

  ParsedPacket result;
  result.header.marker = (data[1] & 0x80) != 0;
  result.header.payload_type = payload_type;
  result.header.sequence_number = read_u16(data + 2);
  result.header.timestamp = read_u32(data + 4);
  result.header.ssrc = read_u32(data + 8);

  size_t offset = kHeaderBytes;
  const size_t csrc_bytes = static_cast<size_t>(csrc_count) * sizeof(uint32_t);
  if (csrc_bytes > len - offset) {
    return std::nullopt;
  }
  offset += csrc_bytes;
  result.csrc_count = csrc_count;

  if (has_extension) {
    if (len - offset < 4) {
      return std::nullopt;
    }
    result.has_extension = true;
    result.extension_profile = read_u16(data + offset);
    const uint16_t extension_words = read_u16(data + offset + 2);
    offset += 4;
    const size_t extension_bytes = static_cast<size_t>(extension_words) * 4;
    if (extension_bytes > len - offset) {
      return std::nullopt;
    }
    result.extension_data = data + offset;
    result.extension_len = extension_bytes;
    offset += extension_bytes;
  }

  size_t payload_len = len - offset;
  if (has_padding) {
    if (payload_len == 0) {
      return std::nullopt;
    }
    const uint8_t padding_bytes = data[len - 1];
    if (padding_bytes == 0 || padding_bytes > payload_len) {
      return std::nullopt;
    }
    payload_len -= padding_bytes;
  }
  result.payload = data + offset;
  result.payload_len = payload_len;

  // The media profile uses one 20ms frame per RTP packet. The final WAV frame
  // may be short, but never malformed: PCM stays sample-aligned, mu-law is
  // one byte per sample, and ADPCM always carries its four-byte restart state.
  if (payload_len != 0) {
    if (payload_type == kPayloadTypePcm &&
        (payload_len > 1280 || (payload_len % sizeof(int16_t)) != 0)) {
      return std::nullopt;
    }
    if (payload_type == kPayloadTypePcmu && payload_len > 640) {
      return std::nullopt;
    }
    if (payload_type == kPayloadTypeAdpcm &&
        (payload_len < 4 || payload_len > 324)) {
      return std::nullopt;
    }
  }
  return result;
}

}  // namespace rtp::packet
