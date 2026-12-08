"""Compare HTTP latency while a fixed set of loopback clients waits to send."""

import http.client
import json
import socket
import statistics
import time
from concurrent.futures import ThreadPoolExecutor
from contextlib import ExitStack

HOST, PORT = "127.0.0.1", 8080
REQUEST = b"GET /hello/Alice HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n"
DELAY = 0.5
TRIALS = 5


def check_response(sock):
    with http.client.HTTPResponse(sock) as response:
        response.begin()
        if response.status != 200 or json.loads(response.read()) != {"message": "Alice"}:
            raise RuntimeError("Unexpected HTTP response")


def probe():
    start = time.perf_counter()
    with socket.create_connection((HOST, PORT), timeout=3) as sock:
        sock.sendall(REQUEST)
        check_response(sock)
    return (time.perf_counter() - start) * 1000


def trial(pool):
    with ExitStack() as stack:
        clients = [
            stack.enter_context(socket.create_connection((HOST, PORT), timeout=3))
            for _ in range(8)
        ]
        time.sleep(0.1)
        pending = pool.submit(probe)
        time.sleep(DELAY)
        finished_early = pending.done()
        for client in clients:
            client.sendall(REQUEST)
        for client in clients:
            check_response(client)
        return pending.result(), finished_early


def main():
    print(f"HTTP-бенчмарк с задержкой · {HOST}:{PORT} · {TRIALS} повторов", flush=True)
    print(
        f"Восемь клиентов подключаются и ждут {DELAY * 1000:.0f} мс перед отправкой. "
        "Девятый отправляет запрос сразу. Измеряем ожидание его ответа.",
        flush=True,
    )

    results = []
    with ThreadPoolExecutor(max_workers=1) as pool:
        for index in range(1, TRIALS + 1):
            print(f"[{index}/{TRIALS}] Подключаем клиентов, ждём контрольный ответ…", flush=True)
            try:
                latency, early = trial(pool)
            except (OSError, http.client.HTTPException, ValueError, RuntimeError) as error:
                print(f"[{index}/{TRIALS}] Ошибка HTTP-проверки: {error}", flush=True)
                return 1
            results.append((latency, early))
            timing = "до отправки остальных запросов" if early else "после отправки остальных запросов"
            print(f"      Контрольный ответ за {latency:.1f} мс — {timing}.", flush=True)

    median = statistics.median(latency for latency, _ in results)
    early_count = sum(early for _, early in results)
    print(f"\nИтог · медиана {median:.1f} мс · ранних ответов {early_count}/{TRIALS}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
