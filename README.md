# CLLM

**A bare-metal C unikernel for serving large language models -- no OS, no overhead.**

[![Build](https://github.com/local-llm-net/cllm/actions/workflows/build.yml/badge.svg)](https://github.com/local-llm-net/cllm/actions)
[![License](https://img.shields.io/github/license/local-llm-net/cllm)](LICENSE)
![Platform](https://img.shields.io/badge/platform-x86-blue)
![Language](https://img.shields.io/badge/language-C-lightgrey)

**[Docs](https://github.com/local-llm-net/cllm/tree/main/documentation/docs)** · **[GitHub](https://github.com/local-llm-net/cllm)** · [local-llm.net](https://www.local-llm.net) (project site and hosted docs coming soon)

> **Status:** CLLM boots on x86 (in QEMU) and serves HTTP today: `/health` answers, as shown below. Linking llama.cpp
> inference into the kernel is the open problem ([#5](https://github.com/local-llm-net/cllm/issues/5)); until then the
> inference endpoints are skeletons. See [Current Status](#current-status).

Where a typical inference server runs inside a container on top of a Linux userland and kernel, CLLM removes the OS, the container, and the userland entirely -- it boots as a Multiboot unikernel straight into an HTTP server on bare x86, with its own libc subset, e1000 NIC driver, and REST API, for a minimal attack surface and no OS overhead.

![CLLM booted headless in qemu-system-i386 with an e1000 NIC: curl -i to the forwarded /health endpoint returns HTTP/1.1 200 OK with JSON body {"status": "ok"}, and the serial log shows the kernel booting, passing self-tests and entering its network polling loop](documentation/docs/images/http-health.png)

<sub>Real output from `build/kernel.bin` built from `main`.</sub>

## What is CLLM?

CLLM is a Multiboot-compliant unikernel written in C that boots directly on bare metal (or in QEMU) and runs an HTTP server with OpenAI-style endpoints; connecting those endpoints to real LLM inference is the work in progress. It eliminates the operating system layer entirely -- the kernel *is* the application.

The kernel includes a custom libc subset, PCI bus enumeration, an Intel e1000 NIC driver, an HTTP server with REST API endpoints, and a model loading interface compatible with llama.cpp.

## Quick Start

### Run a release (no build needed)

Each [GitHub release](https://github.com/local-llm-net/cllm/releases/latest) has the kernel with a QEMU launcher and a bootable ISO:

```bash
# needs qemu-system-i386 (Debian/Ubuntu: sudo apt-get install qemu-system-x86; macOS: brew install qemu)
tar xzf cllm-<version>-i386.tar.gz && cd cllm-<version>-i386
./run-qemu.sh                       # serial console here; Ctrl-A X quits
curl -i http://localhost:8080/health   # from another terminal
```

`cllm-<version>-i386.iso` boots with legacy BIOS in QEMU, VirtualBox, VMware or on hardware with an Intel e1000 NIC. To build it yourself: `make && scripts/make-iso.sh` (needs `grub-pc-bin xorriso mtools`).

### Build from source

```bash
# Prerequisites: gcc (with -m32 support), make, qemu-system-i386
sudo apt-get install gcc gcc-multilib make qemu-system-x86

# Build and run tests
git clone --recursive https://github.com/local-llm-net/cllm.git
cd cllm
make            # builds build/kernel.bin
make test       # host-side unit tests
make run        # boots in QEMU; requires qemu-system-i386
```

Serial output appears on your terminal. Press `Ctrl-C` to stop QEMU.

`make run` forwards host port 8080 to the kernel's HTTP server, so from another terminal:

```bash
curl -i http://localhost:8080/health
```

`make test-llama` additionally needs `cmake`, `g++` and the `llama.cpp` submodule (`git submodule update --init` if you cloned without `--recursive`).

## Screenshots

Real serial output captured from `build/kernel.bin` booting in `qemu-system-i386` with an e1000 NIC (the HTTP request it then answers is shown at the top of this README). Current `main` also prints `API v1: Initialized` between `KERNEL: Network initialized` and `KERNEL: Self-tests passed`, which this capture predates. Consecutive duplicate lines (six identical PCI-device messages each) are collapsed by the `uniq` shown in the prompt:

![Serial console of the CLLM unikernel booting in QEMU: memory, VGA and terminal init, PCI enumeration, e1000 driver bring-up, self-tests passed, entering the network polling loop](documentation/docs/images/qemu-boot-serial.png)

## Make Targets

| Target | Description |
|---|---|
| `make` | Build release kernel (`build/kernel.bin`) |
| `make debug` | Build with debug symbols |
| `make run` | Build and boot in QEMU (serial on stdio) |
| `make run-vga` | Build and boot in QEMU (VGA window) |
| `make run-debug` | Build and boot paused for GDB on `:1234` |
| `make test` | Run host-side unit tests |
| `make test-llama` | Build llama.cpp and run host API test |
| `make smoke-test` | Build and boot in QEMU, check boot milestones on serial |
| `make clean` | Remove build artifacts |

## Architecture

```
+-----------------------------------------------------------+
|  QEMU / Bare Metal  (x86, Multiboot)                      |
+-----------------------------------------------------------+
|  boot.S             Multiboot entry, stack, serial init   |
|  kernel.c           Kernel main, VGA terminal, serial I/O |
|  allocator.c        Heap allocator (malloc/free)          |
|  memory.c           Memory management initialization      |
|  string.c           libc subset (snprintf, memcpy, ...)   |
|  network.c          Network init and packet loop          |
|  network/           PCI, e1000 driver, ARP, IPv4, TCP     |
|  http.c / api.c     HTTP request parser and routing       |
|  api_v1.c           OpenAI-compatible REST API skeleton   |
|  llm.c              Model loading and inference skeleton  |
+-----------------------------------------------------------+
```

The kernel boots via Multiboot, initializes serial and VGA output, brings up an e1000 network interface via PCI, and enters a packet-processing loop that serves HTTP requests. The inference endpoints are skeletons until llama.cpp is linked into the kernel.

## Project Structure

```
src/            C source files (kernel, drivers, HTTP, LLM)
include/        Header files
build/          Build scripts, linker script, artifacts
tests/          Host-side unit tests and integration helpers
documentation/  MkDocs documentation site
llama.cpp/      llama.cpp upstream submodule
```

## Current Status

The kernel builds, boots in QEMU, has a working heap allocator, a minimal TCP/IP stack serving HTTP requests, and upstream llama.cpp added as a pinned submodule with a host-side API test. An experimental C++ bridge to llama.cpp (`src/llm.cpp`) exists but is not linked into the kernel yet; the remaining blockers are listed in [tests/llama/README.md](tests/llama/README.md). The inference endpoints are therefore still skeletons, and the following capabilities are not implemented yet:

- Real LLM inference linked into the kernel binary (requires C++ runtime and OS stubs)
- GPU acceleration (CUDA/Vulkan/Metal)
- Streaming token generation

## Roadmap

- [x] Multiboot kernel with VGA + serial output
- [x] Buildable C unikernel with zero warnings
- [x] Working heap allocator (`malloc`/`free`) with coalescing
- [x] Host-side unit tests and CI smoke test
- [x] llama.cpp-compatible API skeleton (v1 endpoints)
- [x] Minimal TCP/IP stack (ARP, IPv4, TCP) and HTTP server
- [x] llama.cpp added as pinned upstream submodule with host API test
- [ ] Link llama.cpp inference into the kernel binary (requires C++ runtime + stubs)
- [ ] GPU passthrough (CUDA backend)
- [ ] Streaming token generation
- [ ] vLLM optimizations for transformer serving

## Documentation

- [Architecture Overview](documentation/docs/architecture/overview.md)
- [Getting Started](documentation/docs/getting-started.md)
- [Project Specification](documentation/docs/specification.md)
- [GPU Backend Analysis](documentation/docs/architecture/gpu-backend.md)
- [llama.cpp Integration](documentation/docs/design/llama-integration.md)
- [HTTP Server Design](documentation/docs/design/http-server.md)

## License

See [LICENSE](LICENSE) for details.

## Which local-llm.net project should I use?

| If you want to... | Use |
|---|---|
| Run local models today: a production server and in-process bindings, backed by llama.cpp | [mullama](https://github.com/local-llm-net/mullama) |
| Run many model architectures in pure Rust | [unillm](https://github.com/local-llm-net/unillm) |
| Understand GPU serving, with every inference step an inspectable micro-op | [rullur](https://github.com/local-llm-net/rullur) |
| Run GGUF models from .NET | [llmdot](https://github.com/local-llm-net/llmdot) |
| Run models on-device in a Flutter / mobile app | [llamafu](https://github.com/local-llm-net/llamafu) |
| Use a desktop app to chat with local models and your documents | [clowd](https://github.com/local-llm-net/clowd) |
| Explore an experiment: LLM inference in a bare-metal unikernel | [cllm](https://github.com/local-llm-net/cllm) |
| Learn how LLMs work by building one | [zigllm](https://github.com/local-llm-net/zigllm) |

---

## Part of the local-llm.net stack

**[local-llm.net](https://www.local-llm.net)** builds open-source LLM inference for every language and every device — *LLM inference, everywhere.* This project is one of eight:

| Project | Language | What it does |
|---|---|---|
| [mullama](https://github.com/local-llm-net/mullama) | Python · Node · Go · PHP · Rust · C | Local LLM runtime & server, drop-in Ollama alternative |
| [unillm](https://github.com/local-llm-net/unillm) | Rust | Modular pure-Rust inference runtime, 47 architectures implemented (LLaMA validated with real weights) |
| [llamafu](https://github.com/local-llm-net/llamafu) | Dart / Flutter | On-device inference for mobile apps |
| [llmdot](https://github.com/local-llm-net/llmdot) | C# / .NET | Local GGUF inference for the .NET ecosystem |
| **cllm** **(this project)** | C | Bare-metal unikernel — boots and serves HTTP; linking inference in is in progress |
| [zigllm](https://github.com/local-llm-net/zigllm) | Zig | Learn LLMs by building one, from tensors to text |
| [clowd](https://github.com/local-llm-net/clowd) | Rust / Tauri | CPU-first desktop AI assistant with document RAG and MCP tools |
| [rullur](https://github.com/local-llm-net/rullur) | Rust | Transparent inference engine, every step an inspectable micro-op |

Related: [smid](https://github.com/skelf-labs/smid), from Skelf Labs, compiles a known LLM deployment into an immutable .smid bundle under an exact-quality contract.

🌐 [www.local-llm.net](https://www.local-llm.net) · 📚 docs.local-llm.net (coming soon) · 🐙 [github.com/local-llm-net](https://github.com/local-llm-net)

---
