"""Index complete pages of regular tar members for the fork reuse experiment."""
import argparse
import mmap
import struct
import tarfile

BUCKETS = 1 << 17
PAGE = 4096


def bucket_number(image, offset):
    value = 0
    for word in range(0, 512, 73):
        sample, = struct.unpack_from("<Q", image, offset + word * 8)
        value = ((value ^ sample) * 1099511628211) & 0xffffffffffffffff
    value ^= value >> 32
    return (value ^ (value >> 17)) % BUCKETS


def arrays(image, members):
    buckets = {}
    for member in members:
        if not member.isfile():
            continue
        end = member.offset_data + member.size
        for offset in range(member.offset_data, end - PAGE + 1, PAGE):
            if offset > 0xffffffff:
                raise ValueError("archive offset exceeds the experimental index width")
            entries = buckets.setdefault(bucket_number(image, offset), {})
            if len(entries) < 16:
                entries.setdefault(image[offset:offset + PAGE], offset)
    starts = [0]
    offsets = []
    for index in range(BUCKETS):
        offsets.extend(buckets.get(index, {}).values())
        starts.append(len(offsets))
    return starts, offsets


def emit(output, name, values):
    print(f"static const uint32_t {name}[] = {{", file=output)
    for pos in range(0, len(values), 16):
        print(",".join(map(str, values[pos:pos + 16])) + ",", file=output)
    print("};", file=output)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive")
    parser.add_argument("header")
    args = parser.parse_args()
    with open(args.archive, "rb") as disk, mmap.mmap(disk.fileno(), 0, access=mmap.ACCESS_READ) as image:
        with tarfile.open(args.archive, "r:") as members:
            starts, offsets = arrays(image, members)
    with open(args.header, "w") as output:
        emit(output, "origin_starts", starts)
        emit(output, "origin_offsets", offsets)
