# BitPack | Lossless file compression in C17

[![Verification](https://github.com/SSaiSathvik/BitPack/actions/workflows/test.yml/badge.svg)](https://github.com/SSaiSathvik/BitPack/actions/workflows/test.yml) ![Stack](https://img.shields.io/badge/Language-C17-494484) [![Compress a file](https://img.shields.io/badge/Compress%20a%20file-166564)](https://ssaisathvik.github.io/#bitpack)

BitPack chooses the smallest representation for each 32 KiB block of a file. It compares Huffman coding, run-length encoding and raw storage, including the cost of the Huffman frequency table. A CRC-32 of the original bytes lets you check an archive without saving the decoded data. The engine uses the C standard library and a Windows-specific exclusive file creation routine. No compression libraries are linked.

**158 automated checks** cover 51 byte-for-byte round trips, 105 malformed archives and two attempts to overwrite existing files. [See measured sizes](RESULTS.md).

## From file to archive and back

![Recorded CLI run compressing main.c, checking CRC, restoring the file and verifying identical bytes](demo.gif)

```mermaid
flowchart TD
  A[Read up to 32 KiB] --> B[Count bytes and runs]
  B --> C[Build Huffman tree with a min-heap]
  C --> D{Smallest payload including tables}
  D -->|Raw| E[Copy bytes]
  D -->|Huffman| F[Write symbol counts and bits]
  D -->|RLE| G[Write run pairs]
  E --> H[Write block and update CRC-32]
  F --> H
  G --> H
  H -->|More data| A
  H -->|End| I[Write terminator and file checksum]
```

## Benchmark

Input | Archive bytes | Savings | Compress MiB/s | Restore MiB/s
---|---:|---:|---:|---:
Uniform random | 16,778,762 | -0.009% | 127.13 | 238.71
64 symbols | 12,683,274 | 24.402% | 53.03 | 59.06
Long runs | 263,690 | 98.428% | 197.24 | 265.07
Single symbol | 3,594 | 99.979% | 156.24 | 155.73

Each input is 16 MiB. The random sample grew by 1,546 bytes because raw blocks still need headers and a file checksum. The 64-symbol sample benefits from shorter Huffman codes. Long runs alternate 128 copies of A with 128 copies of B.

Run `python benchmark.py ./bitpack` or `python benchmark.py .\bitpack.exe` after building. Results use median throughput over five timed runs per input after one warm-up. All 24 round trips were checked byte for byte. The timer includes process startup and file I/O, with normal OS caching. These measurements cover synthetic inputs on Linux x86-64 with GCC 14.2 at `-O2`. Speeds vary by machine and workload.

## Quick start

Build with GCC and run the commands from the repository root. Use fresh output filenames each time. On Windows, you can also run `demo.cmd` after compiling to try a round trip in a temporary folder.

### Windows (PowerShell with MinGW GCC)

```powershell
gcc -std=c17 -O2 -Wall -Wextra -Wpedantic src/main.c src/huffman.c -o bitpack.exe
.\bitpack.exe compress .\src\main.c example.bpk
.\bitpack.exe test example.bpk
.\bitpack.exe decompress example.bpk restored.c
fc.exe /b .\src\main.c restored.c
python verify.py
```

### Linux

```sh
gcc -std=c17 -O2 -Wall -Wextra -Wpedantic src/main.c src/huffman.c -o bitpack
./bitpack compress src/main.c example.bpk
./bitpack test example.bpk
./bitpack decompress example.bpk restored.c
cmp src/main.c restored.c
python3 verify.py
```

Only the optional test runner requires Python 3.9+. Run it with assertions enabled.

## How the algorithm works

1. Count occurrences of each byte in the block. Push each distinct symbol into a binary min-heap.
2. Greedily merge the two lightest trees until one remains. Assign 0 to each left edge and 1 to each right edge. The prefix property lets the decoder recognize a symbol as soon as it reaches a leaf.
3. Calculate the Huffman size before encoding. For k symbols it costs 1 + 3k bytes plus the rounded-up bit count divided into bytes. RLE uses two bytes per run of up to 255 equal bytes. Keep raw bytes if neither method saves space. RLE wins a tie with Huffman when both save space.
4. Write the chosen representation and update the checksum. Decoding rebuilds the tree from the counts and checks symbol totals, padding, the checksum and end of file.

For example, ABBA has equal frequencies. A sorts first, so A gets 0 and B gets 1. The encoded bits 0110 fit into one byte, but the frequency table adds seven bytes. BitPack stores the four original bytes. With ABBA repeated 1,000 times the table still costs seven bytes and the payload needs 500 bytes. The complete archive takes 520 bytes.

For n bytes and k distinct symbols per block, heap construction and merges take O(k log k). Counting and RLE take O(n). Tree traversal and path copying take O(k + sum of code lengths). Encoding or decoding processes O(n + payload bits). Memory stays bounded independently of file size. Two 32 KiB buffers, a fixed tree and code table are reused.

## BPK1 file format

All integers use little-endian byte order. Each file begins with ASCII BPK1. Each block begins with its original length (2 bytes) followed by a mode byte.

| Mode | Payload |
|---|---|
| 0 | Original bytes |
| 1 | Distinct count minus one (1 byte), ascending symbol/count entries (1 + 2 bytes each), then MSB-first bits with zero padding |
| 2 | Run length and byte pairs until the original length is reached |

Leaves use IDs 0 through 255. Internal IDs start at 256 in creation order. Smaller IDs win weight ties. The first popped node becomes the left child. A single symbol needs no payload bits. A zero length ends the stream without a mode byte. The last four bytes hold the IEEE CRC-32 of the full original file.

## Limitations

- Single-file command-line tool. BPK1 is a custom format. It does not preserve metadata or support ZIP, folders or encryption.
- Worst-case archive size for N bytes is N + 3 × ceil(N / 32768) + 10 for regular files. Already compressed data can grow slightly.
- CRC detects accidental corruption and cannot authenticate the sender. Use trusted inputs and ensure sufficient disk space. Extraction writes before the final check and attempts to remove failed output. An interrupted process can leave partial output.
- Windows uses narrow paths. Use simple ASCII paths if a filename is unsupported.
