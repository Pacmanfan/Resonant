The first published release of Resonant: the whole application in one ZIP for 64-bit Linux, **built and verified on Ubuntu 24.04**. Nothing is installed. You extract the folder and start it.

Resonant is an exploratory studio for waves: sound, vibration, radio and light. You place sources, structures and materials in a 3D scene, run real physics, and watch the field and the energy move. The ZIP also carries **LumaForge**, a second program that turns a target image into an optic you can make.

## Download and start

Download `RESONANT-Linux-x86_64-0.2.0.zip` and `RESONANT-Linux-x86_64-0.2.0.sha256` into one folder, then:

```bash
sha256sum -c RESONANT-Linux-x86_64-0.2.0.sha256
unzip RESONANT-Linux-x86_64-0.2.0.zip
cd RESONANT-Linux-x86_64-0.2.0
./resonant
./lumaforge
```

- `./resonant --check-runtime` checks your system without opening a window.
- If a system library is missing, the launcher names it and the Ubuntu package that provides it, before anything else happens.
- The help is inside the ZIP: press F1, or open `help/index.html` in a browser. Start with *Installing the Linux ZIP*.

## What is in the ZIP

- Resonant 0.2.0 and LumaForge 0.1.0, with Qt 6.4.2, Python 3.12 and NumPy inside: no Qt, Python or other dependency has to be installed.
- The offline help (150 topics), 121 example projects and 32 demonstrations you can run yourself (`./resonant --run-demo demo-i-electric-bell`).
- The licences of all 61 components (`LICENSE`, `THIRD_PARTY_NOTICES.txt`, `licenses/`).

What is new is in the [changelog](https://github.com/Pacmanfan/Resonant/blob/v0.2.0/docs/release/CHANGELOG.md). All 41 demonstrations are also published as narrated videos in the [gallery](https://pacmanfan.github.io/Resonant/).

## The system it is for

| | |
|---|---|
| Built on | Ubuntu 24.04.5 LTS, x86-64, with GCC 13.3.0 and Qt 6.4.2, from the commit of this tag (`08e9e1a8`) |
| Verified on | Ubuntu 24.04, on this exact ZIP: the package lane passed. On the build machine, 71 checks: the archive, the runtime closure, the licences, the help, start-up, all 121 example projects and all 32 demonstrations. In a clean Ubuntu 24.04 container with only the declared system packages and no network: the runtime check, the help, the main window, 121 of 121 example projects, 32 of 32 demonstrations, the essential operations, a restart and a relocation |
| Needs | x86-64 Linux with glibc 2.38 or newer; a desktop session (X11, or Wayland with XWayland); an OpenGL 4.5 driver (Mesa 21 or newer, or the NVIDIA driver) |
| Optional | an NVIDIA GPU: CUDA is used when a driver is present, and the CPU otherwise |
| Does not run on | Ubuntu 22.04 and Debian 12: their C library is older than 2.38, and the launcher says so |

Not tested: a clean desktop with a real GPU (the clean-machine test runs in a container with Mesa's software OpenGL), a native Wayland session, and AMD GPUs.

## Licence and sources

- **Resonant** is under the GNU Lesser General Public License, version 3 (`LGPL-3.0-only`). Its source is this tag of the repository.
- **The LGPL libraries in the ZIP** (Qt, fifteen others from Ubuntu, and libquadmath inside NumPy's wheel) are unmodified, separate shared libraries that you can replace. Their corresponding sources are on this page:
  - `RESONANT-Linux-x86_64-0.2.0-lgpl-sources.tar` holds 18 Ubuntu source packages, each file checked against its `.dsc`, and the two source packages of the GCC runtime libraries inside NumPy's wheel;
  - `SOURCES.md` says which library, package and version each file belongs to;
  - `SHA256SUMS` lists the SHA-256 of every file in the archive.
- **One open point: the CUDA runtime.** The programs link NVIDIA's CUDA runtime statically. It is NVIDIA's, under the CUDA EULA, whose Attachment A allows passing it on inside an application. The LGPL asks whoever passes the package on for what a user needs to rebuild the programs with a changed Resonant, and the CUDA runtime is not Resonant's to grant that for. The owner has not yet chosen how to close this: an additional permission beside the licence, a release built without CUDA, or the CUDA runtime as a shared library. This describes the licences and is not legal advice.

## Files

| File | Size | SHA-256 |
|---|---:|---|
| `RESONANT-Linux-x86_64-0.2.0.zip` (the application) | 215.7 MB | `fdba6f7fd989ea08d4a693b9e35084104dce00e42d3e11b1e15b05697ae110f5` |
| `RESONANT-Linux-x86_64-0.2.0.sha256` (the ZIP's checksum, for `sha256sum -c`) | 98 bytes | `933ebae415d61c900f9bcc89bc6e273bda3de97345e77efc4c483cac5a694b9c` |
| `RESONANT-Linux-x86_64-0.2.0-lgpl-sources.tar` (the sources of the LGPL libraries) | 316.9 MB | `7202c59c6b9571ef86d0c2d3c6a6f2c4a53358c254f401b64e90ac47d2608bc3` |
| `SOURCES.md` (what the sources archive holds) | 6.3 kB | `2bbc2d24922daef73064ba9810686d07e9b1fa73ba6a603e73650b4114592747` |
| `SHA256SUMS` (the checksums of the files inside the sources archive) | 6.5 kB | `5096f194ab3959be3d92f7a1b61c3650f6a4ca21078775911420496fc6aae7a6` |

The record of the build and its verification: [docs/release/RELEASE_REPORT.md](https://github.com/Pacmanfan/Resonant/blob/master/docs/release/RELEASE_REPORT.md).
