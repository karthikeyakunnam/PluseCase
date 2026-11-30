# PulseCast protocol notes

## RTP media profile

PulseCast uses RTP version 2 with a single SSRC and no outgoing CSRC list or
extension. Sequence numbers and timestamps are randomized at stream start and
increment per frame. Timestamps use the 8 kHz media clock, so a normal 20 ms
packet advances by 160 samples.

The parser is stricter than the sender: it validates version, supported payload
type, header lengths, CSRC and extension lengths, padding count, and codec
payload bounds before any decoder sees a byte. Network integers are read and
written explicitly with host/network conversion; no C++ struct is placed on the
wire.

Payload types:

| PT | Codec | Normal payload |
|---:|---|---:|
| 0 | G.711 PCMU | 160 bytes |
| 96 | IMA ADPCM + restart state | 84 bytes |
| 97 | raw PCM | 320 bytes |

The last WAV frame may be shorter, but remains sample-aligned.

## TCP control framing

Control messages are `[uint32_be length][uint8 type][payload]`. The length
includes the type byte and is capped at 64 KiB. The initial exchange is:

```text
CLIENT -> HELLO -> SERVER
CLIENT -> SESSION_CREATE -> SERVER
CLIENT -> CODEC_NEGOTIATION -> SERVER
CLIENT -> STREAM_START -> SERVER
SERVER -> SESSION_ACCEPT / SUPPORTED_CODECS / STREAM_READY
```

Keepalive, statistics, stop, and teardown messages use the same framing. The
protocol is intentionally transparent and easy to inspect before a more formal
serialization layer becomes justified.
