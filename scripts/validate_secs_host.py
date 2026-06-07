#!/usr/bin/env python3
import argparse
import socket
import struct
import sys
import time


FMT_LIST = 0x00
FMT_BINARY = 0x20
FMT_ASCII = 0x40
FMT_U1 = 0xA4
FMT_U4 = 0xB0


def item(fmt, payload):
    if len(payload) > 255:
        raise ValueError("single-byte length encoder limit exceeded")
    return bytes([fmt | 0x01, len(payload)]) + payload


def secs_list(*children):
    return item(FMT_LIST, b"".join(children))


def ascii_item(value):
    return item(FMT_ASCII, value.encode("ascii"))


def u1(value):
    return item(FMT_U1, bytes([value]))


def u4(*values):
    return item(FMT_U4, b"".join(struct.pack(">I", value) for value in values))


def binary(*values):
    return item(FMT_BINARY, bytes(values))


def read_exact(sock, size):
    chunks = bytearray()
    while len(chunks) < size:
        data = sock.recv(size - len(chunks))
        if not data:
            raise ConnectionError("socket closed")
        chunks.extend(data)
    return bytes(chunks)


def hsms_send(sock, system, stream=0, function=0, stype=0, wait=False, data=b"", session=0xFFFF):
    header = struct.pack(
        ">HBBBBI",
        session,
        (0x80 if wait else 0x00) | (stream & 0x7F),
        function,
        0,
        stype,
        system,
    )
    sock.sendall(struct.pack(">I", len(header) + len(data)) + header + data)


def hsms_recv(sock):
    length = struct.unpack(">I", read_exact(sock, 4))[0]
    payload = read_exact(sock, length)
    session, stream_byte, function, ptype, stype, system = struct.unpack(">HBBBBI", payload[:10])
    return {
        "session": session,
        "stream": stream_byte & 0x7F,
        "wait": bool(stream_byte & 0x80),
        "function": function,
        "ptype": ptype,
        "stype": stype,
        "system": system,
        "data": payload[10:],
    }


def decode_item(payload, offset=0):
    fmt = payload[offset] & 0xFC
    length_bytes = payload[offset] & 0x03
    offset += 1
    length = 0
    for _ in range(length_bytes):
        length = (length << 8) | payload[offset]
        offset += 1
    body = payload[offset : offset + length]
    offset += length

    if fmt == FMT_LIST:
        values = []
        child_offset = 0
        while child_offset < len(body):
            value, child_offset = decode_item(body, child_offset)
            values.append(value)
        return values, offset
    if fmt == FMT_ASCII:
        return body.decode("ascii"), offset
    if fmt == FMT_U1:
        return list(body), offset
    if fmt == FMT_U4:
        return [struct.unpack(">I", body[index : index + 4])[0] for index in range(0, len(body), 4)], offset
    if fmt == FMT_BINARY:
        return list(body), offset
    return body, offset


def transact(sock, system, stream, function, data=b""):
    hsms_send(sock, system, stream=stream, function=function, stype=0, wait=True, data=data)
    deadline = time.time() + 4.0
    while time.time() < deadline:
        response = hsms_recv(sock)
        if response["stream"] == stream and response["function"] == function + 1:
            return response
        if response["stream"] == 6 and response["function"] == 11:
            hsms_send(sock, response["system"], stream=6, function=12, stype=0, data=binary(0))
            continue
        if response["stream"] == 5 and response["function"] == 1:
            hsms_send(sock, response["system"], stream=5, function=2, stype=0, data=u1(0))
            continue
        raise AssertionError(f"unexpected S{response['stream']}F{response['function']}")
    raise TimeoutError(f"timed out waiting for S{stream}F{function + 1}")


def connect_with_retry(host, port, timeout_s):
    deadline = time.time() + timeout_s
    while time.time() < deadline:
        try:
            return socket.create_connection((host, port), timeout=1.0)
        except OSError:
            time.sleep(0.1)
    raise TimeoutError(f"unable to connect to {host}:{port}")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--host", default="127.0.0.1")
    parser.add_argument("--port", type=int, default=55007)
    parser.add_argument("--timeout", type=float, default=5.0)
    args = parser.parse_args()

    with connect_with_retry(args.host, args.port, args.timeout) as sock:
        hsms_send(sock, 1, stype=1)
        select_response = hsms_recv(sock)
        assert select_response["stype"] == 2, select_response

        transact(sock, 2, 1, 1)
        transact(sock, 3, 1, 13, secs_list())
        transact(sock, 4, 1, 17)

        before = transact(sock, 5, 1, 3, u4(101, 102, 103, 104))
        before_values, _ = decode_item(before["data"])
        if len(before_values) != 4:
            raise AssertionError(f"expected four S1F4 values, got {before_values!r}")

        start = transact(sock, 6, 2, 41, secs_list(ascii_item("START"), secs_list()))
        start_values, _ = decode_item(start["data"])
        if start_values[0][0] != 0:
            raise AssertionError(f"START rejected with HCACK {start_values!r}")

        time.sleep(0.9)
        after = transact(sock, 7, 1, 3, u4(103, 104))
        after_values, _ = decode_item(after["data"])
        generator_forward_power = after_values[0][0]
        loop_state = after_values[1][0]
        if generator_forward_power <= 0:
            raise AssertionError("generator forward power did not surface through S1F3/S1F4")
        if loop_state == before_values[3][0]:
            raise AssertionError("loop state did not move after host START")

        transact(sock, 8, 2, 41, secs_list(ascii_item("STOP"), secs_list()))
        hsms_send(sock, 9, stype=9)

    print("secs host validation passed")


if __name__ == "__main__":
    try:
        main()
    except Exception as exc:
        print(f"secs host validation failed: {exc}", file=sys.stderr)
        sys.exit(1)
