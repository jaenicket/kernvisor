# Step-by-step move to Rust: proposals

**English** · [Deutsch](../geplant/rust.md)

**Status:** Draft. The kernel currently consists of C and some assembly.

## Goal

Rust prevents most memory errors, such as accesses beyond the end of a buffer, at compile time and stops the remaining range errors at run time. This helps most where KernVisor accepts data from outside: from the network, from USB sticks and from the VMs.

Google reports far fewer memory errors in Android's Rust code than in its C and C++ code, and focuses mainly on [Rust in new code rather than rewriting old code](https://blog.google/security/rust-in-android-move-fast-fix-things/).

## Three approaches

| | A: Part by part | B: Only new code in Rust | C: Rewrite everything |
|---|---|---|---|
| Principle | replace one C module after another | existing C stays, new features are written in Rust | a new kernel alongside the old one |
| Usable | after every step | always | only at the end |
| Benefit | grows with every module | only for new parts | greatest, but late |
| Risk | low, each module is checked against the old one | low | high, proven parts are lost |
| Effort | medium, easy to divide | low | very high |

**Recommendation:** A and B together. Exposed modules move one after another, and new work such as the [cluster](cluster.md) is written in Rust from the start.

## Suggested order

1. **Trial with `zip.c`** (compression and decompression). The module is small, has only two public functions and its own test, `zip_test.py`. This will show how well speed, size and the build process fit.
2. **Untrusted files and disks:** `fat.c`, `ntfs.c`, `ova.c`. All of them have tests with deliberately damaged data.
3. **New features**, above all the cluster.
4. **Network:** `nas.c`, `move.c`, `ip6.c`, `net.c` and the requests in `web.c`.
5. **VM devices:** `e1000.c`, `ahci.c`, `pcdev.c`, `flash.c`. Here the data comes from the guest.
6. **Core:** `vm.c`, `mem.c`, `vmx.c`, `svm.c` last or not at all. They work directly with the hardware and need many unchecked places (`unsafe`) in Rust too, so the gain is smallest there.

`boot.S` stays assembly. BearSSL and the TPM reference remain third-party C libraries.

## How Rust fits into the kernel

- **Target `x86_64-unknown-none`:** It is intended for programs without an operating system and, like today's C code, does without [floating-point registers and the red zone](https://doc.rust-lang.org/rustc/platform-support/x86_64-unknown-none.html).
- **Integration:** Rust is compiled as a library and linked by the existing `Makefile`. A small experiment with Rust 1.100 and a checksum function could be linked with freestanding C this way.
- **Narrow boundary:** Every module keeps its current public functions. `unsafe` appears only there, with a justification for each place.
- **Memory:** Fixed buffers at first, as today, so no dynamic memory.
- **Errors:** A panic in Rust would hit the entire host. Modules therefore report errors as return values, and damaged data must never trigger a panic.
- **Stable version:** Only features of stable Rust, with a pinned version. Interrupt entry points therefore stay in `boot.S`.
- **Third-party packages:** none at first. Everything can still be built without the internet.

## Checks per module

- The old and new versions receive the same inputs and must deliver the same results.
- All existing tests of the module run unchanged, including those with damaged data.
- The Rust part is at most 10 % slower than the C module. This is a suggested starting value.
- Only then is the C version removed.

## What Rust does not solve

Logic errors, timing problems with the hardware and errors in `unsafe` code remain possible. Tests and trials on real hardware remain important. The build also needs a second tool, and for a while the project will use two languages.

## Decision after the trial

After step 1, compare speed, kernel size, build time and readability. If the result is convincing, step 2 follows. Otherwise `zip.c` stays as it is.
