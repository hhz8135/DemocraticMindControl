"""Verify the original build-25480438 particle resources without writing game data."""

import argparse
from hashlib import sha256
import importlib.util
from math import isclose
from pathlib import Path
import struct
import sys


ARCHIVE = "046d4441a6dae0a9"
PULSE = 0xCB933D06C9985A06
AURA = 0x57AB76DE596A437D
AURA_PATH = "content/effects/fac_illuminate/vehicles/illuminate_ship_engine_idle_spawner"
DEFAULT_READER = Path(__file__).resolve().parents[2] / ".tools/sdk/tools/hd2_game_data.py"


def require(condition, message):
    if not condition:
        raise ValueError(message)


def load_reader(path):
    sys.dont_write_bytecode = True
    spec = importlib.util.spec_from_file_location("hd2_game_data", path)
    require(spec is not None and spec.loader is not None, f"Invalid bundle reader path: {path}")
    reader = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(reader)
    return reader


def inspect_archive(data, particle_type, material_type):
    magic, type_count, resource_count = struct.unpack("<III", data.item_bytes(ARCHIVE, 0, 12))
    require(magic == 0xF0000011, "Archive magic does not match")
    table_offset = 72 + 32 * type_count
    table = data.item_bytes(ARCHIVE, table_offset, 80 * resource_count)
    particles = {}
    materials = set()
    for index in range(resource_count):
        entry = 80 * index
        resource, resource_type, offset = struct.unpack_from("<QQQ", table, entry)
        size, stream_size, gpu_size = struct.unpack_from("<III", table, entry + 56)
        if resource_type == particle_type:
            particles[resource] = (table_offset + entry, offset, size, stream_size, gpu_size)
        if resource_type == material_type and size:
            materials.add(resource)
    require(len(particles) == 248, f"Expected 248 particles, got {len(particles)}")
    return particles, materials


def verify_payload(data, particles, resource, layout, digest):
    entry = particles[resource]
    require(entry == (*layout, 0, 0), f"Unexpected archive entry layout for {resource:016x}: {entry}")
    table_offset, offset, size, _, _ = entry
    payload = data.item_bytes(ARCHIVE, offset, size)
    require(sha256(payload).hexdigest() == digest, f"Payload SHA-256 changed for {resource:016x}")
    print(f"{resource:016x} table=0x{table_offset:x} data=0x{offset:x} size=0x{size:x} sha256={digest}")
    return payload


def billboard_systems(payload, expected_lifetime, expected_count, materials):
    version, low, high, variables, count = struct.unpack_from("<Iff8xII", payload)
    require(version == 0x73 and count == expected_count, "Unexpected particle version or system count")
    require(all(isclose(value, expected_lifetime, rel_tol=1e-7) for value in (low, high)), "Unexpected particle lifetime")
    position = 0x50 + 16 * variables
    systems = {}
    for _ in range(count):
        capacity, = struct.unpack_from("<I", payload, position)
        non_rendering, = struct.unpack_from("<I", payload, position + 0x4C)
        components, emitter, visualizer, size = struct.unpack_from("<I4xI8xII", payload, position + 0xE8)
        require(0x104 <= components <= emitter <= visualizer <= size, "Invalid particle-system offsets")
        require(position + size <= len(payload), "Particle system overruns payload")
        if not non_rendering and visualizer < size:
            absolute_visualizer = position + visualizer
            visualizer_type, = struct.unpack_from("<I", payload, absolute_visualizer)
            require(visualizer_type == 0, f"Unexpected visualizer at 0x{absolute_visualizer:x}")
            material, = struct.unpack_from("<Q", payload, absolute_visualizer + 12)
            require(material in materials, f"Missing same-archive material {material:016x}")
            systems[position] = (capacity, position + emitter, absolute_visualizer)
        position += size
    require(position == len(payload), "Particle system records do not cover the payload")
    return systems


def active_graph_values(payload, offset):
    points = struct.unpack_from("<20f", payload, offset)
    return [value for time, value in zip(points[:10], points[10:]) if 0 <= time <= 1]


def verify_billboard_color(payload, graph_offset, rgb, opacity_ends):
    kind, format_id = struct.unpack_from("<II", payload, graph_offset)
    require(kind == 0x05 and format_id >= 0x20, f"Missing billboard color graph at 0x{graph_offset:x}")
    active_opacity = active_graph_values(payload, graph_offset + 12 + 160)
    require(active_opacity and (active_opacity[0], active_opacity[-1]) == opacity_ends
            and max(active_opacity) == 1, f"Unexpected opacity curve at 0x{graph_offset:x}")
    # The purple RGB key is first. Pulse layers can shift toward blue later.
    color_offset = graph_offset + 12 + 160 + 160
    keys = struct.unpack_from("<10f", payload, color_offset)
    colors = struct.unpack_from("<30f", payload, color_offset + 40)
    require(0 <= keys[0] <= 1, f"Missing first RGB key at 0x{graph_offset:x}")
    actual_rgb = colors[:3]
    require(all(isclose(actual, expected, abs_tol=0.0001)
                for actual, expected in zip(actual_rgb, rgb)), f"Unexpected RGB at 0x{graph_offset:x}")
    return color_offset + 40


def verify_pulse(payload, materials):
    systems = billboard_systems(payload, 0.85, 8, materials)
    require(len(systems) == 6 and sum(system[0] for system in systems.values()) == 64, "Unexpected pulse particle budget")
    purple_layers = (
        (0x158, 0x300, 0x62C, (136.093, 0, 255)),
        (0x890, 0xA4C, 0xD64, (109.14, 52.6575, 255)),
        (0xFC8, 0x1194, 0x13F0, (187.374, 63.75, 255)),
        (0x17CC, 0x1984, 0x1BF4, (187.374, 63.75, 255)),
    )
    rgb_offsets = []
    for system_offset, burst_offset, graph_offset, rgb in purple_layers:
        _, emitter_start, visualizer_start = systems[system_offset]
        require(emitter_start <= burst_offset < visualizer_start <= graph_offset, "Pulse evidence is outside its system")
        burst = struct.unpack_from("<IfII", payload, burst_offset)
        require(burst == (0x0C, 0.0, 1, 1), f"Missing one-particle initial burst at 0x{burst_offset:x}")
        rgb_offsets.append(verify_billboard_color(payload, graph_offset, rgb, (0, 0)))
    print("pulse lifetime=0.85s billboards=6 purple_bursts=4 RGB_offsets=" +
          ",".join(f"0x{offset:x}" for offset in rgb_offsets))


def verify_aura(payload, materials):
    systems = billboard_systems(payload, 1e10, 4, materials)
    require(tuple(system[0] for system in systems.values()) == (3, 5, 12, 5), "Unexpected aura particle budget")
    _, emitter_start, visualizer_start = systems[0xF84]
    rate_offset = 0x125C
    graph_offset = 0x14F8
    require(emitter_start <= rate_offset < visualizer_start <= graph_offset, "Aura evidence is outside its system")
    rate = struct.unpack_from("<Iff", payload, rate_offset)
    require(rate == (0x0B, 5.0, 8.0) and active_graph_values(payload, rate_offset + 12) == [1, 1],
            "Missing continuous purple aura emission")
    rgb_offset = verify_billboard_color(payload, graph_offset, (186.15, 28.05, 221.85), (1, 0))
    scale = active_graph_values(payload, graph_offset + 12)
    require(scale and scale[0] == scale[-1] == 0 and isclose(max(scale), 0.3429, rel_tol=1e-7),
            "Unexpected normalized scale for the purple aura")
    print(f"aura lifetime=1e10s billboards=4 cap=25 purple_rate=5..8/s RGB_offset=0x{rgb_offset:x}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--game-data", type=Path, required=True, help="Installed game data directory with bundles.nxa")
    parser.add_argument("--reader", type=Path, default=DEFAULT_READER, help="Path to the SDK hd2_game_data.py bundle reader")
    args = parser.parse_args()
    try:
        reader = load_reader(args.reader)
        require(reader.murmur64(AURA_PATH.encode("ascii")) == AURA, "Aura resource path does not hash to its ID")
        data = reader.Data(args.game_data)
        particles, materials = inspect_archive(data, reader.murmur64(b"particles"), reader.murmur64(b"material"))
        print(f"archive={ARCHIVE} particle_type=0x{reader.murmur64(b'particles'):016x} particles={len(particles)}")
        pulse = verify_payload(data, particles, PULSE, (0x154A8, 0x45926C0, 0x3130),
                               "d288f61039e408b1d9ee5a0bc79cc278fc3927db8049556e9dc4763b2e92dbb6")
        verify_pulse(pulse, materials)
        aura = verify_payload(data, particles, AURA, (0x133D8, 0x43C4E70, 0x2148),
                              "3a0898f0b19ae3d6cc7352bb9a76d6db92265e8945ee388735184904faf26328")
        verify_aura(aura, materials)
    except (AssertionError, KeyError, OSError, ValueError, struct.error) as error:
        parser.exit(1, f"Particle verification failed: {error}\n")


if __name__ == "__main__":
    main()
