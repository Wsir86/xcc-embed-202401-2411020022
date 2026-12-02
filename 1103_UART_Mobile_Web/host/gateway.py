# -*- coding: utf-8 -*-
"""
STM32 (USART1) <-> HTTP 网关
- 串口线程持续读取并解析 ENV / ERR / ACK，维护缓存与历史
- HTTP 提供只读缓存接口与校时接口（202 仅表示排队，ACK 才确认）
- 数据全部来自真实硬件，不使用随机数
"""
import json
import time
import threading
import datetime
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

import serial
from serial import SerialException

# ==================== 配置 ====================
SERIAL_PORT = "COM5"
BAUD = 115200
HTTP_HOST = "0.0.0.0"
HTTP_PORT = 8080
STALE_SECONDS = 7.0          # 超过 7 秒无有效样本 -> 过期
MAX_HISTORY = 180            # 历史最多 180 个样本，重启不保留
RECONNECT_INTERVAL = 1.0     # 断线重连间隔


# ==================== 共享状态 ====================
class Store:
    def __init__(self):
        self.lock = threading.RLock()
        self.serial_connected = False
        self.latest = None            # 最新有效样本
        self.sensor_ok = False        # 最近一次传感器是否有效
        self.history = []             # 历史样本（内存，重启清空）
        self.sync_pending = None      # 待 ACK 确认的校时
        self.sync_result = None       # 最近一次校时结果
        self.sync_seq = 0
        self.total_env_count = 0      # 累计接收 ENV 数（历史裁剪不影响）
        self.events = []              # 事件日志

    def log_event(self, kind, msg):
        evt = {"t": time.time(), "kind": kind, "msg": msg}
        with self.lock:
            self.events.append(evt)
            if len(self.events) > 500:
                self.events = self.events[-500:]


def parse_line(line):
    """解析 'ENV,T=25.5,H=45.0,TS=...' 为 (类型, 字段字典)"""
    parts = line.strip().split(",")
    if not parts:
        return "", {}
    mtype = parts[0].strip()
    fields = {}
    for p in parts[1:]:
        if "=" in p:
            k, v = p.split("=", 1)
            fields[k.strip()] = v.strip()
    return mtype, fields


# ==================== 串口工作线程 ====================
class SerialWorker(threading.Thread):
    def __init__(self, store):
        super().__init__(daemon=True)
        self.store = store
        self.ser = None

    def run(self):
        while True:
            try:
                self.ser = serial.Serial(SERIAL_PORT, BAUD, timeout=1)
                with self.store.lock:
                    self.store.serial_connected = True
                self.store.log_event("link", "serial connected on %s" % SERIAL_PORT)
                while True:
                    line = self.ser.readline()
                    if line:
                        self.handle(line.decode("ascii", errors="replace"))
            except (SerialException, OSError) as e:
                with self.store.lock:
                    if self.store.serial_connected:
                        self.store.log_event("link", "serial disconnected: %s" % e)
                    self.store.serial_connected = False
                time.sleep(RECONNECT_INTERVAL)
            finally:
                if self.ser is not None:
                    try:
                        self.ser.close()
                    except Exception:
                        pass
                    self.ser = None

    def handle(self, text):
        mtype, f = parse_line(text)
        now = time.time()

        if mtype == "ENV":
            try:
                temp = float(f["T"])
                humi = float(f["H"])
            except (KeyError, ValueError):
                return
            sample = {
                "temp": temp,
                "humi": humi,
                "board_ts": f.get("TS", ""),
                "recv_ts": now,
            }
            with self.store.lock:
                self.store.latest = sample
                self.store.sensor_ok = True
                self.store.total_env_count += 1
                self.store.history.append(sample)
                if len(self.store.history) > MAX_HISTORY:
                    self.store.history = self.store.history[-MAX_HISTORY:]
            self.store.log_event("env", "ENV T=%.1f H=%.1f" % (temp, humi))

        elif mtype == "ERR":
            with self.store.lock:
                self.store.sensor_ok = False   # 保留 latest 旧值
            self.store.log_event("sensor", "sensor error: %s" % f.get("CODE", ""))

        elif mtype == "ACK":
            status = f.get("STATUS", "")
            with self.store.lock:
                if self.store.sync_pending is not None:
                    self.store.sync_result = {
                        "status": status,
                        "board_ts": f.get("TS", ""),
                        "finished_ts": now,
                        "request": self.store.sync_pending,
                    }
                    self.store.sync_pending = None
            self.store.log_event("ack", "ACK %s" % status)

    def request_sync(self):
        """用电脑本地时间构造 TIME 命令并排队；返回 (是否已发送, 序号)"""
        if not self.store.serial_connected or self.ser is None:
            return False, 0
        now = datetime.datetime.now()
        cmd = "TIME,%04d,%d,%d,%d,%d,%d\r\n" % (
            now.year, now.month, now.day, now.hour, now.minute, now.second)
        with self.store.lock:
            self.store.sync_seq += 1
            seq = self.store.sync_seq
            self.store.sync_pending = {
                "id": seq, "requested_ts": time.time(), "cmd": cmd.strip()}
            self.store.sync_result = None
        self.ser.write(cmd.encode("ascii"))
        self.store.log_event("time", "queued TIME #%d %s" % (seq, cmd.strip()))
        return True, seq


# ==================== 状态快照 ====================
def build_snapshot(store):
    now = time.time()
    with store.lock:
        latest = dict(store.latest) if store.latest else None
        connected = store.serial_connected
        sensor_ok = store.sensor_ok
        total_count = store.total_env_count
        history = [dict(s) for s in store.history]
        pending = dict(store.sync_pending) if store.sync_pending else None
        result = dict(store.sync_result) if store.sync_result else None

    if not connected:
        status = "disconnected"
    elif latest is None:
        status = "waiting"
    elif (now - latest["recv_ts"]) > STALE_SECONDS:
        status = "stale"
    elif not sensor_ok:
        status = "error"
    else:
        status = "ok"

    return {
        "status": status,
        "connected": connected,
        "sensor_ok": sensor_ok,
        "total_count": total_count,
        "latest": latest,
        "history": history,
        "sync_pending": pending,
        "sync_result": result,
        "server_ts": now,
    }


# ==================== HTTP 处理 ====================
STORE = Store()
WORKER = SerialWorker(STORE)
with open("index.html", "rb") as f:
    PAGE_HTML = f.read()


class Handler(BaseHTTPRequestHandler):
    def log_message(self, *args):
        pass

    def _send_json(self, code, obj):
        body = json.dumps(obj).encode("utf-8")
        self.send_response(code)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        path = self.path.split("?", 1)[0]
        if path in ("/", "/index.html"):
            self.send_response(200)
            self.send_header("Content-Type", "text/html; charset=utf-8")
            self.send_header("Content-Length", str(len(PAGE_HTML)))
            self.end_headers()
            self.wfile.write(PAGE_HTML)
        elif path == "/api/data":
            self._send_json(200, build_snapshot(STORE))
        elif path == "/api/events":
            with STORE.lock:
                self._send_json(200, {"events": list(STORE.events)})
        else:
            self._send_json(404, {"error": "not found"})

    def do_POST(self):
        path = self.path.split("?", 1)[0]
        if path == "/api/sync":
            sent, seq = WORKER.request_sync()
            if not sent:
                self._send_json(503, {"accepted": False, "error": "serial not connected"})
            else:
                # 202 仅表示已排队，最终以 ACK 为准
                self._send_json(202, {
                    "accepted": True, "id": seq,
                    "note": "queued; success is confirmed by ACK, not by 202"})
        else:
            self._send_json(404, {"error": "not found"})


def main():
    WORKER.start()
    server = ThreadingHTTPServer((HTTP_HOST, HTTP_PORT), Handler)
    print("Gateway running: http://%s:%d" % (HTTP_HOST, HTTP_PORT))
    print("Serial: %s @ %d; open http://127.0.0.1:%d on this PC" %
          (SERIAL_PORT, BAUD, HTTP_PORT))
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        server.shutdown()


if __name__ == "__main__":
    main()
