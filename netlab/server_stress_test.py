
import socket
import threading
import time

HOST = "127.0.0.1"
PORT = 1313

CLIENTS = 100
TIMEOUT = 10

success = 0
failed = 0
response_times = []

lock = threading.Lock()

def test_connection():
    global success, failed

    start = time.time()

    try:
        with socket.create_connection(
            (HOST, PORT), timeout=TIMEOUT
        ) as client:

            response = client.recv(1024)
            elapsed = time.time() - start

            with lock:
                if response:
                    success += 1
                    response_times.append(elapsed)
                else:
                    failed += 1

    except OSError:
        with lock:
            failed += 1

print("Starting Daytime Server load test...")
print("Target:", HOST, PORT)
print("Concurrent clients:", CLIENTS)

threads = []

for i in range(CLIENTS):
    t = threading.Thread(target=test_connection)
    threads.append(t)
    t.start()

for t in threads:
    t.join()

print("\n========== TEST RESULTS ==========")
print("Total clients:", CLIENTS)
print("Successful:", success)
print("Failed:", failed)

if response_times:
    print(
        "Average response time:",
        round(sum(response_times) / len(response_times), 4),
        "seconds"
    )

print("==================================")
