"""Build a benchmark USTAR with reduced PT_LOAD alignment on selected arm64 DSOs."""
import argparse
from pathlib import Path
import shutil
import struct
import tarfile


def alignment_fields(data):
    if data[:6] != b'\x7fELF\x02\x01' or len(data) < 64:
        return []
    if struct.unpack_from('<HH', data, 16) != (3, 183):
        return []
    phoff, shoff = struct.unpack_from('<QQ', data, 32)
    phsize, phnum, shsize, shnum = struct.unpack_from('<HHHH', data, 54)
    if (phsize, shsize) != (56, 64) or not shnum:
        return []
    if shoff + shsize * shnum > len(data) or phoff + phsize * phnum > len(data):
        return []
    for index in range(shnum):
        pos = shoff + index * shsize
        flags = struct.unpack_from('<Q', data, pos + 8)[0]
        align = struct.unpack_from('<Q', data, pos + 48)[0]
        if flags & 2 and align > 4096:  # SHF_ALLOC
            return []
    fields = []
    for index in range(phnum):
        pos = phoff + index * phsize
        kind, _, offset, address, _, _, _, align = struct.unpack_from('<IIQQQQQQ', data, pos)
        if kind == 7 and align > 4096:  # PT_TLS
            return []
        if kind == 1 and align == 65536:  # PT_LOAD
            if (offset - address) % align:
                return []
            fields.append(pos + 48)
    return fields


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('--size', choices=['all', 'small', 'large'], default='all')
    args = parser.parse_args()
    count = 0
    with args.source.open('rb') as original, args.output.open('xb') as output:
        shutil.copyfileobj(original, output)
        with tarfile.open(args.source, 'r:') as archive:
            for member in archive:
                if not member.isfile() or not member.name.startswith('./lib/aarch64-linux-gnu/'):
                    continue
                if '.so' not in member.name:
                    continue
                if args.size == 'small' and member.size > 1048576:
                    continue
                if args.size == 'large' and member.size <= 1048576:
                    continue
                fields = alignment_fields(archive.extractfile(member).read())
                for offset in fields:
                    output.seek(member.offset_data + offset)
                    output.write(struct.pack('<Q', 4096))
                count += bool(fields)
    print(f'{count} ELF files changed')


if __name__ == '__main__':
    main()
