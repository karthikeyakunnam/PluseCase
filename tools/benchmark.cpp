#include "rtp/audio_format.hpp"
#include "rtp/jitter_buffer.hpp"
#include "rtp/rtp_packet.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <random>
#include <string>
#include <vector>

namespace {
struct Result {
  const char* policy;
  uint64_t received;
  uint64_t lost;
  uint64_t concealed;
  int target_mean_ms;
  int target_max_ms;
};

Result run_policy(bool adaptive, int frames, int jitter_ms, double loss, unsigned seed) {
  rtp::jitter::JitterBuffer::Options options;
  options.adaptive = adaptive;
  options.fixed_target_ms = rtp::jitter::kMinTargetMs;
  options.collect_stats = true;
  rtp::jitter::JitterBuffer buffer(options);
  std::mt19937 rng(seed);
  std::uniform_int_distribution<int> jitter(0, std::max(0, jitter_ms));
  std::bernoulli_distribution drop(std::clamp(loss, 0.0, 1.0));
  std::vector<uint8_t> payload(rtp::audio::kFrameBytesPcm, 0);

  for (int frame = 0; frame < frames; ++frame) {
    if (drop(rng)) continue;
    const uint32_t timestamp = static_cast<uint32_t>(frame * rtp::audio::kFrameSamples);
    const uint32_t arrival = timestamp + 400 + static_cast<uint32_t>(jitter(rng) * 8);
    buffer.push(static_cast<uint16_t>(frame), timestamp, rtp::packet::kPayloadTypePcm,
                 payload.data(), payload.size(), arrival);
  }
  buffer.mark_stream_ended();
  int16_t output[rtp::audio::kFrameSamples]{};
  while (buffer.try_pull_due_frame(UINT32_MAX, output)) {
  }

  const auto& history = buffer.target_depth_history_ms();
  int sum = 0;
  int max = 0;
  for (int value : history) {
    sum += value;
    max = std::max(max, value);
  }
  Result result{adaptive ? "adaptive" : "fixed", buffer.counts().received,
                buffer.counts().lost, buffer.counts().concealed,
                history.empty() ? rtp::jitter::kMinTargetMs : sum / static_cast<int>(history.size()),
                max == 0 ? rtp::jitter::kMinTargetMs : max};
  return result;
}

void usage(const char* name) {
  std::fprintf(stderr,
               "usage: %s [--frames N] [--jitter-ms N] [--loss P] [--seed N] [--output FILE]\n",
               name);
}
}  // namespace

int main(int argc, char** argv) {
  int frames = 500;
  int jitter_ms = 30;
  double loss = 0.05;
  unsigned seed = 42;
  std::string output = "benchmark-results.csv";
  for (int i = 1; i < argc; ++i) {
    const std::string arg = argv[i];
    if (i + 1 >= argc) { usage(argv[0]); return 1; }
    if (arg == "--frames") frames = std::atoi(argv[++i]);
    else if (arg == "--jitter-ms") jitter_ms = std::atoi(argv[++i]);
    else if (arg == "--loss") loss = std::atof(argv[++i]);
    else if (arg == "--seed") seed = static_cast<unsigned>(std::atoi(argv[++i]));
    else if (arg == "--output") output = argv[++i];
    else { usage(argv[0]); return 1; }
  }
  if (frames <= 0 || jitter_ms < 0 || loss < 0.0 || loss > 1.0) {
    std::fprintf(stderr, "invalid benchmark parameters\n");
    return 1;
  }

  const Result fixed = run_policy(false, frames, jitter_ms, loss, seed);
  const Result adaptive = run_policy(true, frames, jitter_ms, loss, seed);
  std::ofstream file(output);
  if (!file) { std::fprintf(stderr, "cannot write %s\n", output.c_str()); return 1; }
  file << "policy,frames,received,lost,concealed,target_mean_ms,target_max_ms\n";
  for (const Result& result : {fixed, adaptive}) {
    file << result.policy << ',' << frames << ',' << result.received << ',' << result.lost << ','
         << result.concealed << ',' << result.target_mean_ms << ',' << result.target_max_ms << '\n';
    std::printf("%-8s received=%llu lost=%llu concealed=%llu target_mean_ms=%d target_max_ms=%d\n",
                result.policy, static_cast<unsigned long long>(result.received),
                static_cast<unsigned long long>(result.lost),
                static_cast<unsigned long long>(result.concealed), result.target_mean_ms,
                result.target_max_ms);
  }
  std::printf("wrote %s (seed=%u)\n", output.c_str(), seed);
  return 0;
}
