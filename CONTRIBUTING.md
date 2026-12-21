# Contributing to cllm

cllm is a 32-bit x86 Multiboot unikernel in freestanding C. It boots in QEMU, brings up an e1000 NIC with its own ARP/IP/TCP stack, and serves an OpenAI-style HTTP API. Real inference inside the kernel is not linked yet (#5), so most open work is in the HTTP, JSON, networking and test code, all of which you can work on with nothing more than gcc and QEMU.

This file covers what is specific to cllm. For claiming issues, the Contributors team, mentorship, security reporting and the code of conduct, see the [org-wide contributing guide](https://github.com/local-llm-net/.github/blob/main/CONTRIBUTING.md).

## Dev setup

You need Linux (or WSL2) with:

- gcc and make (any recent gcc; CI uses the one on `ubuntu-latest`)
- `gcc-multilib`, so the host tests also run as 32-bit binaries like the kernel
- `qemu-system-x86` (provides `qemu-system-i386`) for the boot and HTTP tests
- `g++` and cmake 3.14+, only for `make test-llama`
- Python 3 for the HTTP integration test (standard library only)

On Debian or Ubuntu this is what CI installs:

```bash
sudo apt-get install -y gcc gcc-multilib g++ cmake make qemu-system-x86
git clone --recursive https://github.com/local-llm-net/cllm.git   # the submodule is only needed for make test-llama
cd cllm
```

These are the steps CI runs (`.github/workflows/build.yml`), in the same order, with rough times on a laptop:

```bash
make                                     # build/kernel.bin, -Werror (about 2 s)
make test                                # host-side unit tests (under 1 s)
make test-llama                          # builds the llama.cpp submodule on the host (about 30 s to a few minutes)
make smoke-test                          # boots the kernel in QEMU and checks boot milestones (about 12 s)
python3 tests/integration/http_smoke.py  # boots in QEMU and calls /health and the /v1 endpoints (about 2 s)
```

All five were run on a fresh clone while writing this guide. No GPU and no model file are needed for any of them. Expect 15 minutes from a clean machine to a green run, most of it package installs and the submodule clone.

To poke at it by hand: `make run` boots the kernel with host port 8080 forwarded, then `curl http://localhost:8080/health` in another terminal. `make run-debug` waits for GDB on port 1234. `make help` lists every target.

`make smoke-test` rewrites the tracked file `build/qemu_smoke.log`. Run `git checkout build/qemu_smoke.log` before you commit.

## Code map

| Path | What lives there | Start here if you want to... |
|---|---|---|
| `src/boot.S`, `build/linker.ld` | Multiboot entry point and the kernel memory layout | understand how the kernel starts (please don't change these as a side effect of other work) |
| `src/kernel.c` | `kernel_main`, VGA and serial output, boot self-tests | follow the boot sequence or add a boot milestone |
| `src/allocator.c`, `src/memory.c` | Heap allocator | debug memory use or allocation failures |
| `src/string.c`, `src/safestring.c` | The libc subset the kernel uses (no host libc in the kernel) | fix or test string functions (#22) |
| `src/http.c` | HTTP request parser and response writer | harden or fuzz request parsing (#12) |
| `src/api.c`, `src/api_v1.c` | Routing and the `/v1/*` endpoints; `build_error_response` writes OpenAI-style errors | change endpoint behaviour (#7) |
| `src/json.c` | JSON tokenizer, parser and writer | work on request and response bodies |
| `src/llm.c`, `src/llm.cpp` | Placeholder tokenize/generate, and the llama.cpp bridge (not linked into the kernel yet) | work on real inference (#5) |
| `src/network.c`, `src/network/` | Poll loop, PCI, e1000 driver, ARP, IPv4, TCP | work on the network stack (#13) |
| `include/` | Headers for all of the above | find a type or function signature |
| `build/` | `build.sh` and helper scripts that `make` calls | change compiler flags or the link step |
| `tests/host/` | Unit tests compiled for the host, run by `run_tests.sh` | add a test for hardware-independent code |
| `tests/qemu/`, `tests/integration/` | QEMU boot smoke test and the HTTP integration test | test something that needs the booted kernel |
| `tests/llama/`, `llama.cpp/` | Host-side llama.cpp build check, and the llama.cpp submodule | work on the llama.cpp bridge (don't bump the submodule unless the issue asks) |
| `documentation/` | MkDocs site sources (architecture, design, getting started) | fix or extend the docs |

[AGENTS.md](AGENTS.md) has the same layout in more detail, plus the coding conventions.

## Your first change

These are open, unclaimed code tasks that need only gcc and QEMU. Comment on the issue to claim it first.

- **#22 Host tests for `src/string.c`, and fix `strncmp`'s signed comparison.** Start in `src/string.c` (`strncmp` near the top), then copy the shape of `tests/host/test_snprintf.c` into a new `tests/host/test_string.c` and add it to `tests/host/run_tests.sh`.
- **#7 Return 503 from the inference endpoints when no model is loaded.** Start in `handle_v1_completions` and `handle_v1_chat_completions` in `src/api_v1.c`, use `build_error_response`, then update the expectations in `tests/integration/http_smoke.py`.
- **#12 Fuzz `http_parse_request` with libFuzzer.** Start from `tests/host/test_http.c`, which already builds `src/http.c` on the host, and add `tests/fuzz/fuzz_http.c` plus a `make fuzz` target (needs clang).
- **#13 Host tests for the IPv4/TCP receive path.** Start in `src/network/tcp.c` (`tcp_receive`) and stub the send functions from `src/network/ip.c` so the state machine runs without the e1000 driver.

The [roadmap board](https://github.com/orgs/local-llm-net/projects/1) has the rest.

## How to test a change

- Run `make && make test` for every change. The release build uses `-Werror`, so a new warning fails CI.
- If you touched anything that runs in the booted kernel (HTTP, API, JSON, network, allocator), also run `make smoke-test` and `python3 tests/integration/http_smoke.py`.
- Code that doesn't depend on hardware gets a host test in `tests/host/`, wired into `run_tests.sh` so `make test` and CI pick it up.
- There is no formatter. Match the style of the file you're editing. In kernel code, use the functions in `include/string.h` and `include/safestring.h`, and `safe_strcpy`/`safe_strcat` with an explicit destination size.

## What a good PR looks like

- One issue per PR, linked with `Fixes #N`.
- A description that says what changed, why, and which of the commands above you ran.
- A test that fails before the change and passes after it, when the change is a bug fix.
- No build output (`build/*.o`, `build/kernel.bin`, `build/qemu_smoke.log` changes) and no unrelated reformatting.

## Releasing

1. Move the `## [Unreleased]` entries in [CHANGELOG.md](CHANGELOG.md) under a new `## [X.Y.Z] - YYYY-MM-DD` heading.
2. Tag the release commit `vX.Y.Z` and push the tag (`git tag vX.Y.Z && git push origin vX.Y.Z`).
3. The Release workflow builds and boot-tests the kernel and ISO, then creates the GitHub Release; its notes start with that changelog section. If the section is missing, the release job fails and no release is made.

## Everything else

Claiming issues, becoming a member of the Contributors team, mentorship, design discussions and the code of conduct are covered in the [org-wide contributing guide](https://github.com/local-llm-net/.github/blob/main/CONTRIBUTING.md).

Please don't report security problems in a public issue. Use this repository's **Security** tab and choose **Report a vulnerability**. [SECURITY.md](SECURITY.md) says what to include.
