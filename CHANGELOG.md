# Changelog

All notable changes to this project are documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Fixed

- `http_generate_response` checks that the status line fits in the caller's
  buffer before copying it, and rejects a NULL or zero-length buffer.
- `Content-Length: 0` is treated as a present header (new
  `has_content_length` field), so bytes after the headers are not taken as the
  body.
- `strncmp` compares bytes as unsigned, so strings with bytes above 0x7F
  sort correctly.

## [0.1.0] - 2026-12-16

First release.

### Added

- A bare-metal x86 unikernel that boots under multiboot (QEMU, or a GRUB ISO)
  and serves HTTP over an Intel e1000 NIC with its own minimal TCP/IP stack;
  `/health` answers.
- Release downloads: the multiboot kernel with a `run-qemu.sh` launcher, and a
  bootable GRUB ISO, with `SHA256SUMS.txt` and build provenance attestations.
- An experimental llama.cpp inference bridge and host-side llama.cpp test
  build. Linking inference into the kernel is not done yet, so the inference
  endpoints are skeletons.
- `make` targets for building, host unit tests, a QEMU boot smoke test and an
  HTTP integration test.

### Fixed

- HTTP parses every request header, including the last one, and waits for the
  request body.
- Received IP packets are trimmed to the IP total length.
- `vsnprintf` supports flags, width, precision and length modifiers.
- The v1 API context is initialized at boot.

[Unreleased]: https://github.com/local-llm-net/cllm/compare/v0.1.0...HEAD
[0.1.0]: https://github.com/local-llm-net/cllm/releases/tag/v0.1.0
