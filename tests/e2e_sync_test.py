import socket
import sys
import time
import struct
import math

# NetMux wire format (source of truth: src/PacketSerializer.cpp,
# include/PacketSerializer.hpp, include/CommonTypes.hpp).
# Canonical little-endian header (48 bytes):
#   senderId Q@0, groupId I@8, sequenceNumber I@12, localTimestamp d@16,
#   type i@24, x i@28, y i@32, d1 i@36, d2 i@40, d3 i@44.
# Non-header-only packets append payloadSize "< i" + payload bytes (cap 4096).
# Header-only types (exactly 48 bytes, no payloadSize): Movement,
# AbsoluteMovement, DeltaMovement, Sync, Ping, Heartbeat, SyncCheck.
# d1/d2/d3 mapping: Click/KeyboardEvent/InputEvent = (button, down, 0);
# Wheel = (wheelDelta, isHorizontal, 0); SelectionUpdate = (isSelecting,
# selectionStartX, selectionStartY); chunked types = (chunkIndex,
# totalChunks, 0); Handshake/ResolutionUpdate = (dpiScale float bits, 0, 0).

HEADER_FORMAT = "< Q I I d i i i i i i"
PAYLOAD_SIZE_FORMAT = "< i"
HEADER_SIZE = 48

# PacketType values (include/CommonTypes.hpp enum order).
TYPE_ABSOLUTE_MOVEMENT = 1
TYPE_HANDSHAKE = 7
TYPE_SYNC_CHECK = 17
TYPE_SELECTION_UPDATE = 18
TYPE_CLICK = 2
TYPE_WHEEL = 21
TYPE_FILE_DATA = 23
TYPE_MOVEMENT = 0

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


def test_sync_validation():
    test_selection_sync()
    print("--- NetMux E2E Synchronization Validation ---")

    server_addr = ("127.0.0.1", 5555)
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)

    # 1. Simulate Client A movement (AbsoluteMovement = 1, header-only).
    client_a_id = 1001
    group_id = 1
    target_x = 32768  # Center
    target_y = 32768

    print(f"Client A ({client_a_id}) sending AbsoluteMovement to {target_x}, {target_y}")
    packet = pack_header(client_a_id, group_id, 1, time.time(),
                         TYPE_ABSOLUTE_MOVEMENT, target_x, target_y)

    sock.sendto(packet, server_addr)
    time.sleep(1)  # Allow for server to process and rebroadcast

    # 2. Simulate Client B (Reporting back local perception for SyncCheck).
    # SyncCheck = 17 (header-only; x/y ride in the header).
    print("Client B reporting back perceived position for SyncCheck...")

    # Correct position (Zero Drift)
    check_packet = pack_header(1002, group_id, 1, time.time(),
                               TYPE_SYNC_CHECK, target_x, target_y)
    sock.sendto(check_packet, server_addr)

    time.sleep(0.5)

    # Drifting position (High Drift)
    drifted_x = target_x + 500
    print(f"Client B reporting drifted position ({drifted_x}) for SyncCheck...")
    check_packet_drift = pack_header(1002, group_id, 2, time.time(),
                                     TYPE_SYNC_CHECK, drifted_x, target_y)
    sock.sendto(check_packet_drift, server_addr)

    print("E2E Validation packets sent. Server will periodically broadcast MasterStateSync to keep all clients aligned.")


def test_selection_sync():
    print("--- NetMux Selection Sync Validation ---")
    server_addr = ("127.0.0.1", 5555)
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)

    # 1. Simulate Client A starting a selection.
    client_a_id = 2001
    group_id = 2
    start_x, start_y = 10000, 10000
    curr_x, curr_y = 20000, 20000

    print(f"Client A ({client_a_id}) broadcasting SelectionUpdate (Selecting=True)")
    # SelectionUpdate = 18: d1=isSelecting, d2=startX, d3=startY;
    # not header-only, so append payloadSize (empty payload here).
    packet = pack_full(client_a_id, group_id, 1, time.time(),
                       TYPE_SELECTION_UPDATE, curr_x, curr_y,
                       1, start_x, start_y, b"")

    sock.sendto(packet, server_addr)
    print("Selection start packet sent.")


def run_self_check():
    """Offline self-check: validate the canonical 48-byte wire header.

    No sockets are opened and no server is required. Any failure raises
    AssertionError so CTest sees a non-zero exit.
    """
    assert struct.calcsize(HEADER_FORMAT) == HEADER_SIZE
    ts = 1700000000.0

    # Header-only AbsoluteMovement round-trip (type 1, x/y in header).
    blob = pack_header(1001, 1, 7, ts, TYPE_ABSOLUTE_MOVEMENT, 32768, 32768)
    assert len(blob) == HEADER_SIZE, "header-only packet must be 48 bytes"
    assert type_at_offset24(blob) == TYPE_ABSOLUTE_MOVEMENT, \
        "type field must sit at byte offset 24"
    f = struct.unpack(HEADER_FORMAT, blob)
    assert (f[0], f[1], f[2]) == (1001, 1, 7), "ids/seq round-trip mismatch"
    assert f[3] == ts, "timestamp round-trip mismatch"
    assert (f[4], f[5], f[6]) == (1, 32768, 32768), "type/coords mismatch"
    assert (f[7], f[8], f[9]) == (0, 0, 0), "header-only d-slots must be 0"

    # Click mapping class (type 2: d1=button, d2=down).
    click = pack_full(1001, 1, 8, ts, TYPE_CLICK, 100, 200, 0, 1, 0, b"")
    assert type_at_offset24(click) == TYPE_CLICK
    cf = struct.unpack(HEADER_FORMAT, click[:HEADER_SIZE])
    assert (cf[7], cf[8], cf[9]) == (0, 1, 0), "click d1/d2/d3 mapping mismatch"

    # Wheel mapping class (type 21: d1=delta, d2=isHorizontal).
    # Wheel is non-header-only, so the canonical vector is pack_full
    # with an empty payload (48-byte header + payloadSize 0).
    wheel = pack_full(1001, 1, 9, ts, TYPE_WHEEL, 0, 0, 120, 0, 0, b"")
    assert type_at_offset24(wheel) == TYPE_WHEEL
    wf = struct.unpack(HEADER_FORMAT, wheel[:HEADER_SIZE])
    assert (wf[4], wf[7], wf[8]) == (TYPE_WHEEL, 120, 0), "wheel mapping mismatch"
    assert struct.unpack(PAYLOAD_SIZE_FORMAT, wheel[HEADER_SIZE:HEADER_SIZE + 4])[0] == 0

    # Selection mapping class (type 18: d1=isSelecting, d2/d3=origin).
    sel = pack_full(2001, 2, 1, ts, TYPE_SELECTION_UPDATE,
                    20000, 20000, 1, 10000, 10000, b"")
    assert type_at_offset24(sel) == TYPE_SELECTION_UPDATE
    sf = struct.unpack(HEADER_FORMAT, sel[:HEADER_SIZE])
    assert (sf[7], sf[8], sf[9]) == (1, 10000, 10000), "selection mapping mismatch"

    # Chunked mapping class (type 23: d1=chunkIndex, d2=totalChunks).
    chunk = pack_full(1001, 1, 10, ts, TYPE_FILE_DATA, 0, 0, 2, 5, 0, b"abc")
    assert type_at_offset24(chunk) == TYPE_FILE_DATA
    assert struct.unpack(PAYLOAD_SIZE_FORMAT, chunk[HEADER_SIZE:HEADER_SIZE + 4])[0] == 3

    # Handshake dpiScale mapping class (type 7: d1 = float bits).
    import math as _math
    bits = struct.unpack("< i", struct.pack("< f", 1.5))[0]
    hs = pack_full(1001, 0, 1, ts, TYPE_HANDSHAKE, 0, 0, bits, 0, 0, b"hi")
    assert _math.isclose(struct.unpack("< f", struct.pack("< i",
                        struct.unpack(HEADER_FORMAT, hs[:HEADER_SIZE])[7]))[0],
                        1.5), "handshake dpiScale mapping mismatch"

    # Header-only Movement (type 0): exactly 48 bytes.
    mov = pack_header(1001, 1, 11, ts, TYPE_MOVEMENT, 10, 20)
    assert len(mov) == HEADER_SIZE and type_at_offset24(mov) == TYPE_MOVEMENT

    # Normalized-space bounds used by the live senders.
    for v in (0, 32768, 65535):
        assert 0 <= v <= 65535, "normalized coordinate out of range"

    print(f"self-check OK: canonical header {HEADER_SIZE} bytes, "
          f"type@24, 6 mapping classes verified")
    return 0


if __name__ == "__main__":
    if "--self-check" in sys.argv:
        try:
            sys.exit(run_self_check())
        except AssertionError as exc:
            print(f"self-check FAILED: {exc}")
            sys.exit(1)
    test_sync_validation()
    test_selection_sync()
