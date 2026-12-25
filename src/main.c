#include "huffman.h"
#include <stdio.h>
#include <string.h>
#include <inttypes.h>
#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
#include <sys/stat.h>
#endif

enum { RAW, HUFF, RUN };
static Tree tree;
static uint8_t data[BLOCK], packed[BLOCK];
static uint64_t counts[3], total, archive;
static uint32_t table[256], crc = UINT32_MAX;

static void checksum(unsigned n) {
    for (unsigned i = 0; i < n; ++i)
        crc = table[(crc ^ data[i]) & 255] ^ (crc >> 8);
}

static void putnum(FILE *f, uint32_t x, int bytes) {
    while (bytes--) {
        fputc((int)(x & 255), f);
        x >>= 8;
    }
}

static int getnum(FILE *f, uint32_t *x, int bytes) {
    *x = 0;
    for (int i = 0; i < bytes; ++i) {
        int c = fgetc(f);
        if (c == EOF) return 0;
        *x |= (uint32_t)c << (8*i);
    }
    return 1;
}

/* Stop as soon as the run stream cannot win against raw storage. */
static unsigned runs(unsigned n) {
    unsigned p = 0;
    for (unsigned i = 0; i < n;) {
        unsigned j = i+1;
        while (j < n && j-i < 255 && data[j] == data[i]) ++j;
        if (p+2 >= n) return n;
        packed[p++] = (uint8_t)(j-i);
        packed[p++] = data[i];
        i = j;
    }
    return p;
}

static int compress(FILE *in, FILE *out) {
    fwrite("BPK1", 1, 4, out);
    archive = 10; /* magic + terminator + CRC */
    unsigned n;
    while ((n = (unsigned)fread(data, 1, BLOCK, in))) {
        unsigned freq[256] = {0}, k = 0;
        for (unsigned i = 0; i < n; ++i)
            if (!freq[data[i]]++) ++k;
        build(&tree, freq);
        unsigned h = 1 + 3*k + (bit_cost(&tree, freq)+7)/8;
        unsigned r = runs(n);
        int mode = h < r ? HUFF : r < n ? RUN : RAW;
        putnum(out, n, 2);
        fputc(mode, out);
        if (mode == HUFF) {
            fputc((int)k-1, out);
            for (int s = 0; s < 256; ++s) if (freq[s]) {
                fputc(s, out);
                putnum(out, freq[s], 2);
            }
            encode(&tree, data, n, packed);
            fwrite(packed, 1, h-1-3*k, out);
        } else {
            fwrite(mode == RUN ? packed : data, 1, r, out);
        }
        if (ferror(out)) return 0;
        checksum(n);
        total += n;
        archive += 3 + (mode == HUFF ? h : r);
        ++counts[mode];
    }
    putnum(out, 0, 2);
    putnum(out, ~crc, 4);
    return !ferror(in) && !ferror(out);
}

static int unpack_tree(FILE *in, unsigned n) {
    unsigned freq[256] = {0}, sum = 0;
    int k = fgetc(in)+1, prev = -1;
    for (int j = 0; j < k; ++j) {
        int s = fgetc(in);
        uint32_t f;
        if (s <= prev || !getnum(in, &f, 2) || !f || f > n-sum) return 0;
        freq[s] = f;
        sum += f;
        prev = s;
    }
    if (sum != n) return 0;
    build(&tree, freq);
    unsigned bits = bit_cost(&tree, freq), bytes = (bits+7)/8;
    if (bytes >= n || fread(packed, 1, bytes, in) != bytes) return 0;
    if (!decode(&tree, packed, bits, data, n)) return 0;
    for (unsigned i = 0; i < n; ++i)
        if (!freq[data[i]]--) return 0;
    archive += 1 + 3*(unsigned)k + bytes;
    return 1;
}

static int extract(FILE *in, FILE *out) {
    char magic[4];
    uint32_t n, expected;
    if (fread(magic, 1, 4, in) != 4 || memcmp(magic, "BPK1", 4)) return 0;
    archive = 10;
    for (;;) {
        if (!getnum(in, &n, 2) || n > BLOCK) return 0;
        if (!n) break;
        int mode = fgetc(in);
        if (mode == RAW) {
            if (fread(data, 1, n, in) != n) return 0;
            archive += n;
        } else if (mode == RUN) {
            for (unsigned i = 0; i < n;) {
                int run = fgetc(in), byte = fgetc(in);
                if (run <= 0 || (unsigned)run > n-i || byte == EOF) return 0;
                memset(data+i, byte, (unsigned)run);
                i += (unsigned)run;
                archive += 2;
            }
        } else if (mode == HUFF) {
            if (!unpack_tree(in, n)) return 0;
        } else return 0;
        checksum(n);
        if (out && fwrite(data, 1, n, out) != n) return 0;
        total += n;
        archive += 3;
        ++counts[mode];
    }
    return getnum(in, &expected, 4) && expected == ~crc &&
           fgetc(in) == EOF && !ferror(in);
}

static FILE *create_new(const char *path) {
#ifdef _WIN32
    int fd = _open(path, _O_WRONLY|_O_CREAT|_O_EXCL|_O_BINARY, _S_IREAD|_S_IWRITE);
    if (fd < 0) return NULL;
    FILE *f = _fdopen(fd, "wb");
    if (!f) { _close(fd); remove(path); }
    return f;
#else
    return fopen(path, "wbx");
#endif
}

int main(int argc, char **argv) {
    int check = argc == 3 && !strcmp(argv[1], "test");
    int pack = argc == 4 && !strcmp(argv[1], "compress");
    if (!check && !pack && !(argc == 4 && !strcmp(argv[1], "decompress"))) {
        puts("BitPack 1.0 | Sai Sathvik Suragani\n"
             "bitpack compress INPUT ARCHIVE\nbitpack test ARCHIVE\n"
             "bitpack decompress ARCHIVE OUTPUT");
        return 2;
    }
    for (unsigned i = 0; i < 256; ++i) {
        uint32_t v = i;
        for (int b = 0; b < 8; ++b) v = (v>>1) ^ ((v&1) ? 0xedb88320u : 0);
        table[i] = v;
    }
    FILE *in = fopen(argv[2], "rb");
    if (!in) { perror("Cannot read input"); return 1; }
    FILE *out = check ? NULL : create_new(argv[3]);
    if (!check && !out) {
        perror("Cannot create output (choose a new path)");
        fclose(in);
        return 1;
    }
    int ok = pack ? compress(in,out) : extract(in,out);
    if (fclose(in)) ok = 0;
    if (out && fclose(out)) ok = 0;
    if (!ok) {
        if (out && remove(argv[3])) perror("Cannot clean up partial output");
        fputs("Operation failed. Check archive integrity and file I/O.\n", stderr);
        return 1;
    }
    printf("%s | original %" PRIu64 " B | archive %" PRIu64 " B",
           pack ? "Compressed" : check ? "Verified" : "Restored", total, archive);
    if (total) printf(" | savings %.2f%%", 100.0*(1.0-(double)archive/(double)total));
    printf("\nBlocks | raw %" PRIu64 " | Huffman %" PRIu64 " | RLE %" PRIu64
           " | CRC32 %08" PRIX32 "\n", counts[0],counts[1],counts[2],~crc);
    return 0;
}
