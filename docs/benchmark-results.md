# Benchmark results

This result was generated from the current checkout with the project’s own
benchmark executable:

```bash
./build/pulsecast benchmark \
  --frames 200 \
  --jitter-ms 80 \
  --loss 0.05 \
  --seed 42 \
  --output docs/benchmark-results.csv
```

Run configuration:

- Platform: macOS arm64
- Frames: 200
- Jitter: 80 ms maximum seeded variation
- Packet loss: 5%
- Seed: 42

Measured output:

| Policy | Received | Lost | Concealed | Mean target depth | Maximum target depth |
|---|---:|---:|---:|---:|---:|
| Fixed | 187 | 172 | 172 | 100 ms | 100 ms |
| Adaptive | 187 | 172 | 172 | 106 ms | 139 ms |

The raw result is available in [benchmark-results.csv](benchmark-results.csv).
Re-run the command after changing the jitter-buffer implementation.
