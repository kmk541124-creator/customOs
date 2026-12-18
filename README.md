# customOs

A hobby x86 operating system for my home server, written from scratch in C and x86 assembly without any standard library. It boots through GRUB, drives an Intel e1000 network card, and runs its own TCP/IP stack with a small HTTP server.

> 한국어 README: [README.ko.md](README.ko.md)

## Why

I wanted to practice C and assembly, and to understand how an operating system and a network stack really work by building one myself instead of only reading about it.

## Features

| Area | What's implemented |
| --- | --- |
| Boot | Multiboot header, stack setup, GDT with flat code/data segments |
| Interrupts | IDT, PIC remapped to vector 32+, handlers for CPU exceptions 0–31, PIT timer at 100Hz |
| Display & input | VGA text mode with colors, scrolling and cursor; PS/2 keyboard with Shift |
| Memory | Paging (first 4MB identity-mapped), 1MB heap with `kmalloc`/`kfree` (first-fit, block splitting, free-block coalescing) |
| Devices | PCI bus scan, e1000 driver with MMIO and DMA RX/TX descriptor rings (8 each) |
| Networking | Ethernet → ARP → IPv4 → ICMP (ping) → UDP (echo on port 7) → TCP (3-way handshake, up to 8 connections, FIN teardown) → HTTP server |
| DHCP | DISCOVER / OFFER / REQUEST / ACK to obtain IP and gateway automatically |
| Shell | `help`, `clear`, `uptime`, `ip`, `ping <ip>`, `conns` |

The HTTP server on port 80 returns a page with the system uptime and request count, and a 404 page for unknown paths.

## Boot sequence

1. GRUB loads the kernel via the Multiboot header in `boot.s`, which sets up a stack and calls `kernel_main`.
2. GDT and IDT are installed, the PIC is remapped, and the PIT timer starts.
3. Paging is enabled and the heap is initialized.
4. The PCI bus is scanned, the e1000 NIC is mapped and its DMA rings are set up.
5. A DHCP request is sent, then the kernel enters its main loop: `hlt` until the next interrupt, poll the NIC receive ring, and process keyboard input.

Interrupt handlers only collect data (for example, the keyboard IRQ pushes into a ring buffer). All real work runs in the main loop.

## Project structure

| File | Description |
| --- | --- |
| `boot.s` | Multiboot header and entry point |
| `isr.s` | CPU exception stubs |
| `kernel.c` | Kernel: GDT/IDT, paging, heap, drivers, network stack, shell |
| `linker.ld` | Linker script |

## Build and run

Requirements: an `i686-elf` cross toolchain (`i686-elf-as`, `i686-elf-gcc`) and QEMU.

```sh
i686-elf-as boot.s -o boot.o
i686-elf-as isr.s -o isr.o
i686-elf-gcc -c kernel.c -o kernel.o -std=gnu99 -ffreestanding -O2 -Wall -Wextra
i686-elf-gcc -T linker.ld -o myos.bin -ffreestanding -O2 -nostdlib boot.o isr.o kernel.o -lgcc
```

```sh
qemu-system-i386 -kernel myos.bin -nic user,hostfwd=udp::5555-:7
```

`hostfwd` forwards UDP port 5555 on the host to the echo service on port 7, because QEMU's user-mode network blocks incoming connections by default.

## Notable bugs I fixed

- **Triple fault when enabling paging** — the page directory pointed to an invalid table. Fixed by identity-mapping the kernel region.
- **Page fault on e1000 register access** — the NIC's BAR0 (`0xFEBC0000`) was outside the mapped 4MB. Fixed with `map_mmio` and by enabling Bus Master in the PCI Command register for DMA.
- **IRQ0 colliding with exception 8 (Double Fault)** — fixed by remapping the PIC to start at `0x20`.
- **Link error from `= {0}`** — GCC emits a `memset` call that doesn't exist without libc. Fixed by moving the array to global scope (zeroed in `.bss`).
- **DHCP OFFER never received** — the IPv4 filter dropped broadcasts due to a `||`/`&&` mix-up.

## Status

Tested on QEMU. Not yet run on real home-server hardware.
