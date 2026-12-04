# Executing epoll readiness operations in sequence

This experiment replaces the generated readiness callback for one table entry with a straight-line implementation. It keeps provider reads and writes in their existing order, including the separate report call when an entry is ready, generation tracking and one-shot disarming. The prototype is a change to the extracted OCaml for measurement. Rebuilding the experimental control reproduced its image byte for byte. [Callback change](seq.patch).

Six VMs per platform and descriptor type ran the same [eventfd and socketpair probe](../../epoll-width.c). Each series checked 1,024 waits per condition in both the initial and a nested PID namespace. In the nested namespace with eight registered socketpairs, an empty wait fell from 2.68 to 2.41 µs, and a wait returning one readable descriptor fell from 3.34 to 2.94 µs. Apple took 0.15 and 0.18 µs respectively. [Measurements by descriptor count](width.csv).

Four one-vCPU, 4 GiB VMs per configuration then ran the headless JavaScript fixture 16 times with a fresh Chromium profile each time. Warm time is the median across launches 2–16. Memory is the median of the four host VM process lifetime peaks. All 192 launches returned 42 and exited successfully.

| Configuration | Warm startup | Host peak |
|---|---:|---:|
| Kykeon control | 345.1 ms | 1,020.6 MiB |
| Sequential callback | 344.6 ms | 1,024.1 MiB |
| Apple Container | 203.5 ms | 705.1 MiB |

In a separate four-VM batch per guest, the sequential callback reduced median retired instructions per warm launch from 3.787 billion to 3.747 billion, about 1.1%. The measured saving did little for whole-browser time or footprint. [Persistent launches](persistent.csv) and [hardware counts](cpu.csv).
