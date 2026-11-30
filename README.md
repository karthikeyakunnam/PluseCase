# PulseCast

High-performance real-time audio transport built in C++17.

Built by Karthikeya.

This project is a fork of [`KrishnaSakalley/rtp-audio-streamer`](https://github.com/KrishnaSakalley/rtp-audio-streamer).
Extended an open-source C++ RTP audio streamer (MIT) by adding a TCP control
channel for session setup and codec negotiation, a metrics module, a reproducible
benchmark, and fuzz testing.

PulseCast sends audio over UDP using RTP-style packets and handles packet loss,
jitter, reordering, duplication, adaptive buffering, packet-loss concealment,
codec selection, and runtime metrics.

## Highlights

- RTP packetization with strict validation and network-byte-order handling
- PCM, G.711 μ-law, and IMA ADPCM codecs
- Linux `epoll` receiver with controlled worker threads
- Adaptive jitter buffer with fixed-buffer comparison mode
- Packet-loss concealment and reproducible network impairment tests
- TCP control channel for session setup and codec negotiation
- Bounded SPSC audio queue with sanitizer and fuzzing support
- Configurable 10 ms, 20 ms, and 40 ms audio frames

## Architecture

```text
WAV input
   ↓
Codec → RTP packetizer → UDP media transport
                              ↓
                 Impairment simulator (optional)
                              ↓
      epoll receiver → RTP validation → jitter buffer
                              ↓
                 PLC → decoder → audio output
```

The TCP control channel manages session setup, codec negotiation, stream
start/stop, keepalive, and statistics. The UDP channel carries media only.

## Build

Requirements: C++17, CMake 3.16+, and POSIX threads.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build -j
ctest --test-dir build --output-on-failure
```

## Usage

Generate a test audio file:

```bash
./build/gen_test_tone input.wav 4.0 440
```

Start a receiver and sender:

```bash
./build/pulsecast receive \
  --output output.wav \
  --port 5004 \
  --metrics-file receiver-metrics.json &

./build/pulsecast send \
  --input input.wav \
  --host 127.0.0.1 \
  --port 5004 \
  --codec ulaw \
  --frame-ms 20
```

View measured metrics:

```bash
./build/pulsecast stats --file receiver-metrics.json
```

Start the TCP control channel:

```bash
./build/pulsecast control-server --bind 127.0.0.1 --port 6000 &
./build/pulsecast control-client --host 127.0.0.1 --port 6000 --codec ulaw
```

Run a reproducible network test:

```bash
./build/pulsecast network-test \
  --listen 5004 \
  --forward 5006 \
  --loss 0.05 \
  --burst-loss 0.10 \
  --delay 50 \
  --jitter 30 \
  --reorder 0.02 \
  --duplicate 0.01 \
  --seed 42
```

Compare fixed and adaptive jitter buffering:

```bash
./build/pulsecast benchmark \
  --frames 200 \
  --jitter-ms 80 \
  --loss 0.05 \
  --seed 42 \
  --output docs/benchmark-results.csv
```

## Fuzzing

Build the RTP parser fuzz target with Clang:

```bash
cmake -B build-fuzz \
  -DCMAKE_CXX_COMPILER=clang++ \
  -DRTP_ENABLE_FUZZING=ON
cmake --build build-fuzz --target rtp_packet_fuzz
./build-fuzz/rtp_packet_fuzz -runs=100000
```

## Project documentation

- [Architecture](docs/architecture.md)
- [Protocol](docs/protocol.md)
- [Design decisions](docs/design-decisions.md)
- [Benchmark workflow](docs/benchmark-results.md)
- [Component walkthrough](docs/WALKTHROUGH.md)
- [Measured metrics](docs/METRICS.md)

## Acknowledgements

Thanks to [KrishnaSakalley/rtp-audio-streamer](https://github.com/KrishnaSakalley/rtp-audio-streamer)
for the original open-source RTP audio streaming implementation and core media
pipeline that this project extends.

## Project status

The current profile is deterministic WAV-to-WAV streaming so behavior can be
tested and measured exactly. Live microphone/speaker integration and multi-session
support are planned extensions.
