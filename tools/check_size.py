#!/usr/bin/env python3
"""Validate ROM/RAM/VRAM/NitroFS size against DS/DSi hardware limits."""
import argparse
import pathlib
import subprocess
import sys
import os

# Hardware limits (bytes)
DS_ROM_LIMIT = 16 * 1024 * 1024        # 16 MB
DSI_ROM_LIMIT = 32 * 1024 * 1024       # 32 MB
DS_RAM_LIMIT = 4 * 1024 * 1024         # 4 MB
DSI_RAM_LIMIT = 16 * 1024 * 1024       # 16 MB
VRAM_LIMIT = 640 * 1024                # 640 KB (DS/DSi VRAM)

# Section groups
ROM_SECTIONS = ['.text', '.data', '.rodata', '.init', '.fini', '.ARM.extab', '.ARM.exidx']
RAM_SECTIONS = ['.bss', '.data', '.sbss', '.sdata']


def run_arm_size(elf_path):
    """Run arm-none-eabi-size and parse output."""
    try:
        result = subprocess.run(
            ['arm-none-eabi-size', '-A', str(elf_path)],
            capture_output=True, text=True, check=True
        )
    except FileNotFoundError:
        sys.exit("ERROR: arm-none-eabi-size not found in PATH")
    except subprocess.CalledProcessError as e:
        sys.exit(f"ERROR: arm-none-eabi-size failed: {e.stderr}")

    sections = {}
    for line in result.stdout.splitlines():
        parts = line.split()
        if len(parts) >= 2 and parts[0] in ROM_SECTIONS + RAM_SECTIONS:
            sections[parts[0]] = int(parts[1])
    return sections


def get_nitrofs_size(nitrofs_path):
    """Get total size of NitroFS directory in bytes."""
    if not nitrofs_path or not os.path.isdir(nitrofs_path):
        return 0
    total = 0
    for root, dirs, files in os.walk(nitrofs_path):
        for f in files:
            fp = os.path.join(root, f)
            try:
                total += os.path.getsize(fp)
            except OSError:
                pass
    return total


def estimate_vram_usage(source_dir):
    """Static analysis: estimate max VRAM usage from texture uploads."""
    # Scan source for texture upload patterns
    vram_estimate = 0
    texture_sizes = {}

    # Known texture sizes from asset catalog (conservative upper bounds)
    # These are typical max sizes seen in the codebase
    known_patterns = {
        'TEX_SIZE_128x128': 128 * 128 * 2,   # 16-bit = 32 KB
        'TEX_SIZE_256x256': 256 * 256 * 2,   # 16-bit = 128 KB
        'TEX_SIZE_512x512': 512 * 512 * 2,   # 16-bit = 512 KB
        'TEX_SIZE_64x64': 64 * 64 * 2,       # 16-bit = 8 KB
        'TEX_SIZE_32x32': 32 * 32 * 2,       # 16-bit = 2 KB
    }

    # Scan for glTexImage2D / glTexSubImage2D calls with size parameters
    for root, dirs, files in os.walk(source_dir):
        for f in files:
            if f.endswith('.c') or f.endswith('.h'):
                fp = os.path.join(root, f)
                try:
                    with open(fp, 'r', encoding='utf-8', errors='ignore') as fh:
                        content = fh.read()
                except OSError:
                    continue

                # Look for texture dimension constants
                import re
                for match in re.finditer(r'glTex(Image|SubImage)2D\s*\([^)]*(\d+)\s*,\s*(\d+)', content):
                    try:
                        w = int(match.group(2))
                        h = int(match.group(3))
                        # Assume 16-bit color (RGB555/RGB5A3)
                        texture_sizes[f'{w}x{h}'] = w * h * 2
                    except (ValueError, IndexError):
                        pass

    # Conservative estimate: sum of largest textures that could be resident simultaneously
    # Based on typical scene: 1 model preview (512x512) + UI textures (2x 128x128) + font
    if texture_sizes:
        sorted_sizes = sorted(texture_sizes.values(), reverse=True)
        # Assume top 3 largest could be resident
        vram_estimate = sum(sorted_sizes[:3])
    else:
        # Fallback: known max from codebase analysis
        vram_estimate = 512 * 1024  # 512 KB conservative estimate

    return vram_estimate


def format_bytes(b):
    """Format bytes as human-readable string."""
    for unit in ['B', 'KB', 'MB', 'GB']:
        if b < 1024:
            return f"{b:.1f} {unit}"
        b /= 1024
    return f"{b:.1f} TB"


def check_limits(sections, nitrofs_size, vram_estimate, target='ds'):
    """Check all size limits and return (passed, messages)."""
    passed = True
    messages = []

    # ROM size
    rom_size = sum(sections.get(s, 0) for s in ROM_SECTIONS)
    rom_limit = DSI_ROM_LIMIT if target == 'dsi' else DS_ROM_LIMIT
    rom_pct = (rom_size / rom_limit) * 100
    status = "OK" if rom_size <= rom_limit else "EXCEEDS LIMIT"
    if rom_size > rom_limit:
        passed = False
    messages.append(f"  ROM (.text+.data+.rodata+...): {format_bytes(rom_size)} / {format_bytes(rom_limit)} ({rom_pct:.1f}%) [{status}]")

    # NitroFS size
    remaining_rom = rom_limit - rom_size
    nitrofs_pct = (nitrofs_size / remaining_rom * 100) if remaining_rom > 0 else 100
    status = "OK" if nitrofs_size <= remaining_rom else "EXCEEDS REMAINING ROM"
    if nitrofs_size > remaining_rom:
        passed = False
    messages.append(f"  NitroFS:                     {format_bytes(nitrofs_size)} / {format_bytes(remaining_rom)} remaining ({nitrofs_pct:.1f}%) [{status}]")

    # Total ROM (code + NitroFS)
    total_rom = rom_size + nitrofs_size
    total_pct = (total_rom / rom_limit) * 100
    status = "OK" if total_rom <= rom_limit else "EXCEEDS LIMIT"
    if total_rom > rom_limit:
        passed = False
    messages.append(f"  TOTAL ROM:                   {format_bytes(total_rom)} / {format_bytes(rom_limit)} ({total_pct:.1f}%) [{status}]")

    # RAM usage
    ram_size = sum(sections.get(s, 0) for s in RAM_SECTIONS)
    ram_limit = DSI_RAM_LIMIT if target == 'dsi' else DS_RAM_LIMIT
    ram_pct = (ram_size / ram_limit) * 100
    status = "OK" if ram_size <= ram_limit else "EXCEEDS LIMIT"
    if ram_size > ram_limit:
        passed = False
    messages.append(f"  RAM (.bss+.data+.sbss+...):  {format_bytes(ram_size)} / {format_bytes(ram_limit)} ({ram_pct:.1f}%) [{status}]")

    # VRAM usage (static estimate)
    vram_pct = (vram_estimate / VRAM_LIMIT) * 100
    status = "OK" if vram_estimate <= VRAM_LIMIT else "EXCEEDS LIMIT"
    if vram_estimate > VRAM_LIMIT:
        passed = False
    messages.append(f"  VRAM (static estimate):      {format_bytes(vram_estimate)} / {format_bytes(VRAM_LIMIT)} ({vram_pct:.1f}%) [{status}]")

    return passed, messages


def main():
    parser = argparse.ArgumentParser(description='Check ROM/RAM/VRAM/NitroFS size limits')
    parser.add_argument('elf', type=pathlib.Path, help='Path to ARM9 ELF file')
    parser.add_argument('nitrofs', type=pathlib.Path, nargs='?', default=pathlib.Path('nitrofs'),
                        help='Path to NitroFS directory')
    parser.add_argument('--target', choices=['ds', 'dsi'], default='ds',
                        help='Target platform (default: ds)')
    parser.add_argument('--source', type=pathlib.Path, default=pathlib.Path('source'),
                        help='Source directory for VRAM static analysis')
    parser.add_argument('--json', action='store_true', help='Output JSON for CI')
    args = parser.parse_args()

    if not args.elf.exists():
        sys.exit(f"ERROR: ELF file not found: {args.elf}")

    sections = run_arm_size(args.elf)
    nitrofs_size = get_nitrofs_size(args.nitrofs)
    vram_estimate = estimate_vram_usage(args.source)

    passed, messages = check_limits(sections, nitrofs_size, vram_estimate, args.target)

    if args.json:
        import json
        output = {
            'target': args.target,
            'rom_bytes': sum(sections.get(s, 0) for s in ROM_SECTIONS),
            'nitrofs_bytes': nitrofs_size,
            'total_rom_bytes': sum(sections.get(s, 0) for s in ROM_SECTIONS) + nitrofs_size,
            'ram_bytes': sum(sections.get(s, 0) for s in RAM_SECTIONS),
            'vram_estimate_bytes': vram_estimate,
            'passed': passed,
            'details': messages
        }
        print(json.dumps(output, indent=2))
    else:
        print(f"Size check for {args.target.upper()} target:")
        for msg in messages:
            print(msg)
        print()
        if passed:
            print("✓ All size checks PASSED")
        else:
            print("✗ Size check FAILED: one or more limits exceeded")
            sys.exit(1)


if __name__ == '__main__':
    main()