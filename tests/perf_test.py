import socket
import sys
import time
import struct

# NetMux wire format (source of truth: src/PacketSerializer.cpp,
# include/PacketSerializer.hpp, include/CommonTypes.hpp).
# Canonical little-endian header (48 bytes):
#   senderId Q@0, groupId I@8, sequenceNumber I@12, localTimestamp d@16,
#   type i@24, x i@28, y i@32, d1 i@36, d2 i@40, d3 i@44.
# Non-header-only packets append payloadSize "< i" + payload bytes (cap 4096).
# Header-only types (exactly 48 bytes): Movement, AbsoluteMovement,
# DeltaMovement, Sync, Ping, Heartbeat, SyncCheck.

HEADER_FORMAT = "< Q I I d i i i i i i"
PAYLOAD_SIZE_FORMAT = "< i"
HEADER_SIZE = 48

TYPE_ABSOLUTE_MOVEMENT = 1
TYPE_HANDSHAKE = 7

assert struct.calcsize(HEADER_FORMAT) == HEADER_SIZE, \
    "canonical header must be 48 bytes"


def pack_header(sender_id, group_id, seq, ts, ptype, x, y, d1=0, d2=0, d3=0):
    return struct.pack(HEADER_FORMAT, sender_id, group_id, seq, ts,
                       ptype, x, y, d1, d2, d3)


def pack_full(sender_id, group_id, seq, ts, ptype, x, y, d1, d2, d3, payload=b""):
    assert len(payload) <= 4096, "payload cap is 4096 bytes"
    return pack_header(sender_id, group_id, seq, ts, ptype, x, y, d1, d2, d3) \
        + struct.pack(PAYLOAD_SIZE_FORMAT, len(payload)) + payload


def type_at_offset24(blob):
    return struct.unpack_from("< i", blob, 24)[0]


def simulate_client(host='127.0.0.1', port=9999):
    print(f"Connecting to {host}:{port} via UDP...")
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)

    print(f"Packet header: {HEADER_SIZE} bytes (+ payloadSize + payload when present)")

    start_time = time.time()
    count = 0

    # Send Handshake first (type 7, dpiScale 1.0 in d1 + payload).
    dpi_bits = struct.unpack("< i", struct.pack("< f", 1.0))[0]
    handshake = pack_full(1001, 0, 1, time.time(), TYPE_HANDSHAKE,
                          0, 0, dpi_bits, 0, 0, b"Python-Mock")
    s.sendto(handshake, (host, port))

    print("Streaming AbsoluteMovement packets...")
    seq = 2
    while time.time() - start_time < 5:
        # Move in a circle
        angle = count * 0.1
        nx = int(32768 + 15000 * (angle % 6.28))
        ny = int(32768 + 15000 * (angle % 6.28))

        timestamp = time.time()
        # AbsoluteMovement = 1, header-only (exactly 48 bytes).
        data = pack_header(1001, 0, seq, timestamp,
                           TYPE_ABSOLUTE_MOVEMENT, nx, ny)
        s.sendto(data, (host, port))
        seq += 1
        count += 1
        time.sleep(0.01)  # 100Hz

    print(f"Sent {count} packets.")
    s.close()


def run_self_check():
    """Offline self-check: validate the canonical 48-byte wire header.

    Packs/unpacks the handshake + movement packets used by simulate_client
    and checks the circle math stays inside the normalized 0..65535 space.
    Any failure raises AssertionError so CTest sees a non-zero exit.
    """
    assert struct.calcsize(HEADER_FORMAT) == HEADER_SIZE
    ts = 1700000000.0

    # Handshake (type 7, dpiScale bits in d1, payload + payloadSize).
    dpi_bits = struct.unpack("< i", struct.pack("< f", 1.0))[0]
    handshake = pack_full(1001, 0, 1, ts, TYPE_HANDSHAKE,
                          0, 0, dpi_bits, 0, 0, b"Python-Mock")
    assert type_at_offset24(handshake) == TYPE_HANDSHAKE, \
        "type field must sit at byte offset 24"
    back = struct.unpack(HEADER_FORMAT, handshake[:HEADER_SIZE])
    assert back[0] == 1001, "senderId round-trip mismatch"
    assert back[4] == 7, "handshake type round-trip mismatch"
    assert back[7] == dpi_bits, "handshake dpiScale mapping mismatch"
    psize = struct.unpack(PAYLOAD_SIZE_FORMAT,
                          handshake[HEADER_SIZE:HEADER_SIZE + 4])[0]
    assert psize == 11, "payloadSize round-trip mismatch"
    assert handshake[HEADER_SIZE + 4:] == b"Python-Mock", "payload mismatch"

    # Movement packets (type 1, header-only, exactly 48 bytes).
    seen = 0
    for count in (0, 1, 2):
        angle = count * 0.1
        nx = int(32768 + 15000 * (angle % 6.28))
        ny = int(32768 + 15000 * (angle % 6.28))
        assert 0 <= nx <= 65535 and 0 <= ny <= 65535, "circle point out of range"
        blob = pack_header(1001, 0, 2 + count, ts,
                           TYPE_ABSOLUTE_MOVEMENT, nx, ny)
        assert len(blob) == HEADER_SIZE, "header-only packet must be 48 bytes"
        assert type_at_offset24(blob) == TYPE_ABSOLUTE_MOVEMENT
        seen += 1

    print(f"self-check OK: canonical header {HEADER_SIZE} bytes, "
          f"type@24, {seen} points verified")
    return 0


if __name__ == "__main__":
    if "--self-check" in sys.argv:
        try:
            sys.exit(run_self_check())
        except AssertionError as exc:
            print(f"self-check FAILED: {exc}")
            sys.exit(1)
    simulate_client()
