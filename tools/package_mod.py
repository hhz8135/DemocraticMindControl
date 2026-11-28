"""Write and inspect the release archive using only the Python standard library."""

import argparse
import hashlib
import struct
import zipfile
from pathlib import Path


ADDON = Path('src/democratic_mind_control.lua')
DISCOVERY = b'mods/local/democratic_mind_control'
ADDON_PREFIX = b'-- HD2-Addon: '
PATCH = Path('data/9ba626afa44a3aa3.patch_0')
COMPANIONS = tuple(Path(str(PATCH) + suffix) for suffix in ('.gpu_resources', '.stream'))
EXPORTS = {
    b'hellforge_mod_init',
    b'democratic_mind_control_frame_v1',
    b'democratic_mind_control_visual_ack_v1',
}
DLL = Path('democratic_mind_control.dll')


def require(condition, message):
    if not condition:
        raise ValueError(message)


def murmur64a(data):
    multiplier = 0xC6A4A7935BD1E995
    mask = (1 << 64) - 1
    value = len(data) * multiplier & mask
    whole = len(data) - len(data) % 8
    for (block,) in struct.iter_unpack('<Q', data[:whole]):
        block = block * multiplier & mask
        block = (block ^ (block >> 47)) * multiplier & mask
        value = (value ^ block) * multiplier & mask
    if whole != len(data):
        value = (value ^ int.from_bytes(data[whole:], 'little')) * multiplier & mask
    value = (value ^ (value >> 47)) * multiplier & mask
    return value ^ (value >> 47)


def addon_hash(source):
    header = source.partition(b'\n')[0].rstrip(b'\r')
    require(header == ADDON_PREFIX + DISCOVERY, 'Invalid Bingus addon discovery header')
    name = murmur64a(header[len(ADDON_PREFIX):])
    require(name == 0x5E6D343BE216FA2B, 'Discovery name hash differs from independently checked value')
    return name


def write_patch(root):
    source = (root / ADDON).read_bytes()
    name = addon_hash(source)
    lua_type = murmur64a(b'lua')
    archive_size = 192 + ((8 + len(source) + 15) & ~15)
    archive = bytearray(archive_size)
    struct.pack_into('<III', archive, 0, 0xF0000011, 1, 1)
    struct.pack_into('<Q', archive, 32, archive_size)
    struct.pack_into('<QII2I', archive, 80, lua_type, 1, 0, 16, 16)
    struct.pack_into('<QQQ', archive, 104, name, lua_type, 192)
    struct.pack_into('<5I', archive, 160, len(source) + 8, 0, 0, 16, 16)
    struct.pack_into('<II', archive, 192, len(source), 2)
    archive[200:200 + len(source)] = source
    (root / PATCH).parent.mkdir(exist_ok=True)
    (root / PATCH).write_bytes(archive)
    for companion in COMPANIONS:
        (root / companion).write_bytes(b'')


def verify_patch(root, destination):
    archive = (root / PATCH).read_bytes()
    require(len(archive) >= 208 and len(archive) % 16 == 0, 'Invalid Stingray archive length')
    require(struct.unpack_from('<III', archive) == (0xF0000011, 1, 1), 'Invalid Stingray magic or resource count')
    require(struct.unpack_from('<Q', archive, 32)[0] == len(archive), 'Invalid archive declared size')
    lua_type, count, flags, type_align, type_stream_align = struct.unpack_from('<QIIII', archive, 80)
    require((lua_type, count, flags, type_align, type_stream_align) == (0xA14E8DFA2CD117E2, 1, 0, 16, 16),
            'Invalid type record')
    name, resource_type, start, stream_offset, gpu_offset = struct.unpack_from('<5Q', archive, 104)
    require((resource_type, start, stream_offset, gpu_offset) == (lua_type, 192, 0, 0), 'Invalid Lua resource record')
    length, stream_size, gpu_size, align, stream_align = struct.unpack_from('<5I', archive, 160)
    require((stream_size, gpu_size, align, stream_align) == (0, 0, 16, 16), 'Invalid Lua resource companion fields')
    source_length, version = struct.unpack_from('<II', archive, start)
    require(version == 2 and source_length > 0 and length == source_length + 8,
            'Invalid Lua payload header')
    end = start + length
    require(len(archive) - end in range(16) and not any(archive[end:]), 'Invalid Lua payload bounds or padding')
    recovered = archive[start + 8:end]
    require(name == addon_hash(recovered), 'Packed resource name does not hash to its discovery path')
    expected = (root / ADDON).read_bytes()
    sha256 = hashlib.sha256(recovered).hexdigest()
    require(sha256 == hashlib.sha256(expected).hexdigest(), 'Packed Lua source differs from ZIP source by SHA-256')
    for companion in COMPANIONS:
        require((root / companion).stat().st_size == 0, f'Non-empty patch companion: {companion}')
    destination.write_bytes(recovered)
    print(f'PASS Bingus archive, MurmurHash64A {name:016x}, Lua SHA-256 {sha256}, empty companions')


def verify_exports(path):
    image = path.read_bytes()
    require(image[:2] == b'MZ', 'Missing PE DOS signature')
    pe, = struct.unpack_from('<I', image, 60)
    require(64 <= pe <= len(image) - 24 and image[pe:pe + 4] == b'PE\0\0', 'Invalid PE signature')
    machine, count, _, _, _, opt_size, flags = struct.unpack_from('<HHIIIHH', image, pe + 4)
    optional = pe + 24
    sections = optional + opt_size
    require(machine == 0x8664 and count > 0 and opt_size >= 120 and flags & 0x2000 and
            sections + 40 * count <= len(image) and struct.unpack_from('<H', image, optional)[0] == 0x20B,
            'Expected an x64 PE32+ DLL')

    def rva(address, size):
        for index in range(count):
            virtual, raw_size, raw = struct.unpack_from('<III', image, sections + 40 * index + 12)
            delta = address - virtual
            if 0 <= delta <= raw_size - size and raw + delta + size <= len(image):
                return raw + delta, raw + raw_size
        raise ValueError(f'PE RVA 0x{address:x} falls outside file-backed sections')

    directories, export_rva, export_size = struct.unpack_from('<III', image, optional + 108)
    require(directories > 0 and export_rva > 0 and export_size >= 40, 'Missing PE export directory')
    export = rva(export_rva, export_size)[0]
    functions, names, addr_table, name_table, ordinal_table = struct.unpack_from('<5I', image, export + 20)
    require(functions == names == len(EXPORTS), 'Unexpected PE export count')
    addr_table = rva(addr_table, 4 * functions)[0]
    name_table = rva(name_table, 4 * names)[0]
    ordinal_table = rva(ordinal_table, 2 * names)[0]
    actual = set()
    for index in range(names):
        name_rva, = struct.unpack_from('<I', image, name_table + 4 * index)
        name_at, limit = rva(name_rva, 1)
        end = image.find(b'\0', name_at, limit)
        require(end > name_at, 'Invalid PE export name')
        actual.add(image[name_at:end])
        ordinal, = struct.unpack_from('<H', image, ordinal_table + 2 * index)
        require(ordinal < functions, 'Invalid PE export ordinal')
        target, = struct.unpack_from('<I', image, addr_table + 4 * ordinal)
        require(target and not export_rva <= target < export_rva + export_size, 'Export is empty or forwarded')
        rva(target, 1)
    require(actual == EXPORTS, f'PE export names differ: {sorted(actual)}')
    print('PASS x64 PE32+ exports ' + ', '.join(name.decode('ascii') for name in sorted(actual)))


def pack(root, archive_path, members):
    with zipfile.ZipFile(archive_path, 'x', compression=zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
        for name in members:
            archive.write(root / name, name)


def reopen(archive_path, destination, members):
    with zipfile.ZipFile(archive_path) as archive:
        actual = archive.namelist()
        require(len(actual) == len(members) and set(actual) == set(members), f'Unexpected ZIP members: {actual}')
        archive.extractall(destination, members)
    verify_exports(destination / DLL)
    verify_patch(destination, destination / 'recovered-addon.lua')


def compare_visuals(root, baseline):
    with zipfile.ZipFile(baseline) as archive:
        for member in (ADDON, PATCH, *COMPANIONS):
            require((root / member).read_bytes() == archive.read(member.as_posix()),
                    f'{member} differs from the v0.2.2 ZIP baseline')
    print('PASS v0.2.2 byte comparison for Lua and all three patch members')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest='command', required=True)
    commands.add_parser('patch').add_argument('root', type=Path)
    compare = commands.add_parser('compare-visuals')
    compare.add_argument('root', type=Path)
    compare.add_argument('baseline', type=Path)
    for command in ('pack', 'reopen'):
        sub = commands.add_parser(command)
        sub.add_argument('root', type=Path)
        sub.add_argument('archive', type=Path)
        sub.add_argument('members', nargs='+')
    args = parser.parse_args()
    try:
        if args.command == 'patch':
            write_patch(args.root)
        elif args.command == 'compare-visuals':
            compare_visuals(args.root, args.baseline)
        elif args.command == 'pack':
            pack(args.root, args.archive, args.members)
        else:
            reopen(args.archive, args.root, args.members)
    except (OSError, ValueError, KeyError, struct.error, zipfile.BadZipFile) as error:
        parser.exit(1, f'Packaging validation failed: {error}\n')


if __name__ == '__main__':
    main()
