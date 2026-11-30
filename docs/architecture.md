# PulseCast architecture

PulseCast is split into a UDP media plane and a TCP control plane.

## Media plane

The sender reads a mono 16-bit WAV, encodes one 20 ms frame, and serializes a
12-byte RTP header plus payload. Linux receivers put the UDP descriptor in an
`epoll` set, drain all ready datagrams, validate them in place, and hand the
payload to a bounded jitter buffer. The playout worker runs on an absolute
20 ms clock and passes decoded PCM through an SPSC ring to the file writer.

The receiver is intentionally not one-thread-per-packet. Network readiness,
media state, and file I/O have separate responsibilities:

| Component | Responsibility | Synchronization |
|---|---|---|
| epoll receiver | Burst-friendly UDP reads and RTP validation | mutex around jitter state |
| jitter buffer | Reordering, RFC 3550 jitter estimate, adaptive target | receiver/playout mutex |
| playout worker | Decode, PLC, fixed-rate deadlines | SPSC ring handoff |
| output consumer | WAV accumulation and file I/O | ring consumer |
| TCP control | Session lifecycle and negotiation | separate blocking socket |

## Backpressure

The jitter buffer has fixed capacity and drops packets that are too late or
too far ahead. The SPSC ring is bounded; a full ring increments the underrun
metric rather than blocking the playout clock. This behavior is measurable and
documented instead of being hidden behind an unbounded queue.

## Portability

`epoll` is used on Linux/WSL2, which is the production target. macOS keeps a
short timeout-based fallback so the codec and protocol tests remain easy to
run locally. The wire format and timing model are identical in both modes.
