<div align="center">

<img src="docs/welcome.webp" alt="SyncTalk desktop application welcome screen" width="900" />

# SyncTalk

**Chat. Connect. Synchronize.**

*A desktop communication platform that brings Operating Systems concepts to life.*

![C++17](https://img.shields.io/badge/C%2B%2B-17-7655D6?style=for-the-badge&logo=cplusplus&logoColor=white)
![Qt6](https://img.shields.io/badge/Qt-6-7655D6?style=for-the-badge&logo=qt&logoColor=white)
![Windows](https://img.shields.io/badge/Windows-x64-3178C6?style=for-the-badge)
![Linux](https://img.shields.io/badge/Linux-POSIX-3178C6?style=for-the-badge&logo=linux&logoColor=white)

[Overview](#overview) · [Architecture](#architecture) · [Quick start](#quick-start) · [Testing](#testing) · [Team](#team)

</div>

---

## Overview

SyncTalk is an Operating Systems course project that implements two independent communication mechanisms in a unified C++17 / Qt 6 desktop application. It demonstrates how processes exchange messages over a network or through synchronized shared memory, with a live dashboard that exposes the underlying communication activity.

| 🌐 Network Chat | ⚡ Local Chat |
| :--- | :--- |
| TCP client–server communication | Inter-process communication (IPC) |
| Same computer or different computers on a reachable network | Two processes on the same computer and OS account |
| Dedicated server worker thread and `select()` multiplexing | Shared memory, circular buffers and semaphores |
| Multiple connected clients | Two participants per room |

## Features

- Modern desktop interface with Light and Dark themes.
- Host / Join workflows, connection status, active users and mode switching.
- Live incoming and outgoing ring buffers with numbered slots, head/tail indicators, peak occupancy and write counters.
- Message flow chart, session duration and statistics cards.
- Bounded FIFO retry queue for local messages: 64 pending messages, retried every 100 ms.
- UTF-8 message validation, session transcript export to TXT, settings reset and About panel.
- Automated Windows build, testing and portable deployment.

## Architecture

### System 01 · Network Chat

```mermaid
flowchart LR
    A[Host UI] <-->|TCP| S[TCP server worker]
    B[Client UI] <-->|TCP| S
    C[Additional client] <-->|TCP| S
    S --- M[select multiplexing]
```

The Qt client uses `QTcpSocket`. The server runs on a dedicated worker thread and multiplexes client sockets using `select()`, rather than creating one thread per client. Messages use a fixed-size frame with a 32-byte sender field and a 256-byte text field, including terminators.

### System 02 · Local Chat

```mermaid
flowchart LR
    A[Host process] -->|Write| R1[Host to guest ring]
    R1 -->|Read| B[Guest process]
    B -->|Write| R2[Guest to host ring]
    R2 -->|Read| A
    S1[empty / full / mutex] --- R1
    S2[empty / full / mutex] --- R2
```

Each direction has its own 16-slot circular buffer. The producer reserves an empty slot, acquires the binary semaphore, writes the frame, releases synchronization resources and notifies the receiver. The consumer reserves a full slot, reads under mutual exclusion and returns the slot to the empty pool.

| Primitive | Purpose |
| --- | --- |
| `empty` | Counting semaphore tracking available slots |
| `full` | Counting semaphore tracking readable slots |
| `mutex` | Binary semaphore protecting the critical section |
| `head` / `tail` | Next read / write positions |
| `peak` | Highest recorded occupancy during the room lifetime |

Windows uses named file mappings, semaphores and an auto-reset event. Linux uses POSIX shared memory, named semaphores and message queues. Monitor empty/full values are derived from ring occupancy; they are not direct semaphore queries. Ring statistics include protocol frames, while chat statistics exclude them.

## Quick start

> [!IMPORTANT]
> The source archive does not include a prebuilt executable. Build once to generate `Windows-x64`, or obtain that complete folder from a teammate who has already built it.

### Option A — Run without VS Code

Open `Windows-x64/SyncTalk.exe` directly in File Explorer. Keep all DLLs and plugin directories beside the executable. Copy the **entire** folder to another Windows x64 computer, not just the EXE.

### Option B — First-time Windows setup

Install [MSYS2](https://www.msys2.org/) using its default location `C:\msys64`. Open **MSYS2 MINGW64** (not UCRT64 or the plain MSYS shell).

Update packages:

```bash
pacman -Syu
```

If prompted to close the terminal, reopen MINGW64 and run the update again. Install the toolchain and dependencies:

```bash
pacman -S --needed mingw-w64-x86_64-gcc mingw-w64-x86_64-binutils mingw-w64-x86_64-cmake mingw-w64-x86_64-ninja mingw-w64-x86_64-qt6-base mingw-w64-x86_64-qt6-svg mingw-w64-x86_64-qt6-tools mingw-w64-x86_64-python
```

Extract the project. Open the inner `SyncTalk` folder in VS Code and choose **Terminal → New Terminal → PowerShell**. If the terminal is in the outer extracted folder, run:

```powershell
cd SyncTalk
```

Confirm the script is present:

```powershell
Test-Path .\Run-SyncTalk.ps1
```

Build, test and generate the portable distribution:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\Run-SyncTalk.ps1 -Test -BuildOnly
```

Launch:

```powershell
.\Windows-x64\SyncTalk.exe
```

The script configures CMake, builds with Ninja, runs CTest when requested, invokes Qt deployment and collects transitive DLL dependencies. It checks for `platforms/qwindows.dll` before publishing the portable folder.

### Run again later

No rebuild is needed if the source has not changed. From the project directory:

```powershell
.\Windows-x64\SyncTalk.exe
```

Open a second instance with the same command, or double-click the executable again. After changing source code, close running instances and rebuild:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\Run-SyncTalk.ps1 -Test -BuildOnly
```

To build, deploy and launch in one step:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\Run-SyncTalk.ps1
```

For a non-default MSYS2 installation, adjust the path:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\Run-SyncTalk.ps1 -Toolchain 'D:/msys64/mingw64' -Test -BuildOnly
```

### Option C — Ubuntu (22.04 or newer)

From the source directory:

```bash
sudo apt update
sudo apt install build-essential cmake ninja-build qt6-base-dev qt6-svg-dev python3
cmake -S . -B build/ubuntu -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/ubuntu
ctest --test-dir build/ubuntu --output-on-failure
./build/ubuntu/SyncTalk
```

For a later launch, repeat only the last command. For the Linux IPC demonstration:

```bash
./build/ubuntu/ipc_demo
```

## Using SyncTalk

| Scenario | First instance | Second instance |
| --- | --- | --- |
| Local IPC | Local Chat · Host · `general` | Local Chat · Join · `general` |
| TCP on one computer | Network Chat · Host · port `8080` | Network Chat · Join · `127.0.0.1:8080` |
| TCP on two computers | Network Chat · Host · port `8080` | Network Chat · Join · host IPv4 and port `8080` |

Use different display names, start the host first, then join. Send messages in both directions and open **System Monitor**. For a third TCP participant, open another instance and join the same server.

For two physical computers, connect both to a trusted LAN. On the host, find the Wi-Fi or Ethernet IPv4 address:

```powershell
ipconfig
```

On the client, test connectivity (replace the example address with the actual host IPv4):

```powershell
Test-NetConnection 192.168.1.5 -Port 8080
```

If blocked, allow the host executable and selected TCP port on the private network, scoped to the local subnet. Do not disable the firewall. Local IPC does not work across separate computers.

## System Monitor

| Indicator | Interpretation |
| --- | --- |
| Sent / Received | Chat messages submitted / received locally |
| Pending | Local messages waiting for transport capacity |
| Used / Empty | Occupied / available ring slots |
| Peak / Writes | Historical maximum occupancy / successful frame writes |
| Message Flow | Recent activity sampled every two seconds |
| Server worker | TCP worker and routing activity |

A live ring can return to zero almost immediately after consumption. Peak and write counters preserve evidence of earlier activity. **Sent means submitted, not confirmed delivery.**

## Testing

Run the Windows build command with `-Test` or execute the following after building:

```powershell
$env:Path = "C:\msys64\mingw64\bin;$env:Path"
ctest --test-dir build/windows --output-on-failure
```

| Test | Coverage |
| --- | --- |
| `tcp_integration` | TCP framing and routing |
| `local_integration` | Cross-process IPC, FIFO, full buffer, wraparound and peak |
| `gui_integration` | GUI workflows and monitor assertions |
| `local_gui_process` | Local GUI across processes |
| `posix_mqueue_demo` | Linux-only producer/consumer demonstration |

Linux core tests were reported as 3/3 passed in the project changelog. The team reports successful testing of the current application on Windows; a fresh CTest log and clean-machine deployment record should accompany the final submission for independently reproducible evidence.

### Troubleshooting

| Symptom | Action |
| --- | --- |
| Script does not exist | Enter the inner `SyncTalk` directory |
| Missing Qt SVG | Install `mingw-w64-x86_64-qt6-svg` in MINGW64 |
| Qt platform plugin error | Rebuild the portable folder; keep `platforms/qwindows.dll` and all DLLs |
| Waiting for peer | Join the identical local room from a second process |
| TCP connection fails | Check host, IP, port, firewall and LAN isolation |
| Portable folder cannot be replaced | Close all running SyncTalk instances before rebuilding |

## Project structure

```text
SyncTalk/
├── assets/                 SVG icons
├── include/                C++ interfaces
├── src/                    TCP, IPC, session and GUI implementation
├── tests/                  Integration tests and IPC demo
├── docs/                   Technical documentation
├── synctalk.qss            Light theme
├── dark.qss                Dark theme
├── CMakeLists.txt          Build configuration
├── Run-SyncTalk.ps1        Windows build and deployment
├── CHANGELOG.md            Release history
├── build/                  Generated build output
└── Windows-x64/            Generated portable distribution
```

## Design boundaries

SyncTalk is an educational LAN/IPC application, not a production messaging service. It does not implement durable chat history, delivery acknowledgments, encryption or latency benchmarking. A process killed while holding a semaphore may strand the room; reconnecting with a fresh room token is not recovery of in-flight messages. Export saves the current transcript manually.

## Documentation

- [Final guide and discussion preparation](docs/FINAL-GUIDE.md)
- [Implementation details](docs/IMPLEMENTATION.md)
- [Testing documentation](docs/TESTING.md)
- [Source update and acceptance checks](docs/UPDATE.md)
- [Changelog](CHANGELOG.md)

## Team

<div align="center">

| Mayar | Malak | Heba | Mohamed | Shehab |
| :---: | :---: | :---: | :---: | :---: |
| ميار | ملك | هبه | محمد | شهاب |

**Operating Systems · Academic Project · 2026**

<img src="docs/signature.svg" alt="SyncTalk signature" width="340" />

*Built together. Connected by design.*

</div>
