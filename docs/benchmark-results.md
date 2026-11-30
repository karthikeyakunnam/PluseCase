# Benchmark workflow

Run a seeded comparison after building:

```bash
./build/pulsecast benchmark --frames 5000 --jitter-ms 30 --loss 0.05 \
  --seed 42 --output results/jitter-buffer.csv
```

The CSV records received packets, concealed frames, and the mean/maximum target
depth for fixed and adaptive policies. It is intentionally generated from the
same deterministic trace so changes to the algorithm can be reviewed as a
diff rather than relying on a hand-entered claim.

For end-to-end runs, use `scripts/generate_metrics.sh`. Receiver metrics can be
persisted with `--metrics-file` and printed through `pulsecast stats`.
