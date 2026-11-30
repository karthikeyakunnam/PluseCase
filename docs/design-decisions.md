# Design decisions

## Preserve the working media core

The existing codecs, WAV path, jitter buffer, impairment tool, and regression
tests are valuable correctness anchors. New work wraps and instruments them;
it does not replace them with a framework or a second codec implementation.

## Event-driven receive, controlled media workers

Packet arrival is an I/O concern, so Linux uses non-blocking `epoll`. Decode
and playout are time-sensitive stateful work, so they remain in a controlled
worker. This avoids both busy waiting and a thread per packet.

## Mutex where state is shared, lock-free where ownership is single-producer

The jitter buffer has several related counters, sequence windows, and codec
states, making a mutex the simplest safe boundary. The downstream audio handoff
has exactly one producer and one consumer, so the existing bounded SPSC queue is
a good lock-free fit.

## Fixed versus adaptive buffering is benchmarkable

`JitterBuffer::Options::adaptive` makes the fixed policy explicit instead of
requiring a forked implementation. `pulsecast benchmark` runs both policies
against the same seeded impairment trace and emits CSV for a report or chart.

## Fuzz the trust boundary

RTP datagrams are untrusted bytes. The parser has no allocation or decoder side
effects, and the optional libFuzzer target exercises it under ASan/UBSan before
packets enter the media pipeline.
