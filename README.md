# Mersenne66 v1.4.1

### Mersenne Prime Discovery and Abbreviated Deterministic Verification

**Developed by Luis Noguera**

[![Download Mersenne66](https://img.shields.io/badge/Download-Windows%20x64-blue?style=for-the-badge&logo=windows)](https://github.com/luiscnoguera/Mersenne66/releases)

**Discover once. Verify with one-third of the squarings. Preserve mathematical rigor.**

## Application preview

![Mersenne66 v1.4.1 running GWNUM 30.19 under WSL2 on the known Mersenne prime M136279841](screenshot1.png)

*Live run on a consumer Windows PC using Ubuntu/WSL2: 50.10 iterations/s with four GWNUM threads. The screenshot shows the beginning of a full Lucas–Lehmer computation with certificate capture, not a completed test or certificate. The exponent corresponds to the known prime announced by GIMPS in October 2024 ([official announcement](https://www.mersenne.org/primes/press/M136279841.html)). See the performance section below for extrapolated timings.*

## Mathematical foundation

Mersenne66 implements the research *Abbreviated Deterministic Mersenne Primality Certificates*.

- Original research: https://github.com/luiscnoguera/mersenne-short-certificate
- DOI: https://doi.org/10.5281/zenodo.24663526

The derivation and software are AI-assisted and remain subject to independent mathematical and technical review.

## Overview

**Mersenne prime discovery and shortened independent certification**

A research prototype for ordinary desktop computers, including Windows PCs running Ubuntu under WSL2. The mathematical core is written in C. The GUI uses Python's standard Tkinter library. Mersenne66 is not Prime95 or an official GIMPS client. It does not automatically request GIMPS assignments or submit results. No third-party libraries, installers or precompiled executables are bundled in this source release.

The 100–35 model is a design goal: a discoverer performs full Lucas–Lehmer (LL), while a verifier receiving a certificate performs roughly one third of the modular squares plus inexpensive preliminary checks. The 35% refers to a target wall-clock ratio using the **same arithmetic engine and hardware**, not a guaranteed speedup or a reduction in the cost of discovering a new prime. The implementation supports exponents from 2 to 300,000,000; engine-specific limits may be lower. Full runs near the upper limit have not been validated here.

## Quick start: native Windows

Download the latest available experimental x64 package from https://github.com/luiscnoguera/Mersenne66/releases. Extract the entire archive into a writable directory and run `Mersenne66_GUI.exe` for the renamed v1.4.1 build. Keep the engine EXEs and DLLs together. Native packages include GMP, MPN and FFTW, not GWNUM. **For maximum speed at large exponents, use the GWNUM setup below.**

## Quick start: Windows with WSL2

1. Extract the entire ZIP into a writable folder, separate from other versions. Do not run the scripts from inside the ZIP viewer.
2. In PowerShell, run `wsl --list --verbose`. Ubuntu 24.04 under WSL2 is recommended. If needed, run `Install_Ubuntu.bat` or `wsl --install -d Ubuntu-24.04` as administrator; restart if requested and finish Ubuntu's initial account setup.
3. Double-click **Setup_WSL.bat** to install Ubuntu dependencies, build the exact and FFTW engines, and run smoke tests. Enter the actual distribution name if it differs from `Ubuntu-24.04`. `sudo` may request your Ubuntu password (typing is invisible).
4. If you want the faster gwnum engine instead, first obtain the official Prime95 source package and extract it to `C:\Prime95` (or another path without spaces). Double-click **Setup_GWNUM.bat**. This script builds the standard engines too, attempts to build/link gwnum and runs the real gwnum regression tests. It does not download Prime95 or bypass the upstream license.
5. Double-click **Open_Mersenne66.bat**, choose the same distribution, and select an engine in the GUI. Windows 11 or a WSLg-capable Windows 10 system with current WSL is required to display the Linux GUI.

The setup scripts are readable wrappers for `setup_wsl.sh`; inspect them before running. They use Ubuntu's package manager and do not need Visual Studio. They do not replace your Spanish installation. The batch files require an existing WSL distribution except for the optional Ubuntu installer. If a command fails, the scripts stop instead of silently claiming success. These Windows wrappers have not been executed on Windows in the preparation environment.

### Manual installation in WSL or Linux

Inside Ubuntu (not PowerShell):

```bash
sudo apt update
sudo apt install -y build-essential libgmp-dev zlib1g-dev libfftw3-dev libsqlite3-dev python3 python3-tk m4 nasm
cd /path/to/Mersenne66
make -j4
make fft -j4
/usr/bin/python3 gui.py
```

For Windows folders, `C:\Users\YOUR_USER\Desktop\Mersenne66` normally maps to `/mnt/c/Users/YOUR_USER/Desktop/Mersenne66`. Quote paths with spaces when entering directories. Use `/usr/bin/python3` rather than a Conda Python that may not have Tkinter. Linux filesystem paths under your home directory generally offer faster file I/O than `/mnt/c`. `make gui` also opens the GUI with the exact engine built. Make uses `-O3 -march=native -flto`; compile on each target PC rather than copying CPU-specific Linux binaries to unrelated computers.

## GWNUM: Prime95's specialized arithmetic engine

GWNUM is optional and particularly valuable for giant Mersenne numbers. It uses the special modulus `2^p-1`, CPU-specific FFT kernels and fused arithmetic. The adapter calls `gwsetup`, `gwsetaddin(-2)`, `gwsquare2` and the next-FFT pipeline option, with pipeline boundaries before exporting residues; it checks numerical errors. It does not implement the full Gerbicz or other error-checking protocol of modern GIMPS software.

### Obtain and link

Download the matching official Prime95 source release or standalone gwnum package (not just `prime95.exe`):

- https://www.mersenne.org/download/
- https://www.mersenne.org/legal/
- https://github.com/gwoltman/prime95/blob/master/BUILDING.md

Prefer a Linux x86-64 package that includes preassembled FFT objects, if available. The assembly archive `gwnum/linux64/gwnum.a`, when present, is not necessarily the final linkable archive `gwnum/gwnum.a`. A modern Git source checkout may need the UASM and objconv tools described upstream. Keep headers and libraries from the same release. The setup script supports common `make64` and `Makefile` layouts, but cannot build arbitrary upstream versions automatically.

With source at `C:\Prime95`, run inside Ubuntu:

```bash
cd /path/to/Mersenne66
bash setup_wsl.sh gwnum /mnt/c/Prime95
```

Or manually:

```bash
GWROOT=/mnt/c/Prime95
# Select the makefile that actually exists in this release:
make -C "$GWROOT/gwnum" -f make64 -j4 gwnum.a
# If it has Makefile instead of make64, use:
# make -C "$GWROOT/gwnum" -j4 gwnum.a
make -j4
make gwnum GWROOT="$GWROOT"
/usr/bin/python3 test_gwnum.py
```

Use `make all-engines GWROOT="$GWROOT"` to build a single binary with exact GMP/MPN, FFTW and gwnum support. The GUI detects built engines at startup. `GWLIB`, `GWPOLY`, `GWCPPFLAGS`, `GWLDLIBS` are overrideable for release-specific link configurations. Run `make clean` before changing library versions; keep your result files. Do not mix Windows `.lib` archives with Linux ELF executables. If the linker fails, retain the complete output and consult the upstream build instructions.

The original Spanish v1.4 was linked and run by the project author against GWNUM 30.19, with matching residues on a 20-step benchmark at p=150000029. The author subsequently built the English v1.4.1 edition with GWNUM under Ubuntu/WSL2 in the extracted Windows artifact directory and reported a live run at p=136279841 (see screenshot and performance section). This confirms local startup and early execution, not full regression coverage, sustained performance or successful completion. Run the included test suite locally before starting a long candidate.

### Adding GWNUM to an extracted Windows package

If the native Windows artifact has already been extracted and you have a compatible Linux `gwnum.a` built from Prime95 sources in `C:\Prime95`, you can also build the Linux engines in the same folder. Install the WSL dependencies listed above first. From CMD, in the extracted directory, run `wsl -d Ubuntu-24.04`, then in Ubuntu:

```bash
make -j4 all fft all-engines GWROOT=/mnt/c/Prime95
./mersenne66_all benchmark 3217 100 --threads 4
/usr/bin/python3 gui.py
```

If WSL does not start in the extracted directory, use `cd` to enter its `/mnt/c/...` path. These commands require the C sources, headers and Makefile; use the full source distribution if any are missing. Use the full source distribution for the setup scripts and regression suite. The Linux binaries have no `.exe` suffix and coexist with the native Windows binaries. The Python GUI running under WSL detects the Linux GWNUM engine; the existing native `Mersenne66_GUI.exe` does not gain GWNUM support from this procedure. Close and reopen the WSL GUI after compiling to refresh its engine list.

## GUI: two workflows

### Discover a prime

- Enter the integer exponent p without commas. For a practical first test, use 127.
- Leave the k limit blank to search `floor(p/200)` trial indices (0.5% of p); enter an integer to override it. Zero disables trial factoring. This is not 0.5% of the possible factors of the Mersenne number.
- Select an engine. GWNUM is the default discovery engine if it is available; otherwise MPN is used. Set the FFT thread count (1–64). GMP/MPN use one arithmetic thread.
- Select **Precheck only** to look for factors without beginning a long LL run; **Benchmark speed** to compare engines; or **Test and create certificate** for the full search. A divisor found ends the search immediately, reporting q and k.
- The discovery computation captures witnesses at approximately two thirds of LL, checks Jacobi, and completes the same LL trajectory. It never repeats the last third. A failed Jacobi filter does not prove compositeness, so the search finishes LL but does not export that certificate. A certificate is saved only if the last residue is zero and the filter passes.
- **Resume local checkpoint if available** resumes a prior search for the same exponent and engine. Unchecking it starts afresh and may replace the previous checkpoint. Avoid multiple runs of the same exponent/engine in the same folder.

### Verify a certificate

- Select a `.cert` file from a discoverer or use `examples/M127.mpn.cert`. The GUI selects a newly generated certificate automatically.
- Choose **MPN** or **GMP** for exact arithmetic. GWNUM/FFTW are faster numerical checks but are explicitly labelled provisional.
- Click **Jacobi filter → confirm primality**. The program checks format, canonical residues, exponent, CRC and Jacobi consistency before attempting shortened verification.
- Fresh verification is the default. Resume only from a checkpoint you personally created and trust. Never accept a received `.vckp` or `.ckp` as evidence of primality.
- A failed filter or nonzero final residue means the certificate is not validated; it is not a proof of compositeness. A zero residue in a fresh exact shortened computation proves primality under the cubic criterion below.

## CLI reference

Run from a writable working directory. All commands and human-readable output in this edition are English. Spanish CLI command names are not aliases; binary certificate and checkpoint formats are unchanged. The following examples assume a Linux shell or WSL.

| Mode | Example | Behaviour |
|---|---|---|
| Interactive | `./mersenne66` | Enter exponents one at a time, 0 exits; exact MPN. |
| Search | `./mersenne66 search 127` | Precheck, complete LL, capture and save certificate if eligible. |
| Batch search | `./mersenne66 search 127 521 3217` | Sequential candidates; stops on an error or interruption. |
| Factor | `./mersenne66 factor 150000001` | Only exponent check and trial factoring; no LL or certificate. |
| Verify | `./mersenne66 verify examples/M127.mpn.cert --fresh` | Exact Jacobi and shortened proof from the certificate. |
| Benchmark | `./mersenne66_fft benchmark 3217 100 --threads 2` | Compare all engines compiled into this binary on the same random residue. |
| Help | `./mersenne66 --help` | Available commands and options. |

For a larger GWNUM search:

```bash
./mersenne66_gwnum search 139999967 --engine gwnum --threads 4 --factors 1000000 --resume
```

This can take weeks. Start with small known primes, and benchmark before committing to a long test. To verify a GWNUM-produced certificate independently with exact arithmetic:

```bash
./mersenne66 verify M127.gwnum.cert --engine mpn --fresh
```

The above file must already exist (e.g. from a GWNUM search for 127). A fast provisional confirmation can use `./mersenne66_gwnum verify M127.gwnum.cert --engine gwnum --threads 4 --fresh`.

### Options

| Option | Meaning |
|---|---|
| `--engine mpn|gmp|fft|gwnum` | Choose search/verification engine. Only compiled engines are available. Defaults to MPN. |
| `--threads N` | 1–64 threads for FFTW/GWNUM; CLI default 1. |
| `--bits N` | FFTW bits per digit, 8–15; default 13. Reduce if the numerical guard trips. Not a GWNUM precision setting. |
| `--factors K` | Trial index limit 0–1,000,000,000; default floor(p/200). |
| `--checkpoint SECONDS` | Save interval 1–86,400 seconds; default 60. Saves at a safe block boundary. |
| `--fresh` | Start from scratch, replacing the corresponding checkpoint. |
| `--resume` | Resume own compatible local checkpoint. Search defaults to resume; verification defaults to fresh. |
| `--gw-larger N` | Request a larger GWNUM FFT length (0–3); can reduce rounding risk at a performance cost. |
| `--progress` | Emit progress events as separate lines for the GUI or log parser. Omit for single-line interactive terminal progress. |
| `--stop-file PATH` | Cooperative stop when this file appears (GUI uses this internally). |

`benchmark` intentionally tests all engines compiled into the selected executable, regardless of `--engine`; GMP is the reference. At very large p, even short benchmarks may take considerable time due to exact arithmetic. It uses a reproducible pseudorandom initial residue, not the actual full LL trajectory. It reports per-step time, setup, match, maximum numerical error, and extrapolated LL/35% hours. A match on a finite block is not a guarantee for a full test. Test thread counts 1, 2, 4, etc.; more threads are not always faster. `--factors 0` is useful when testing a known composite's full LL path.

## Progress, files, pause and recovery

Interactive terminals overwrite one progress line, reporting completed/total work (when space permits), percentage, iteration rate, remaining count and ETA. The GUI receives explicit progress events and updates one label and progress bar; only stage changes, outcomes and diagnostic messages enter the scrolling log. Factoring progress is in k/s, LL and verification in iter/s. During discovery the progress and ETA refer to the whole LL traversal, not just the construction segment. Verification progress refers to its own shortened run. The estimate is based on the current session and can change with CPU load, temperature and disk I/O.

GUI output directory: `results/` next to the program. CLI output: current working directory. Verification checkpoints are placed beside the selected certificate, so that folder needs write permissions. The program displays absolute paths, and **Open results folder** opens the GUI output folder.

| File | Contents |
|---|---|
| `M127.mpn.cert` | Shareable certificate with exponent and two witnesses. |
| `M127.gwnum.ckp` | Local discovery checkpoint; do not distribute as proof. |
| `M127.mpn.cert.mpn.vckp` | Local verification checkpoint. |
| `*.tmp` | Temporary file used while replacing a checkpoint or certificate. |

Use **Pause / stop** in the GUI or Ctrl+C in the terminal; allow the current block to finish and the checkpoint to save. Exit code 130 means interrupted. 0 means the requested operation completed (including a search that found a composite), 1 is a rejected/unconfirmed certificate or unsuccessful certificate creation, 2 is an input/I/O/numerical error. Read the result text, not just the return code. An old `.cert` may still exist after an unsuccessful new run; check the current output. Don't delete the checkpoint while it is in use. For long runs, maintain backups, prevent system sleep if desired and monitor cooling and disk space; a shutdown without graceful pause can lose work since the last save.

The binary format is unchanged from Spanish v1.4: 8-byte magic `MERS35V1`, five little-endian uint64 fields (p, position, kind, engine ID, k), fixed-width little-endian residues of `ceil(p/8)` bytes each, and an eight-byte little-endian field storing CRC32. Certificate kind=2, position=0, residues a and c. Checkpoint kind=1 (discovery) or 3 (verification), residues x,a,c. Engine IDs: MPN=0, GMP=1, FFTW=2, GWNUM=3. Certificate size is `56 + 2*ceil(p/8)` bytes. A checkpoint is `56 + 3*ceil(p/8)` bytes. At 140 million bits this is approximately 33.4 MiB per certificate and 50.1 MiB per checkpoint, before temporary copies. CRC detects ordinary file corruption, not malicious modification or authenticity. Verification rechecks the mathematical certificate; no signature or identity claim is made.

## Mathematics

Let N=2^p−1 for an odd prime exponent p. LL starts with s_0=4 and iterates T(x)=x²−2 mod N. LL says N is prime if and only if s_(p−2)=0. Exponents p=2 and p=3 are handled directly; composite exponents are rejected by exact trial division of p.

### Trial factoring

For an odd prime p, every prime divisor q of N has order of 2 modulo q equal to p, so q≡1 mod 2p. Also q≡±1 mod 8. The program examines q=2kp+1 in the configured range, rejects incompatible residue classes, and tests `2^p mod q == 1` using modular exponentiation and 128-bit intermediate products without constructing N. It excludes q≥N for small p. A proper divisor is enough; q itself need not be prime to prove compositeness. No divisor in this finite interval means only that the interval was exhausted, not that the candidate is likely prime or untested elsewhere. This is a simple precheck, not a replacement for GIMPS trial factoring or P−1.

### Construction and Jacobi

For p≥5 set m=floor(p/3)−1, b=p−2−m, k=min(5,b−1). During full LL save a=s_(b−k) and c=s_b. The verifier checks the two Jacobi symbols of a: (a+2|N)=+1, (a−2|N)=−1; then computes T^k(a) exactly and requires equality with c, excluding c=±2. Both discovery and verification use exact GMP for this filter. At k=5 and prime N, the fraction of uniformly random c values for which any admissible predecessor exists is `(2^(p-k-2)-1)/(2^p-1)`, approaching 1/128. Thus the theoretical random-c rejection rate approaches 99.21875%. This is not the probability that a candidate N is prime, nor a security guarantee against fabricated pairs: an adversary can choose a and derive c deliberately. The final exact proof is essential. For small p, k is reduced.

### Shortened deterministic criterion

Given canonical c, compute T^m(c). If it equals zero using exact arithmetic, N is prime. This criterion is independent of how the producer generated c, and the verifier need not reconstruct the beginning of LL. The number of modular squares is m, plus k filter steps and auxiliary checks. The discovery trajectory is b+m=p−2 squares. For large p, m/(p−2) tends to one third.

Proof (research manuscript argument, not a claim of novelty or peer review): for p=5, N=31. For odd p≥7 put j=m+2=floor(p/3)+1, B=2^j, so 2j≤p<3j. For every prime factor q of N, choose a root z of X²−cX+1 over F_(q²). The trace identity T^m(c)=z^(2^m)+z^(−2^m)=0 implies z has order exactly 2^j. Frobenius maps z to itself or its inverse; hence q≡±1 mod B. Every prime factor is at least B−1, and (B−1)^3>N for j≥3. If N were composite it would therefore have exactly two prime factors counted with multiplicity. Their signs modulo B must be opposite because N≡−1 mod B. Write N=(uB+1)(vB−1) with u,v positive integers. Expansion gives uvB+v−u=2^(p−j), and v−u is a multiple of B. If v≥u+B, the left side exceeds B²; if u≥v+B it is at least B² (use v≥1). Both contradict p<3j. Therefore u=v, which implies u²=2^(p−2j), impossible because p is odd. Thus N is prime. The computation must be exact, with no untrusted checkpoint shortcut.

## Arithmetic engines and limits

| Engine | Arithmetic | Recommended use |
|---|---|---|
| MPN | Exact GMP low-level limb squaring and Mersenne folding | Independent proof and smaller searches |
| GMP | Exact general multiprecision arithmetic with specialized folding | Reference and independent proof |
| FFTW | Experimental weighted FFT, multithreaded | Speed tests, provisional results |
| GWNUM | Prime95 specialized FFT and pipelined squaring | Large searches and provisional confirmation |

FFTW stops on excessive rounding error; GWNUM checks its reported error and error flags. A guard is not a proof that all preceding numerical steps were correct. No full production-grade GIMPS error-checking scheme is implemented. If GWNUM reports a numerical problem, preserve the last known good checkpoint, consider restarting fresh with `--gw-larger 1`, and verify independently. FFTW and GWNUM results are provisional even if the error diagnostic looks good. For a mathematically conclusive verification use a fresh exact engine. This may take much longer in absolute time than a professional numerical LL run; the 35% goal only compares like-for-like engines.

### Selecting an engine

**GWNUM is recommended for maximum speed** on large Mersenne candidates: its CPU-specific FFT kernels, multithreading, and modular squaring are specialized for this workload. Use `Setup_GWNUM.bat` or the manual WSL/Linux instructions above. Benchmark different thread counts on your machine.

**MPN** uses low-level GMP limb squaring and Mersenne reduction; it is exact and the default CLI engine. **GMP** uses the higher-level arbitrary-precision integer interface and serves as an exact reference. Both are suitable for independent deterministic proof under the stated criterion. **FFTW** is an alternative weighted floating-point FFT implementation, useful for performance experiments when GWNUM is unavailable; results are provisional.

### Live GWNUM performance — English v1.4.1 (November 30, 2026)

The application screenshot above documents an early full Lucas–Lehmer run with certificate capture on the author's consumer PC (16 GB RAM, as previously reported), using Mersenne66 v1.4.1 under Ubuntu/WSL2. The test exponent is **p = 136,279,841**, corresponding to the known Mersenne prime M136279841 (41,024,320 decimal digits), discovered by Luke Durant in October 2024. [GIMPS announcement](https://www.mersenne.org/primes/press/M136279841.html). This is a reproducibility example, not a new prime discovery or an official GIMPS assignment.

| Observed parameter | Value |
|---|---:|
| Software version | Mersenne66 1.4.1 (English) |
| Arithmetic engine | GWNUM 30.19 |
| FFT configuration | FMA3, 7680K, Pass1=1280, Pass2=6K, clm=1 |
| GWNUM threads | 4 |
| Approximate base engine memory (excluding temporaries) | 85.1 MiB |
| Trial factoring limit (k) | 1,362,798 (approximately 1% of p; manually selected) |
| Maximum q = 2kp+1 | 371,443,789,510,237 |
| Precheck outcome | No factor found in the selected interval |
| Full Lucas–Lehmer iterations | 136,279,839 |
| Certificate construction iterations | 90,853,227 |
| Final confirmation iterations | 45,426,612 |
| Completed iterations at capture | 304 |
| Remaining iterations at capture | 136,279,535 |
| Displayed iteration rate | **50.10 iterations/s** |
| Implied time per iteration | **19.96 ms** |
| Displayed remaining ETA | 31d 11h 31m 49s |
| Certificate status | Pending |

The memory value refers to the engine's approximate base allocation, not total process or system RAM. No factor in the chosen range does not establish primality. The screenshot does not establish that this particular run completed successfully.

#### Extrapolated computational cost (same engine, same hardware)

For a constant observed rate r = 50.10 modular squarings/s, the projected duration in days is `squarings / (r * 86400)`. For this exponent, `m = floor(p/3)-1 = 45,426,612`, and `b = p-2-m = 90,853,227`.

| Stage | Modular squarings / workload | Projected hours | Projected days |
|---|---:|---:|---:|
| Full LL / initial discovery | 136,279,839 (100%) | 755.60 | **31.48** |
| Certificate construction | 90,853,227 (~66.67%) | 503.73 | 20.99 |
| Final confirmation / shortened recurrence | 45,426,612 (~33.33%) | 251.87 | **10.49** |
| Independent verification engineering target | 35% of full LL time | 264.46 | **11.02** |
| Potential time saved at the 35% target | 65% of full LL time | 491.14 | **20.46** |

Construction and final confirmation are consecutive portions of the *same* full discovery computation; they are not additional costs on top of full LL. The shortened recurrence alone uses approximately 66.67% fewer squarings than full LL. The 35% engineering target allows a nominal margin for the Jacobi filter, certificate reading and other checks; it is not a measured overhead or runtime guarantee. Using that target, independent verification would take about 11 days rather than 31.5 days, a projected 2.86x time ratio on the same engine and hardware. The shortened recurrence alone has an approximately 3x squaring-count ratio.

The screenshot's ETA differs slightly from an extrapolation using the rounded displayed iteration rate. The estimates exclude separately timed precheck, initialization, certificate I/O, interruptions and other overhead unless reflected in the observed rate or the nominal 35% target. Only 304 LL iterations had completed at capture; performance over a full multi-week run is not established. Temperature, CPU load, FFT settings, checkpointing and numerical-error recovery may change actual duration. Both projected GWNUM confirmation times refer to numerical computations; a mathematically conclusive independent proof in this prototype requires fresh exact MPN/GMP verification, which can take much longer. No new prime, completed full test, or generated certificate is claimed for this run.

### Earlier cross-engine benchmark — Spanish v1.4

For comparison, the author previously reported a 20-iteration benchmark at p=150,000,029 on the same PC, with four GWNUM threads. The measured results were:

| Engine | Seconds per iteration | Relative throughput vs GMP |
|---|---:|---:|
| GMP | 0.851945 | 1.00x |
| MPN | 0.774415 | 1.10x |
| GWNUM 30.19 | 0.022339 | 38.14x |

The three final residues matched for this short test. GWNUM reported FMA3, FFT length 8064K, maximum error 0.195250 and approximate base memory 90.5 MiB (excluding temporaries). This is a separate historical benchmark at a different exponent, not a speed comparison measured during the English-edition run above. It illustrates why GWNUM is recommended for high-throughput large-exponent numerical computations, while MPN and GMP remain the exact verification engines. Neither short measurement establishes sustained throughput or a new primality result.

## Testing and reproducibility

After building, run:

```bash
/usr/bin/python3 test_core.py
/usr/bin/python3 test_v12.py
/usr/bin/python3 test_v13.py
/usr/bin/python3 test_progress.py
/usr/bin/python3 test_gui.py  # requires display; use xvfb-run -a on headless Linux
/usr/bin/python3 test_gwnum.py  # only after actual GWNUM linkage
```

These exercise known primes, composite controls, factoring, exact vs FFT residues, file integrity, consistent fabricated certificates, independent proof, GUI workflow, pause and resume. See `TEST_RESULTS.txt` for what was actually run for this English package. A regression suite is not an exhaustive correctness proof. The supplied M127 example allows immediate verification without searching.

## Native Windows executables (experimental build recipe)

The batch files above run Linux binaries under WSL, **not** native Windows `.exe` files. This ZIP contains no Windows executable. A separate optional MSYS2 UCRT64 build recipe and a GitHub Actions workflow are included for users who want native Windows GMP and FFTW engines plus a PyInstaller GUI. Native GWNUM linking is not configured in this recipe. The author reported downloading the successful v1.4.1 Windows build artifact from GitHub Actions and subsequently building and launching the Linux GWNUM engine in its extracted directory under WSL2. This does not establish that native Windows GWNUM is supported or that the native package has been independently validated on a clean Windows installation. Test the native artifact before redistribution.

### GitHub Actions

Upload the contents of this project (including hidden `.github/workflows/windows.yml`) to your own repository. In the Actions tab, select **Build Mersenne66 for Windows x64**, then **Run workflow**. The workflow attempts to compile engines, collect dependencies, run regressions, package a GUI and upload a ZIP artifact. Inspect the logs and download the artifact only if the job succeeds. It includes a SHA-256 listing. Do not publish untested binaries.

### Local native Windows build

Install MSYS2 from https://www.msys2.org/ and open its UCRT64 shell. Update using `pacman -Syu` (restart the shell if requested). Then:

```bash
pacman -S --needed make mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-gmp mingw-w64-ucrt-x86_64-zlib mingw-w64-ucrt-x86_64-fftw
cd /c/path/to/Mersenne66
bash build_windows.sh
```

The script collects native engines and required toolchain DLLs in `dist/Windows`. It builds generic x64 binaries rather than CPU-specific ones. To make a GUI executable, use ordinary Windows Python 3.12 with Tkinter, from the project folder in PowerShell:

```powershell
python -m pip install pyinstaller==6.16.0
python -m PyInstaller --noconfirm --clean --onefile --windowed --name Mersenne66_GUI --distpath dist/Windows gui.py
```

Keep the GUI, engine EXEs and required DLLs in the same writable directory. Test the complete distribution on a clean Windows machine. Do not assume that Visual Studio's MSVC can compile the same code without a port (the core uses GCC-style 128-bit integers and GMP/FFTW dependencies). For GWNUM use the validated WSL pathway first.

## Release notes: v1.4.1

Corrected the project, source file, executable, GUI, launcher and workflow names. The mathematical algorithms, CLI options and binary file format are unchanged. The legacy magic `MERS35V1` is intentionally retained. Do not replace files in a running installation; pause and back up local checkpoints first. Rebuild the binaries from this version.

## Project contents and distribution

- `mersenne66.c`: mathematical core, CLI, certificates, progress and recovery.
- `fft_motor.h`, `gwnum_motor.h`: optional engine adapters.
- `gui.py`: local interface; invokes the C engine as a subprocess.
- `Makefile`, `setup_wsl.sh`, `*.bat`: build and launch helpers.
- `build_windows.sh`, `.github/workflows/windows.yml`: experimental native Windows build recipe.
- `test_*.py`: reproducible regression tests; `examples/`: sample certificate.

No remote reporting is implemented by the C core or GUI. Setup contacts the configured Ubuntu package repositories; the native recipe and GitHub workflow obtain build dependencies. Review the scripts and upstream code yourself. The user chooses the exponent and manages their own results. Check GIMPS assignment/history before duplicating expensive work. For an apparent new prime, retain the certificate, independent results, engine versions and hardware/error logs and follow the project's official verification procedures before announcing a record.

Third-party components retain their respective terms. Review GMP, FFTW, zlib, GCC runtime, Python, PyInstaller and Prime95/GWNUM terms before redistribution, especially obligations associated with linked libraries. This source package does not bundle Prime95 or claim to grant rights to it. Mersenne66's original code is distributed under the MIT License (see `LICENSE`). Please credit Luis Noguera and cite the original research when using or extending this project; see `NOTICE` and `CITATION.cff`. The attribution request is not an additional condition of the MIT License.

## Independent review

This is a research prototype, not a replacement for GIMPS PRP proofs or the official Prime95 production error-checking policies. Independent mathematical review, reproducibility checks and constructive criticism are welcome.
