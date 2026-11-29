# LO-ABE: Lattice-Based Outsourced-Decryption Attribute-Based Encryption for Mobile Clouds

Research prototype, benchmark data and figure files accompanying the article **LO-ABE: Lattice-Based
Outsourced-Decryption Attribute-Based Encryption for Mobile Clouds**.

## Table of contents

1. [Description](#description)
2. [Dataset information](#dataset-information)
3. [Code information](#code-information)
4. [Requirements](#requirements)
5. [Usage instructions](#usage-instructions)
6. [Methodology](#methodology)
7. [Citation](#citation)
8. [License](#license)
9. [Contribution guidelines](#contribution-guidelines)

## Description

LO-ABE is a ciphertext-policy attribute-based encryption (CP-ABE) scheme for AND-policies with wildcards
over `N` binary attributes. Its security is based on standard LWE (learning with errors). Decryption is
outsourced to a cloud server so that a mobile device does very little work:

1. The user blinds the key target with a short binary secret.
2. The cloud server turns the ciphertext into a single element of `Z_q` (the *Transform* step).
3. The device finishes with one binary inner product (the *device step*).

The device cost therefore does not grow with the policy size.

This repository contains the Python (NumPy) implementation of the scheme, the benchmark driver, two small
native C programs used for timing, the raw measurements, and every figure of the article. All numbers and
figures of the article can be regenerated or checked from the files in this repository.

> **Status.** This is a measurement prototype, not a library. The preimage sampler is a gadget-based
> perturbed sampler whose Gaussian perturbation is not spherical, so the security argument for the exact
> sampler does not apply to it. The benchmark parameters (`n = 128`, `q = 2^32`) are not secure and do not
> meet the proof's width and noise conditions beyond small policy sizes. The lattice estimator was not run;
> the article gives a projected parameter set with an estimate from a core-SVP model, and its costs are
> computed from the scheme's formulas, not measured. The payload is one bit. **Do not use this code to
> protect real data.** Each limitation is discussed in the accompanying article.

## Dataset information

The repository contains no external dataset. The data are measurements produced by the code in this
repository.

| File | Content |
|---|---|
| `data/results.json` | Raw samples behind every table and figure. Top-level keys: `params` (lattice parameters), `env` (Python, NumPy, machine, CPU count), `correct` (end-to-end correctness trials at `N = 8` and `N = 32`), `setup_s` (setup time), `timing` (per-`N` timings, sizes and operation counts for `N = 4, 8, 16, 32`), `grid` (encryption time and ciphertext size over `N` x wildcard fraction). |
| `data/benchmark.log` | Log of the benchmark run: correctness result and the unauthorized-key check. |
| `data/benchmark_timing.log` | Log of the timing rounds. |
| `data/proj_run.txt` | Three timing runs (JSON lines) of the native encryption kernel at the projected parameter set, two threads. |
| `data/proj_1thread.txt` | One timing run of the same kernel with one thread. |
| `figures/pdf/` | All figures of the article as PDF; the data figures (`fig_box`, `fig_down`, `fig_heat`, `fig_noise`, `fig_ops`, `fig_sizes`, `fig_time`) are also provided as PNG. `fig_system_model` and `fig_protocol_phases` are diagrams. |

Benchmark parameters used for the measurements: `n = 128`, `k = 32` (`q = 2^32`), security parameter
`lambda = 80`, ciphertext noise width `3.2`, trapdoor width `2.0`. The recorded run used Python 3.13 and
NumPy 2.5 on a 2-vCPU x86_64 machine (see the `env` key of `results.json`).

## Code information

```
src/loabe/scheme.py            Setup, KeyGen, Encrypt, Transform, Decrypt (NumPy), sizes and operation counts
tests/test_scheme.py           fast correctness tests with a small lattice dimension (n = 16)
tests/test_data.py             consistency checks for data/results.json and the numbers behind the figures
benchmarks/run_benchmarks.py   benchmark driver; writes raw samples to data/results.json
benchmarks/device_microbench.c native C timing of the device step and of local decryption
benchmarks/enc_kernel.c        native C timing of one ciphertext component of Encrypt (any parameter set)
data/                          measurements and logs (see "Dataset information")
figures/pdf/                   all figures of the article
Makefile                       convenience targets: test, data, microbench
requirements.txt               Python dependencies
LICENSE                        MIT license
```

The main entry points in `src/loabe/scheme.py` are `setup`, `keygen`, `encrypt`, `transform`, `finish`
(the device step), `sizes` and `op_counts`. `configure(...)` resets the global parameters and is used by the
tests to run with a small lattice dimension. All arithmetic is modulo `q = 2^k`.

## Requirements

- Python 3 with `numpy>=1.26` (see `requirements.txt`). `pytest` is optional, for running the unit tests with
  `python -m pytest -q`.
- For the native programs: a C compiler (`gcc`). `enc_kernel.c` additionally needs AVX2 and OpenMP
  (`-mavx2 -fopenmp`).
- Memory: about 1 GB for the full benchmark.

## Usage instructions

### 1. Get the code and install the dependency

```bash
git clone https://github.com/khaledxriad/LO-ABE.git
cd LO-ABE
pip install -r requirements.txt
```

### 2. Run the tests

```bash
python tests/test_scheme.py     # fast correctness tests, about 30 seconds
python tests/test_data.py       # consistency checks of data/results.json and the figure numbers
```

or `make test` to run both.

### 3. Run the benchmarks

```bash
python benchmarks/run_benchmarks.py --quick                    # smoke test, about a minute
python benchmarks/run_benchmarks.py --out data/results.json    # full run, about 10 minutes, about 1 GB of memory
```

or `make data` for the full run. The full run overwrites `data/results.json`.

### 4. Use the scheme from Python

```python
import sys
sys.path.insert(0, "src")
from loabe import scheme as S

print(S.params())      # current lattice parameters
```

See `tests/test_scheme.py` for complete end-to-end examples (setup, key generation, encryption, transform and
decryption with a wildcard policy).

### 5. Native microbenchmark of the device step

```bash
gcc -O2 -o device_microbench benchmarks/device_microbench.c
./device_microbench 32 128 32 80 16 200      # word bits, n, log2 q, lambda, N, repetitions
```

It prints one JSON line with the median and quartiles, in nanoseconds, of the device step (additions only) and
of local decryption (multiply-accumulates plus the device step). `make microbench` does the same.

### 6. Encryption kernel at the projected parameters

```bash
gcc -O3 -mavx2 -fopenmp -o enc_kernel benchmarks/enc_kernel.c
./enc_kernel 64 32 640 1000 check            # small self-check against a naive reference
./enc_kernel 2176 49 106624 213504 time      # arguments: n k m M; one component at the projected set (about 11 s on two cores)
```

The kernel computes `B^T s + R^T y` for one component, with `B` and `R` generated on the fly. It is not the
full scheme. Its recorded outputs are in `data/proj_run.txt` and `data/proj_1thread.txt`.

### 7. Figures

All figures are in `figures/pdf/`. They are drawn from `data/results.json`; the numbers behind them are
checked by `python tests/test_data.py`.

## Methodology

| Experiment | What it measures | Figure |
|---|---|---|
| correctness | 200 randomized end-to-end trials at `N = 8` and 60 at `N = 32`; decryption noise as a percentage of `q/4` | histogram |
| timing | KeyGen and Encrypt (15 runs), Transform (450), device step (2250), local decryption (450) for `N = 4..32`; medians and interquartile ranges | line plot, box plot |
| sizes and operations | exact byte counts and operation counts (additions and multiply-accumulates reported separately) | stacked bars, line plot, grouped bars |
| wildcard grid | encryption time and ciphertext size over `N` x wildcard fraction | heat maps |
| native microbenchmark | device step and local decryption in C, with and without vectorization | table in the article |
| projected-parameter kernel | time of one ciphertext component of Encrypt at the projected parameter set (`n = 2176`, `k = 49`) | table in the article |

Processing steps: the benchmark driver generates keys and ciphertexts for wildcard-AND policies, records raw
samples for every algorithm, and stores them in `data/results.json`. Tables and figures are computed from that
file only. Sizes and operation counts are exact closed-form quantities; timings are measured.

The only baseline is the local-decryption variant of LO-ABE, implemented here and measured at identical
parameters. No published scheme is re-implemented. Python timings include interpreter overhead and are used
for growth trends; the conclusions rest on operation counts, bytes and the C timings. No ARM device or energy
measurements are included.

## Citation

If you use this code or data, please cite the article (details to be added after publication):

> Riad, K. *LO-ABE: Lattice-Based Outsourced-Decryption Attribute-Based Encryption for Mobile Clouds.*

## License

Released under the MIT License. See [`LICENSE`](LICENSE).

## Contribution guidelines

This is a research artifact accompanying a paper. Bug reports and suggestions are welcome through GitHub
issues. For code changes, please open an issue first, keep changes small, and make sure
`python tests/test_scheme.py` and `python tests/test_data.py` pass before opening a pull request. Do not
change the files in `data/` and `figures/` unless you re-run the benchmarks and state the environment used.

## Contact

Khaled Riad, College of Computer Sciences and Information Technology, King Faisal University.
