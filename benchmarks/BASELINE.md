# Initial baseline

One exploratory run on 2026-12-31; values are not thresholds.

- CPU: AMD Ryzen 7 5700X 8-Core Processor
- OS: Linux x86_64, kernel 7.0.0-48-generic, Ubuntu
- Compiler: GCC 15.2.0 (Ubuntu 15.2.0-16ubuntu1)
- CMake Release, C++20, default Release flags `-O3 -DNDEBUG`
- Float32 interleaved, 48 kHz; 2,000 measured blocks, 300 empty operations
- Commands: see [README.md](README.md); used the vcpkg toolchain and Release
  configuration.

| Channels | Frames/block | Gain separate µs/block | Gain in-place µs/block | Pipeline µs/block | Empty setup µs | Allocation µs | Payload bytes |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | 256 | 0.277 | 0.262 | 0.314 | 0.223 | 0.025 | 1,024 |
| 1 | 1,024 | 0.949 | 0.976 | 1.089 | 0.390 | 0.062 | 4,096 |
| 1 | 4,096 | 3.737 | 3.810 | 4.486 | 0.362 | 0.143 | 16,384 |
| 2 | 256 | 0.531 | 0.515 | 0.617 | 0.263 | 0.049 | 2,048 |
| 2 | 1,024 | 2.130 | 1.960 | 2.159 | 0.356 | 0.364 | 8,192 |
| 2 | 4,096 | 7.942 | 10.194 | 8.276 | 0.512 | 0.269 | 32,768 |

The measured process peak RSS was 31,485,952 bytes; this includes the whole
process and is not the memory used by a single block. The standalone Gain
throughput ranged from about 402 million to 1.10 billion frames/s in this run.
These results show noticeable noise and are not a comparison across machines.
