#!/usr/bin/env python3
"""Pretends to be a pair of XREAL glasses, for working on a scene with none attached.

It sends the same motion stream the glasses do (TCP port 52998, 134-byte records, about 1000 a
second, in a 1S's sensor axes), moving an imaginary head in a slow look-around. It also answers
on the control port (52999) the way a 1S does for the handful of requests the addon sends, and
sends a moving test pattern on the camera port (52997).

    python xreal-simulator.py                  look left and right 30 degrees, nod 10
    python xreal-simulator.py --yaw 0 --pitch 0   hold still
    python xreal-simulator.py --bind 0.0.0.0   also reachable from a phone on the same Wi-Fi

Then, in a script, before the head node starts or before Xreal.Connect():

    Xreal.SetHost("127.0.0.1")     -- or this computer's address, from a phone

Real glasses can stay plugged in while this runs: they answer at their own address, and
Xreal.SetHost("") goes back to them.
"""

import argparse
import math
import socket
import struct
import threading
import time

PORT = 52998
CONTROL_PORT = 52999
CAMERA_PORT = 52997
CAMERA_WIDTH, CAMERA_HEIGHT, CAMERA_STRIDE = 504, 378, 512
CAMERA_FPS = 15
GRAVITY = 9.80665
BATCH = 10  # records per send; 10 ms of motion


def record(timestamp_ns, gyro, accel):
    body = bytearray(128)
    struct.pack_into("<Q", body, 8, timestamp_ns)
    struct.pack_into("<I", body, 24, 0x0B)
    struct.pack_into("<3f", body, 28, *gyro)
    struct.pack_into("<3f", body, 40, *accel)
    struct.pack_into("<f", body, 64, 31.0)
    return b"\x28\x36" + struct.pack(">I", 128) + bytes(body)


def motion(t, yaw_deg, pitch_deg, period):
    """Raw gyro and accel, as a 1S reports them, for the head pose at time t."""
    w = 2.0 * math.pi / period
    yaw_rate = math.radians(yaw_deg) * w * math.cos(w * t)
    pitch = math.radians(pitch_deg) * math.sin(2.0 * w * t)
    pitch_rate = math.radians(pitch_deg) * 2.0 * w * math.cos(2.0 * w * t)
    # Turning rates about the head's own axes: x right, y up, z back.
    rate = (pitch_rate, yaw_rate * math.cos(pitch), -yaw_rate * math.sin(pitch))
    up = (0.0, math.cos(pitch), -math.sin(pitch))
    # A 1S's sensor has y and z the other way round.
    gyro = (rate[0], -rate[1], -rate[2])
    accel = (GRAVITY * up[0], -GRAVITY * up[1], -GRAVITY * up[2])
    return gyro, accel


def serve(client, args):
    start = time.perf_counter()
    sent = 0
    while True:
        elapsed = time.perf_counter() - start
        due = int(elapsed * 1000)
        chunk = bytearray()
        while sent < due and len(chunk) < 134 * 200:
            t = sent / 1000.0
            gyro, accel = motion(t, args.yaw, args.pitch, args.period)
            chunk += record(sent * 1_000_000, gyro, accel)
            sent += 1
        if chunk:
            client.sendall(chunk)
        time.sleep(BATCH / 1000.0)


def read_exact(client, count):
    data = b""
    while len(data) < count:
        chunk = client.recv(count - len(data))
        if not chunk:
            raise ConnectionError("closed")
        data += chunk
    return data


def control_reply(state, message, body):
    """The body a 1S sends back, without the transaction id. Unknown requests are refused."""
    value = body[3] if body[:2] == b"\x1a\x02" and len(body) >= 4 else None
    number = lambda n: b"\x22\x00" if n == 0 else bytes([0x22, 0x02, 0x10, n])
    if message == 0x2821 and body == b"\x18\x00":
        return number(state["mode"])
    if message == 0x275E and body == b"\x18\x00":
        return number(5 if state["mode"] == 1 else 29)
    if message == 0x2822 and value in (0, 1):
        state["mode"] = value
        print("Glasses switched to " + ("Full SBS" if value else "2D"), flush=True)
        return b"\x22\x00"
    if message == 0x271C and value is not None and value <= 9:
        state["brightness"] = value
        print(f"Brightness set to {value}", flush=True)
        return b"\x22\x00"
    if message in (0x273F, 0x2745) and body == b"\x18\x00":
        print("Camera " + ("prepared" if message == 0x273F else "start requested"), flush=True)
        return b"\x22\x00"
    return b"\x22\x03\x08\x91\x4e"  # status 10001, refused


def serve_control(bind):
    state = {"mode": 0, "brightness": 5}
    server = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    server.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    server.bind((bind, CONTROL_PORT))
    server.listen(4)
    while True:
        client, _ = server.accept()
        try:
            # Real glasses send things nobody asked for. One such frame first keeps the
            # addon honest about skipping them.
            client.sendall(struct.pack(">HI", 0x278A, 7) + b"\x1a\x05\x0d\x00\x00\x30\x42")
            while True:
                message, length = struct.unpack(">HI", read_exact(client, 6))
                rest = read_exact(client, length)
                transaction = struct.unpack(">I", rest[:4])[0] & 0x7FFFFFFF
                reply = control_reply(state, message, rest[4:])
                client.sendall(struct.pack(">HII", message, 4 + len(reply), transaction) + reply)
        except (ConnectionError, OSError, struct.error):
            pass
        finally:
            client.close()


def camera_frame(index):
    """One frame as a 1S sends it: a 320-byte header area, then 512 bytes a row."""
    packet = bytearray(6 + 0x0002F540)
    struct.pack_into(">HI", packet, 0, 0x2748, 0x0002F540)
    struct.pack_into("<IIH", packet, 11, CAMERA_WIDTH, CAMERA_HEIGHT, CAMERA_STRIDE)
    struct.pack_into("<Q", packet, 23, index * 1_000_000_000 // CAMERA_FPS)
    # Diagonal bands that slide along, so a viewer can tell the picture is live and the
    # right way up. The 8 spare bytes at the end of each row are left at 255 to show up
    # as a white stripe if a reader forgets the row is wider than the picture.
    shift = (index * 4) % 256
    band = bytes((x + shift) % 256 for x in range(CAMERA_WIDTH + CAMERA_HEIGHT))
    for row in range(CAMERA_HEIGHT):
        start = 320 + row * CAMERA_STRIDE
        packet[start:start + CAMERA_WIDTH] = band[row:row + CAMERA_WIDTH]
        packet[start + CAMERA_WIDTH:start + CAMERA_STRIDE] = b"\xff" * (CAMERA_STRIDE - CAMERA_WIDTH)
    return bytes(packet)


def serve_camera(bind):
    server = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    server.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    server.bind((bind, CAMERA_PORT))
    server.listen(2)
    while True:
        client, _ = server.accept()
        print("Camera viewer connected", flush=True)
        try:
            index = 0
            while True:
                client.sendall(camera_frame(index))
                index += 1
                time.sleep(1.0 / CAMERA_FPS)
        except (ConnectionError, OSError):
            pass
        finally:
            client.close()


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--bind", default="127.0.0.1", help="address to listen on (default: this computer only)")
    parser.add_argument("--yaw", type=float, default=30.0, help="degrees to look left and right")
    parser.add_argument("--pitch", type=float, default=10.0, help="degrees to nod up and down")
    parser.add_argument("--period", type=float, default=6.0, help="seconds for one full look left and right")
    parser.add_argument("--no-camera", action="store_true", help="behave like glasses with no XREAL Eye attached")
    args = parser.parse_args()

    server = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    server.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    server.bind((args.bind, PORT))
    server.listen(1)
    threading.Thread(target=serve_control, args=(args.bind,), daemon=True).start()
    if not args.no_camera:
        threading.Thread(target=serve_camera, args=(args.bind,), daemon=True).start()
    print(f"Simulated glasses listening on {args.bind}, ports {CAMERA_PORT} to {CONTROL_PORT}. Ctrl+C to stop.", flush=True)

    while True:
        client, address = server.accept()
        client.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        print(f"Connected: {address[0]}", flush=True)
        try:
            serve(client, args)
        except (ConnectionError, OSError):
            print("Disconnected", flush=True)
        finally:
            client.close()


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        pass
