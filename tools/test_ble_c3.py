#!/usr/bin/env python
# -*- coding: utf-8 -*-
"""电脑端验证 C3 固件 BLE 通道:
1) 发现设备/服务/特征
2) PING / STATUS / HELP
3) 模拟小程序 imageUpload: IMGBEGIN 30000 -> 写 e8f10004 -> IMGEND <CRC32>
用法: python tools/test_ble_c3.py [设备名关键字] [--no-image]
"""
import asyncio, sys, time, zlib, struct

NAME_KEY = "ESP32C3-EPaper"
for a in sys.argv[1:]:
    if not a.startswith("--"):
        NAME_KEY = a
DO_IMAGE = "--no-image" not in sys.argv

SVC = "e8f10001-5a3c-4b7e-9d21-8c6f0a1b2c3d"
CH_RX = "e8f10002-5a3c-4b7e-9d21-8c6f0a1b2c3d"
CH_TX = "e8f10003-5a3c-4b7e-9d21-8c6f0a1b2c3d"
CH_IMG = "e8f10004-5a3c-4b7e-9d21-8c6f0a1b2c3d"
TOTAL = 30000


def make_pattern():
    W, H = 400, 300
    black = bytearray([0xFF]) * 15000
    red = bytearray([0xFF]) * 15000

    def setpx(plane, x, y):
        i = y * 50 + (x >> 3)
        plane[i] &= ~(0x80 >> (x & 7))

    # 黑平面: 外框 + 中间黑色横带
    for y in range(120, 180):
        for x in range(40, 360):
            setpx(black, x, y)
    for y in range(10, 290):
        for x in range(10, 18):
            setpx(black, x, y)
            setpx(black, 381 + (x - 10), y)
    # 红平面: 顶部红色横带 + 右侧红色竖条
    for y in range(20, 90):
        for x in range(40, 360):
            setpx(red, x, y)
    for y in range(100, 280):
        for x in range(370, 395):
            setpx(red, x, y)
    return bytes(black) + bytes(red)


async def main():
    from bleak import BleakClient, BleakScanner
    print("scanning for", NAME_KEY, "...", flush=True)
    dev = await BleakScanner.find_device_by_filter(
        lambda d, ad: NAME_KEY in (d.name or "") or NAME_KEY in (ad.local_name or ""),
        timeout=12.0)
    if not dev:
        print("device not found"); return 1
    print("found:", dev.name, dev.address, flush=True)

    lines = []
    events = {"pong": asyncio.Event(), "imgend": asyncio.Event()}

    def on_notify(sender, data):
        text = data.decode("utf-8", "replace")
        lines.append(text)
        while "\n" in "".join(lines):
            joined = "".join(lines)
            idx = joined.index("\n")
            line = joined[:idx]
            rest = joined[idx + 1:]
            lines.clear()
            lines.append(rest)
            print("  [TX]", line, flush=True)
            if line.startswith("PONG"):
                events["pong"].set()
            if line.startswith("OK image saved") or line.startswith("ERR"):
                events["imgend"].set()

    async with BleakClient(dev, timeout=20.0) as client:
        print("connected, mtu_size=", getattr(client, "mtu_size", "?"), flush=True)
        for s in client.services:
            print("svc", s.uuid)
            for ch in s.characteristics:
                print("   chr", ch.uuid, ch.properties)

        await client.start_notify(CH_TX, on_notify)

        async def send_line(s):
            await client.write_gatt_char(CH_RX, (s + "\n").encode("utf-8"), response=True)

        await send_line("PING")
        try:
            await asyncio.wait_for(events["pong"].wait(), 5)
        except asyncio.TimeoutError:
            print("PING no response"); return 2
        await send_line("STATUS")
        await send_line("HELP")
        await asyncio.sleep(2.0)

        if not DO_IMAGE:
            await client.stop_notify(CH_TX)
            return 0

        data = make_pattern()
        crc = zlib.crc32(data) & 0xFFFFFFFF
        print("pattern ready: %d bytes, crc=%08X" % (len(data), crc), flush=True)
        events["imgend"].clear()
        lines.clear()
        await send_line("IMGBEGIN %d" % TOTAL)
        await asyncio.sleep(0.5)

        try:
            mws = client.max_write_without_response_size
        except Exception:
            mws = 0
        chunk = min(244, mws) if mws else 244
        print("chunk size", chunk, flush=True)

        t0 = time.time()
        off = 0
        try:
            while off < len(data):
                part = data[off:off + chunk]
                await client.write_gatt_char(CH_IMG, part, response=False)
                off += len(part)
                if (off // chunk) % 20 == 0:
                    print("  sent %d/%d" % (min(off, TOTAL), TOTAL), flush=True)
                await asyncio.sleep(0.004)
        except Exception as e:
            print("write failed at %d: %s %s" % (off, type(e).__name__, e), flush=True)
            return 4
        print("data sent in %.2fs" % (time.time() - t0), flush=True)

        await send_line("IMGEND %08X" % crc)
        try:
            await asyncio.wait_for(events["imgend"].wait(), 25)
        except asyncio.TimeoutError:
            print("IMGEND no response"); return 3
        await asyncio.sleep(0.5)
        await client.stop_notify(CH_TX)
    return 0


if __name__ == "__main__":
    rc = asyncio.run(main())
    print("RESULT", rc)
    sys.exit(rc)
