"""BLE LE1M PET01 encoder and optional PC-to-Pluto transmitter.

Default: offline generation only. --tx explicitly enables the RF backend.
All packet octets use the value convention whose bits are serialized LSB first.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import math
from pathlib import Path
import random
import struct
import time
import zlib

import numpy as np

ACCESS_ADDRESS = 0x8E89BED6
ADDRESS = "CA:17:9E:8D:57:F0"
BT = 0.5
MODULATION_INDEX = 0.5
BIT_RATE = 1_000_000
SPS = 8
GUARD_BITS = 2
MAGIC = b"BLEIQ01\0"
BUNDLE_HEADER = struct.Struct("<8s7I")
FREQUENCIES = {37: 2_402_000_000, 38: 2_426_000_000, 39: 2_480_000_000}
LO_READBACK_TOLERANCE_HZ = 10


def bits_lsb(data: bytes) -> list[int]:
    return [(byte >> bit) & 1 for byte in data for bit in range(8)]


def pack_lsb(bits: list[int]) -> bytes:
    if len(bits) % 8:
        raise ValueError("Bit count must be a multiple of eight")
    return bytes(sum(bit << j for j, bit in enumerate(bits[i:i + 8]))
                 for i in range(0, len(bits), 8))


def crc24(data: bytes, initial: int = 0x555555) -> bytes:
    """Core Vol 6 B 3.1.1: feed PDU LSB first, emit register MSB first."""
    state = initial
    for bit in bits_lsb(data):
        feedback = ((state >> 23) & 1) ^ bit
        state = (state << 1) & 0xFFFFFF
        if feedback:
            state ^= 0x00065B
    return pack_lsb([(state >> i) & 1 for i in range(23, -1, -1)])


def whiten(data: bytes, channel: int) -> bytes:
    if not 0 <= channel <= 39:
        raise ValueError("BLE channel must be in 0..39")
    state = channel | 0x40
    result = []
    for bit in bits_lsb(data):
        output = state & 1
        result.append(bit ^ output)
        state >>= 1
        if output:
            state ^= 0x44
    return pack_lsb(result)


def reference_check() -> None:
    """Official Core 6.1 Vol 6 C 4.2.1 vector (transmission-order bits)."""
    pdu = bytes.fromhex("42 09 A6 A5 A4 A3 A2 C1 01 02 03")
    crc_bits = "101101010010110111010111"
    white_bits = (
        "00101001001100110100011110100001101111111011111011000010"
        "01110010010110001110010100110101111101111111001110100101"
    )
    if bits_lsb(crc24(pdu)) != [int(b) for b in crc_bits]:
        raise RuntimeError("Official advertising CRC vector failed")
    if bits_lsb(whiten(pdu + crc24(pdu), 38)) != [int(b) for b in white_bits]:
        raise RuntimeError("Official advertising whitening vector failed")


def address_octets(address: str) -> bytes:
    parts = address.split(":")
    if len(parts) != 6 or any(len(part) != 2 for part in parts):
        raise ValueError("Use address form CA:17:9E:8D:57:F0")
    try:
        displayed = bytes(int(part, 16) for part in parts)
    except (ValueError, OverflowError) as exc:
        raise ValueError("Invalid hexadecimal address") from exc
    value = int.from_bytes(displayed, "big")
    random_part = value & ((1 << 46) - 1)
    if value >> 46 != 3 or random_part in (0, (1 << 46) - 1):
        raise ValueError("Address must satisfy static-random address rules")
    return displayed[::-1]


def build_pdu(name: str = "PET01", address: str = ADDRESS) -> bytes:
    encoded = name.encode("utf-8")
    if not 1 <= len(encoded) <= 29 or "\0" in name:
        raise ValueError("Name must contain 1..29 UTF-8 bytes, without NUL")
    ad = bytes((1 + len(encoded), 0x09)) + encoded
    payload = address_octets(address) + ad
    return bytes((0x42, len(payload))) + payload


def packet(name: str = "PET01", address: str = ADDRESS, channel: int = 37) -> tuple[bytes, bytes]:
    if channel not in FREQUENCIES:
        raise ValueError("This legacy advertiser supports channels 37/38/39")
    pdu = build_pdu(name, address)
    prefix = b"\xAA" + ACCESS_ADDRESS.to_bytes(4, "little")
    return prefix + whiten(pdu + crc24(pdu), channel), pdu


def gaussian_kernel(sps: int = SPS) -> np.ndarray:
    if sps not in (4, 8, 16):
        raise ValueError("Samples per symbol must be 4, 8 or 16")
    # h(t) proportional to exp(-t^2/(2*sigma^2)); B is the -3 dB bandwidth.
    sigma_bits = math.sqrt(math.log(2)) / (2 * math.pi * BT)
    sigma_samples = sigma_bits * sps
    radius = math.ceil(4 * sigma_samples)
    positions = np.arange(-radius, radius + 1, dtype=np.float64)
    kernel = np.exp(-0.5 * (positions / sigma_samples) ** 2)
    return kernel / kernel.sum()


def modulate(bits: list[int], sps: int = SPS) -> tuple[np.ndarray, int]:
    """Gaussian-filter NRZ symbols, integrate frequency into continuous phase.

    Two symbol guards hold the endpoint frequency. Their raised-cosine
    envelope ramps are outside the BLE packet, preserving the preamble.
    """
    if not bits or any(bit not in (0, 1) for bit in bits):
        raise ValueError("Provide a nonempty binary sequence")
    kernel = gaussian_kernel(sps)
    radius = len(kernel) // 2
    nrz = np.repeat(np.asarray(bits, dtype=np.float64) * 2 - 1, sps)
    shaped = np.convolve(np.pad(nrz, (radius, radius), mode="edge"), kernel, mode="valid")
    guard = GUARD_BITS * sps
    frequency_control = np.concatenate((np.full(guard, -1.0 if bits[0] == 0 else 1.0),
                                        shaped,
                                        np.full(guard, -1.0 if bits[-1] == 0 else 1.0)))
    phase = np.cumsum(math.pi * MODULATION_INDEX / sps * frequency_control)
    envelope = np.ones(len(phase))
    ramp = np.sin(np.linspace(0, math.pi / 2, guard)) ** 2
    envelope[:guard] = ramp
    envelope[-guard:] = ramp[::-1]
    iq = envelope * np.exp(1j * phase)
    return iq.astype(np.complex64), guard


def sc16(iq: np.ndarray, amplitude: int = 16384) -> np.ndarray:
    if not 1 <= amplitude <= 30000:
        raise ValueError("Amplitude must be in 1..30000")
    result = np.empty((len(iq), 2), dtype="<i2")
    result[:, 0] = np.rint(iq.real * amplitude).astype(np.int16)
    result[:, 1] = np.rint(iq.imag * amplitude).astype(np.int16)
    return result


class BurstScheduler:
    """Sample-clock scheduling: 100 ms + fresh pseudo-random 0..10 ms/event."""

    def __init__(self, burst: np.ndarray, sample_rate: int, seed: int | None = None):
        self.burst = np.asarray(burst, dtype=np.complex64)
        self.sample_rate = sample_rate
        self.rng = random.Random(seed)
        self.position = 0
        self.next_start = 0
        self.events_completed = 0
        self.last_completed_start = None
        self.base = sample_rate // 10
        self.jitter = sample_rate // 100
        if len(burst) >= self.base:
            raise ValueError("Burst is longer than advertising interval")

    def block(self, count: int) -> np.ndarray:
        if count < 1:
            raise ValueError("Block size must be positive")
        end = self.position + count
        result = np.zeros(count, dtype=np.complex64)
        while self.next_start < end:
            burst_end = self.next_start + len(self.burst)
            left = max(self.position, self.next_start)
            right = min(end, burst_end)
            if right > left:
                result[left - self.position:right - self.position] = self.burst[left - self.next_start:right - self.next_start]
            if burst_end > end:
                break
            self.last_completed_start = self.next_start
            self.events_completed += 1
            self.next_start += self.base + self.rng.randint(0, self.jitter)
        self.position = end
        return result


def export_bundle(path: Path, name: str = "PET01", address: str = ADDRESS,
                  channel: int = 37, sps: int = SPS) -> dict:
    reference_check()
    wire, pdu = packet(name, address, channel)
    iq, guard = modulate(bits_lsb(wire), sps)
    raw = sc16(iq).tobytes()
    header = BUNDLE_HEADER.pack(MAGIC, BIT_RATE * sps, channel, sps, len(iq),
                                guard, len(wire), zlib.crc32(raw))
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(header + raw)
    manifest = {
        "format": "BLEIQ01: 36-byte little-endian header + interleaved signed-16 LE IQ",
        "name": name, "address": address, "channel": channel,
        "center_frequency_hz": FREQUENCIES[channel], "sample_rate_hz": BIT_RATE * sps,
        "bit_rate": BIT_RATE, "bt": BT, "modulation_index": MODULATION_INDEX,
        "sigma_over_Tb": math.sqrt(math.log(2)) / (2 * math.pi * BT),
        "pdu_hex": pdu.hex(" ").upper(), "crc_octets_lsb_hex": crc24(pdu).hex(" ").upper(),
        "packet_after_whitening_hex": wire.hex(" ").upper(),
        "packet_bytes": len(wire), "packet_duration_us": len(wire) * 8,
        "guard_samples_each_side": guard, "burst_samples": len(iq),
        "gaussian_taps": len(gaussian_kernel(sps)), "iq_peak_scale": 16384,
        "bundle_sha256": hashlib.sha256(path.read_bytes()).hexdigest(),
        "official_crc_whitening_vector": "PASS: Core 6.1 Vol 6 Part C 4.2.1",
        "hardware_verified": False,
    }
    path.with_suffix(".json").write_text(json.dumps(manifest, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    return manifest


def load_bundle(path: Path) -> tuple[np.ndarray, dict]:
    data = path.read_bytes()
    if len(data) < BUNDLE_HEADER.size:
        raise ValueError("Truncated BLEIQ header")
    magic, rate, channel, sps, count, guard, frame_bytes, checksum = BUNDLE_HEADER.unpack_from(data)
    raw = data[BUNDLE_HEADER.size:]
    if (magic != MAGIC or channel not in FREQUENCIES or sps not in (4, 8, 16)
            or rate != sps * BIT_RATE or count > 262144 or guard != GUARD_BITS * sps
            or not 8 <= frame_bytes <= 47 or count != frame_bytes * 8 * sps + 2 * guard
            or len(raw) != count * 4 or zlib.crc32(raw) != checksum):
        raise ValueError("Invalid BLEIQ layout, parameters or integrity checksum")
    pairs = np.frombuffer(raw, dtype="<i2").reshape(-1, 2)
    iq = (pairs[:, 0].astype(np.float32) + 1j * pairs[:, 1].astype(np.float32)).astype(np.complex64)
    return iq, {"sample_rate": rate, "channel": channel, "sps": sps,
                "count": count, "guard": guard, "frame_bytes": frame_bytes}


def host_transmit(path: Path, uri: str | None, seconds: float, gain: float) -> None:
    if seconds < 0 or not math.isfinite(seconds) or not -89.75 <= gain <= 0:
        raise ValueError("Use finite seconds >=0 and gain in -89.75..0 dB")
    try:
        import adi
    except ImportError as exc:
        raise RuntimeError("Install requirements-host.txt and the libiio runtime for PC transmission") from exc
    burst, info = load_bundle(path)
    radio = None
    lo_powerdown = None
    try:
        radio = adi.Pluto(uri=uri) if uri else adi.Pluto()
        radio.tx_hardwaregain_chan0 = -89.75
        # Use the public IIO context: the native player may have powered TX LO
        # down on exit. Setting its frequency alone does not turn it back on.
        phy = radio.ctx.find_device("ad9361-phy")
        lo = phy.find_channel("altvoltage1", True) if phy is not None else None
        if lo is None:
            raise RuntimeError("Pluto TX LO channel is unavailable")
        if "powerdown" in lo.attrs:
            lo_powerdown = lo.attrs["powerdown"]
            lo_powerdown.value = "1"
        radio.tx_enabled_channels = [0]
        radio.sample_rate = info["sample_rate"]
        radio.tx_rf_bandwidth = 2_000_000
        radio.tx_lo = FREQUENCIES[info["channel"]]
        radio.tx_cyclic_buffer = False
        if int(radio.sample_rate) != info["sample_rate"]:
            raise RuntimeError("Pluto sample-rate readback differs from the generated waveform")
        requested_lo = FREQUENCIES[info["channel"]]
        actual_lo = int(radio.tx_lo)
        print(f"TX LO readback: requested={requested_lo} Hz actual={actual_lo} Hz "
              f"tolerance=+/- {LO_READBACK_TOLERANCE_HZ} Hz", flush=True)
        if actual_lo <= 0 or abs(actual_lo - requested_lo) > LO_READBACK_TOLERANCE_HZ:
            raise RuntimeError(f"TX LO readback mismatch: requested={requested_lo} Hz "
                               f"actual={actual_lo} Hz tolerance=+/- {LO_READBACK_TOLERANCE_HZ} Hz")
        scheduler = BurstScheduler(burst, info["sample_rate"])
        target = math.ceil(seconds * info["sample_rate"]) if seconds else None
        block_size = 32768
        radio.tx(np.zeros(block_size, dtype=np.complex64))
        if lo_powerdown is not None:
            lo_powerdown.value = "0"
        radio.tx_hardwaregain_chan0 = gain
        print(f"TX {FREQUENCIES[info['channel']]} Hz, {info['sample_rate']} IQ/s; Ctrl+C stops", flush=True)
        while target is None or scheduler.position < target:
            radio.tx(scheduler.block(block_size))
        # Drain previously queued payload through subsequent zero blocks.
        for _ in range(4):
            radio.tx(np.zeros(block_size, dtype=np.complex64))
        time.sleep(4 * block_size / info["sample_rate"])
        print(f"Scheduled events: {scheduler.events_completed}; RF timing/RX not measured")
    finally:
        if radio is not None:
            try:
                radio.tx_hardwaregain_chan0 = -89.75
            finally:
                try:
                    if lo_powerdown is not None:
                        lo_powerdown.value = "1"
                finally:
                    radio.tx_destroy_buffer()


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--name", default="PET01")
    parser.add_argument("--address", default=ADDRESS)
    parser.add_argument("--channel", type=int, choices=tuple(FREQUENCIES), default=37)
    parser.add_argument("--sps", type=int, choices=(4, 8, 16), default=8)
    parser.add_argument("--output", type=Path, default=Path(__file__).parent / "dist/pet01-ch37.bleiq")
    parser.add_argument("--tx", action="store_true", help="Explicitly enable PC-controlled transmission")
    parser.add_argument("--uri", help="For example ip:192.168.2.1; omitted uses device discovery")
    parser.add_argument("--seconds", type=float, default=30, help="0 runs until Ctrl+C")
    parser.add_argument("--gain", type=float, default=-40, help="Pluto attenuation setting, not calibrated dBm")
    args = parser.parse_args()
    try:
        report = export_bundle(args.output, args.name, args.address, args.channel, args.sps)
        print(json.dumps(report, indent=2, ensure_ascii=False))
        print(f"Bundle: {args.output.resolve()}", flush=True)
        if args.tx:
            host_transmit(args.output, args.uri, args.seconds, args.gain)
        else:
            print("OFFLINE ONLY: no radio opened; use --tx to transmit, or copy the bundle to Pluto.")
    except KeyboardInterrupt:
        print("Stopped; TX buffer cleanup requested.")
    except (ValueError, RuntimeError, OSError) as exc:
        parser.exit(1, f"ERROR: {exc}\n")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
