#include "rtp/rtp_packet.hpp"

#include <cstddef>
#include <cstdint>

// Build with -DRTP_ENABLE_FUZZING=ON on clang. The parser is intentionally
// allocation-free; this target is specifically looking for out-of-bounds
// reads, integer/length bugs, and sanitizer failures on arbitrary datagrams.
extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  (void)rtp::packet::parse(data, size);
  return 0;
}
