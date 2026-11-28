#!/usr/bin/env python3
"""
Nintendo DS LZ77 compressor (type 0x10).
Window size: 4096 bytes.
Output format: 4-byte header (0x10, 0x00, 0x00, 0x00) + 4-byte decompressed size (LE) + compressed data.
"""
import sys
import os
import struct
from pathlib import Path


WINDOW_SIZE = 4096
MIN_MATCH = 3
MAX_MATCH = 18  # 4-bit length + 3
MAX_OFFSET = 4095


def find_longest_match(data, pos, window_start):
    """Find the longest match in the sliding window."""
    best_len = 0
    best_offset = 0
    max_len = min(MAX_MATCH, len(data) - pos)

    if max_len < MIN_MATCH:
        return 0, 0

    # Search backwards in the window
    search_start = max(window_start, pos - WINDOW_SIZE)

    for offset in range(1, min(pos - search_start, MAX_OFFSET) + 1):
        match_len = 0
        while match_len < max_len and data[pos - offset + match_len] == data[pos + match_len]:
            match_len += 1

        if match_len >= MIN_MATCH and match_len > best_len:
            best_len = match_len
            best_offset = offset
            if match_len == MAX_MATCH:
                break

    return best_offset, best_len


def compress_lz77(data):
    """Compress data using Nintendo DS LZ77 format."""
    output = bytearray()
    pos = 0
    window_start = 0

    while pos < len(data):
        flags = 0
        flag_pos = len(output)
        output.append(0)  # Placeholder for flags byte

        for bit in range(8):
            if pos >= len(data):
                break

            offset, length = find_longest_match(data, pos, window_start)

            if length >= MIN_MATCH:
                # Back-reference: 2 bytes (12-bit offset, 4-bit length-3)
                flags |= (1 << bit)
                ref = (offset & 0x0FFF) | ((length - 3) << 12)
                output.append(ref & 0xFF)
                output.append((ref >> 8) & 0xFF)
                pos += length
            else:
                # Literal byte
                output.append(data[pos])
                pos += 1

        # Write the flags byte
        output[flag_pos] = flags

    # Create final output with header
    decompressed_size = len(data)
    header = struct.pack('<I', 0x00000010)  # LZ77 type 0x10
    header += struct.pack('<I', decompressed_size)

    return header + output


def compress_file(input_path, output_path):
    """Compress a single file."""
    with open(input_path, 'rb') as f:
        data = f.read()

    compressed = compress_lz77(data)

    with open(output_path, 'wb') as f:
        f.write(compressed)

    ratio = len(compressed) / len(data) * 100 if data else 0
    print(f"  {input_path.name}: {len(data)} -> {len(compressed)} bytes ({ratio:.1f}%)")
    return len(data), len(compressed)


def compress_directory(input_dir, output_dir, extensions=None):
    """Compress all files in a directory recursively."""
    input_path = Path(input_dir)
    output_path = Path(output_dir)

    if not input_path.exists():
        print(f"Error: Input directory {input_dir} does not exist")
        return False

    output_path.mkdir(parents=True, exist_ok=True)

    total_original = 0
    total_compressed = 0
    file_count = 0

    for file_path in input_path.rglob('*'):
        if file_path.is_file():
            if extensions and file_path.suffix.lower() not in extensions:
                continue

            rel_path = file_path.relative_to(input_path)
            out_file = output_path / rel_path
            out_file.parent.mkdir(parents=True, exist_ok=True)

            orig_size, comp_size = compress_file(file_path, out_file)
            total_original += orig_size
            total_compressed += comp_size
            file_count += 1

    if file_count > 0:
        ratio = total_compressed / total_original * 100 if total_original else 0
        print(f"\nTotal: {file_count} files, {total_original} -> {total_compressed} bytes ({ratio:.1f}%)")

    return True


def main():
    if len(sys.argv) < 3:
        print("Usage: lz77_compress.py <input> <output> [--ext .ext1 .ext2 ...]")
        print("  Compresses files using Nintendo DS LZ77 format (type 0x10)")
        print("  If input is a directory, compresses all files recursively")
        return 1

    input_arg = sys.argv[1]
    output_arg = sys.argv[2]

    extensions = None
    if '--ext' in sys.argv:
        ext_idx = sys.argv.index('--ext')
        extensions = [e.lower() if e.startswith('.') else '.' + e.lower()
                      for e in sys.argv[ext_idx + 1:]]

    input_path = Path(input_arg)
    output_path = Path(output_arg)

    if input_path.is_dir():
        return 0 if compress_directory(input_arg, output_arg, extensions) else 1
    else:
        output_path.parent.mkdir(parents=True, exist_ok=True)
        compress_file(input_path, output_path)
        return 0


if __name__ == '__main__':
    sys.exit(main())