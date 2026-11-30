#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <string>

namespace rtp::metrics {

// A deliberately small, dependency-free metrics surface for the media path.
// Counters are atomic so a receiver can publish a snapshot while its network,
// playout, and control threads are still active. Percentiles use a bounded
// histogram rather than allocating on the hot path.
struct Snapshot {
  uint64_t packets_sent = 0;
  uint64_t packets_received = 0;
  uint64_t packets_lost = 0;
  uint64_t duplicate_packets = 0;
  uint64_t reordered_packets = 0;
  uint64_t invalid_rtp_packets = 0;
  uint64_t bytes_sent = 0;
  uint64_t bytes_received = 0;
  uint64_t frames_decoded = 0;
  uint64_t frames_concealed = 0;
  uint64_t audio_underruns = 0;
  uint64_t buffer_underruns = 0;
  uint64_t latency_samples = 0;
  uint64_t latency_sum_ms = 0;
  uint64_t latency_median_ms = 0;
  uint64_t latency_p95_ms = 0;
  uint64_t latency_p99_ms = 0;
  uint64_t latency_max_ms = 0;
  uint64_t elapsed_ms = 0;
  uint64_t peak_rss_kb = 0;
  uint32_t thread_count = 0;
};

class RuntimeMetrics {
 public:
  void add_packets_sent(uint64_t packets, uint64_t bytes);
  void add_packets_received(uint64_t packets, uint64_t bytes);
  void add_invalid_packet();
  void add_lost(uint64_t count = 1);
  void add_duplicate(uint64_t count = 1);
  void add_reordered(uint64_t count = 1);
  void add_decoded(uint64_t count = 1);
  void add_concealed(uint64_t count = 1);
  void add_underrun(uint64_t count = 1);
  void record_latency_ms(uint64_t milliseconds);

  Snapshot snapshot() const;
  std::string to_json() const;
  bool write_json(const std::string& path) const;

 private:
  static constexpr size_t kLatencyBuckets = 1001;  // 0..1000ms; last is overflow
  std::atomic<uint64_t> packets_sent_{0};
  std::atomic<uint64_t> packets_received_{0};
  std::atomic<uint64_t> packets_lost_{0};
  std::atomic<uint64_t> duplicate_packets_{0};
  std::atomic<uint64_t> reordered_packets_{0};
  std::atomic<uint64_t> invalid_rtp_packets_{0};
  std::atomic<uint64_t> bytes_sent_{0};
  std::atomic<uint64_t> bytes_received_{0};
  std::atomic<uint64_t> frames_decoded_{0};
  std::atomic<uint64_t> frames_concealed_{0};
  std::atomic<uint64_t> audio_underruns_{0};
  std::atomic<uint64_t> buffer_underruns_{0};
  std::atomic<uint64_t> latency_samples_{0};
  std::atomic<uint64_t> latency_sum_ms_{0};
  std::atomic<uint64_t> latency_max_ms_{0};
  std::atomic<uint64_t> started_ns_{0};
  std::atomic<uint64_t> latency_buckets_[kLatencyBuckets]{};
};

}  // namespace rtp::metrics
