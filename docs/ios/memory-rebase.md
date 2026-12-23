# N64 memory on iOS

The game stores addresses in 32-bit fields, so the port maps N64 memory at fixed
host addresses. On Windows and Linux those are the N64 addresses themselves. iOS
cannot map anything below `0x100000000`, so every N64 address `v` lives at
`PORT_ADDR_BASE + v`. `port/include/portaddr.h` defines the conversion and is
shared with upstream's Apple Silicon Mac build.

## What differs from macOS

| | macOS | iOS | Reason |
| --- | --- | --- | --- |
| Base | `0x100000000000` | `0x300000000` | 16 TiB is outside an iOS app's address space. |
| Reservation | One 4 GiB block | Cart, stacks and both DRAM views separately | iOS refused a 6 GB reservation. |
| Thread stacks | offset `0xA0000000` | offset `0x20000000` | The probe ran a thread there. |
| DRAM mirror | `shm_open` mapped twice | `vm_remap` | The iOS sandbox blocks `shm_open`. |

The base must be a multiple of 4 GiB. Truncating a host pointer to 32 bits then
gives the N64 address back.

## Measured on a device

`probe/` measured these on iOS 26.6.1:

- `vm_allocate` and `mmap` both fail at `0x10000000`, `0x70000000` and
  `0x80000000`.
- A window at `0x300000000` works. The cart and DRAM ranges commit, and
  `vm_remap` shares the DRAM pages in both directions.
- A thread runs on a stack at offset `0x20000000`, and its local variables
  survive a round trip through a 32-bit address.
