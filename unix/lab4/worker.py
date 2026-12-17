import hashlib
import json
import os
import signal
import socket
import time
import pika

BROKER_HOST = os.getenv("BROKER_HOST", "broker")
QUEUE_NAME = os.getenv("QUEUE_NAME", "jobs")
WORKER_ID = socket.gethostname()

running = True

def handle_signal(signum, frame):
    global running
    print(f"Worker {WORKER_ID}: received signal {signum}, stopping...", flush=True)
    running = False

signal.signal(signal.SIGTERM, handle_signal)
signal.signal(signal.SIGINT, handle_signal)

def connect():
    while running:
        try:
            params = pika.ConnectionParameters(host=BROKER_HOST)
            return pika.BlockingConnection(params)
        except pika.exceptions.AMQPConnectionError:
            print(f"Worker {WORKER_ID}: waiting for broker...", flush=True)
            time.sleep(2)
    return None

def main():
    connection = connect()
    if not connection:
        return

    channel = connection.channel()
    channel.queue_declare(queue=QUEUE_NAME, durable=True)
    channel.basic_qos(prefetch_count=1, global_qos=False)

    def callback(ch, method, properties, body):
        data = json.loads(body.decode("utf-8"))
        job_id = data["id"]
        payload = data["payload"]
        digest = hashlib.sha256(payload.encode("utf-8")).hexdigest()[:12]
        time.sleep(0.5)
        print(
            f"Worker {WORKER_ID}: job {job_id}, payload={payload}, sha256={digest}...",
            flush=True,
        )
        ch.basic_ack(delivery_tag=method.delivery_tag)

    channel.basic_consume(queue=QUEUE_NAME, on_message_callback=callback, auto_ack=False)
    print(f"Worker {WORKER_ID}: started and waiting for jobs.", flush=True)

    try:
        while running:
            connection.process_data_events(time_limit=1)
    finally:
        if connection and connection.is_open:
            connection.close()
        print(f"Worker {WORKER_ID}: stopped.", flush=True)

if __name__ == "__main__":
    main()
