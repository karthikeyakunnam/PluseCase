#include "rtp/metrics.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <sys/resource.h>
#include <thread>

namespace rtp::metrics {

namespace {
uint64_t now_ns() {
  return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
                                   std::chrono::steady_clock::now().time_since_epoch())
                                   .count());
}

uint64_t peak_rss_kb() {
  rusage usage{};
  if (getrusage(RUSAGE_SELF, &usage) != 0) return 0;
#if defined(__APPLE__)
  return static_cast<uint64_t>(usage.ru_maxrss / 1024);
#else
  return static_cast<uint64_t>(usage.ru_maxrss);
#endif
}

uint32_t process_thread_count() {
#if defined(__linux__)
  std::ifstream status("/proc/self/status");
  std::string key;
  uint32_t count = 0;
  while (status >> key) {
    if (key == "Threads:") {
      status >> count;
      return count;
    }
    std::string ignored;
    std::getline(status, ignored);
  }
#endif
  return static_cast<uint32_t>(std::thread::hardware_concurrency());
}

uint64_t percentile_from(const std::atomic<uint64_t>* buckets, size_t count, double p) {
  uint64_t total = 0;
  for (size_t i = 0; i < count; ++i) total += buckets[i].load(std::memory_order_relaxed);
  if (total == 0) return 0;
  const uint64_t rank = static_cast<uint64_t>(p * static_cast<double>(total - 1));
  uint64_t seen = 0;
  for (size_t i = 0; i < count; ++i) {
    seen += buckets[i].load(std::memory_order_relaxed);
    if (seen > rank) return static_cast<uint64_t>(i);
  }
  return static_cast<uint64_t>(count - 1);
}
}  // namespace

void RuntimeMetrics::add_packets_sent(uint64_t packets, uint64_t bytes) {
  packets_sent_.fetch_add(packets, std::memory_order_relaxed);
  bytes_sent_.fetch_add(bytes, std::memory_order_relaxed);
}

void RuntimeMetrics::add_packets_received(uint64_t packets, uint64_t bytes) {
  packets_received_.fetch_add(packets, std::memory_order_relaxed);
  bytes_received_.fetch_add(bytes, std::memory_order_relaxed);
}

void RuntimeMetrics::add_invalid_packet() { invalid_rtp_packets_.fetch_add(1, std::memory_order_relaxed); }
void RuntimeMetrics::add_lost(uint64_t count) { packets_lost_.fetch_add(count, std::memory_order_relaxed); }
void RuntimeMetrics::add_duplicate(uint64_t count) { duplicate_packets_.fetch_add(count, std::memory_order_relaxed); }
void RuntimeMetrics::add_reordered(uint64_t count) { reordered_packets_.fetch_add(count, std::memory_order_relaxed); }
void RuntimeMetrics::add_decoded(uint64_t count) { frames_decoded_.fetch_add(count, std::memory_order_relaxed); }
void RuntimeMetrics::add_concealed(uint64_t count) { frames_concealed_.fetch_add(count, std::memory_order_relaxed); }
void RuntimeMetrics::add_underrun(uint64_t count) { audio_underruns_.fetch_add(count, std::memory_order_relaxed); }

void RuntimeMetrics::record_latency_ms(uint64_t milliseconds) {
  if (started_ns_.load(std::memory_order_relaxed) == 0) {
    uint64_t expected = 0;
    started_ns_.compare_exchange_strong(expected, now_ns(), std::memory_order_relaxed);
  }
  latency_samples_.fetch_add(1, std::memory_order_relaxed);
  latency_sum_ms_.fetch_add(milliseconds, std::memory_order_relaxed);
  uint64_t old = latency_max_ms_.load(std::memory_order_relaxed);
  while (old < milliseconds &&
         !latency_max_ms_.compare_exchange_weak(old, milliseconds, std::memory_order_relaxed)) {
  }
  latency_buckets_[std::min<uint64_t>(milliseconds, kLatencyBuckets - 1)].fetch_add(
      1, std::memory_order_relaxed);
}

Snapshot RuntimeMetrics::snapshot() const {
  Snapshot s;
  s.packets_sent = packets_sent_.load(std::memory_order_relaxed);
  s.packets_received = packets_received_.load(std::memory_order_relaxed);
  s.packets_lost = packets_lost_.load(std::memory_order_relaxed);
  s.duplicate_packets = duplicate_packets_.load(std::memory_order_relaxed);
  s.reordered_packets = reordered_packets_.load(std::memory_order_relaxed);
  s.invalid_rtp_packets = invalid_rtp_packets_.load(std::memory_order_relaxed);
  s.bytes_sent = bytes_sent_.load(std::memory_order_relaxed);
  s.bytes_received = bytes_received_.load(std::memory_order_relaxed);
  s.frames_decoded = frames_decoded_.load(std::memory_order_relaxed);
  s.frames_concealed = frames_concealed_.load(std::memory_order_relaxed);
  s.audio_underruns = audio_underruns_.load(std::memory_order_relaxed);
  s.buffer_underruns = buffer_underruns_.load(std::memory_order_relaxed);
  s.latency_samples = latency_samples_.load(std::memory_order_relaxed);
  s.latency_sum_ms = latency_sum_ms_.load(std::memory_order_relaxed);
  s.latency_median_ms = percentile_from(latency_buckets_, kLatencyBuckets, 0.50);
  s.latency_p95_ms = percentile_from(latency_buckets_, kLatencyBuckets, 0.95);
  s.latency_p99_ms = percentile_from(latency_buckets_, kLatencyBuckets, 0.99);
  s.latency_max_ms = latency_max_ms_.load(std::memory_order_relaxed);
  const uint64_t start = started_ns_.load(std::memory_order_relaxed);
  s.elapsed_ms = start == 0 ? 0 : (now_ns() - start) / 1000000ULL;
  s.peak_rss_kb = peak_rss_kb();
  s.thread_count = process_thread_count();
  return s;
}

std::string RuntimeMetrics::to_json() const {
  const Snapshot s = snapshot();
  std::ostringstream out;
  out << "{\n"
      << "  \"packets_sent\": " << s.packets_sent << ",\n"
      << "  \"packets_received\": " << s.packets_received << ",\n"
      << "  \"packets_lost\": " << s.packets_lost << ",\n"
      << "  \"packet_loss_percent\": "
      << (s.packets_received == 0
              ? 0.0
              : (100.0 * static_cast<double>(s.packets_lost) /
                 static_cast<double>(s.packets_received + s.packets_lost)))
      << ",\n"
      << "  \"duplicate_packets\": " << s.duplicate_packets << ",\n"
      << "  \"reordered_packets\": " << s.reordered_packets << ",\n"
      << "  \"invalid_rtp_packets\": " << s.invalid_rtp_packets << ",\n"
      << "  \"bytes_sent\": " << s.bytes_sent << ",\n"
      << "  \"bytes_received\": " << s.bytes_received << ",\n"
      << "  \"frames_decoded\": " << s.frames_decoded << ",\n"
      << "  \"frames_concealed\": " << s.frames_concealed << ",\n"
      << "  \"audio_underruns\": " << s.audio_underruns << ",\n"
      << "  \"latency_median_ms\": " << s.latency_median_ms << ",\n"
      << "  \"latency_p95_ms\": " << s.latency_p95_ms << ",\n"
      << "  \"latency_p99_ms\": " << s.latency_p99_ms << ",\n"
      << "  \"latency_max_ms\": " << s.latency_max_ms << ",\n"
      << "  \"peak_rss_kb\": " << s.peak_rss_kb << ",\n"
      << "  \"thread_count\": " << s.thread_count << "\n"
      << "}\n";
  return out.str();
}

bool RuntimeMetrics::write_json(const std::string& path) const {
  std::ofstream file(path);
  if (!file) return false;
  file << to_json();
  return static_cast<bool>(file);
}

}  // namespace rtp::metrics
