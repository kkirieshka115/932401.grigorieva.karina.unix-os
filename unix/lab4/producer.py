import json
import os
import signal
import sys
import time
import uuid
import pika

BROKER_HOST = os.getenv("BROKER_HOST", "broker")
QUEUE_NAME = os.getenv("QUEUE_NAME", "jobs")

running = True

def handle_signal(signum, frame):
    global running
    print(f"Producer: received signal {signum}, stopping...", flush=True)
    running = False

signal.signal(signal.SIGTERM, handle_signal)
signal.signal(signal.SIGINT, handle_signal)

def connect():
    while running:
        try:
            params = pika.ConnectionParameters(host=BROKER_HOST)
            return pika.BlockingConnection(params)
        except pika.exceptions.AMQPConnectionError:
            print("Producer: waiting for broker...", flush=True)
            time.sleep(2)
    return None

def main():
    connection = connect()
    if not connection:
        return

    channel = connection.channel()
    channel.queue_declare(queue=QUEUE_NAME, durable=True)

    task_id = 1
    try:
        while running and task_id <= 10:
            payload = f"job-{task_id}-{uuid.uuid4().hex[:8]}"
            message = json.dumps({"id": task_id, "payload": payload})
            channel.basic_publish(
                exchange="",
                routing_key=QUEUE_NAME,
                body=message,
                properties=pika.BasicProperties(delivery_mode=2),
            )
            print(f"Producer: sent job {task_id}, payload={payload}", flush=True)
            task_id += 1
            time.sleep(1)
    finally:
        if connection and connection.is_open:
            connection.close()
        print("Producer: stopped.", flush=True)

if __name__ == "__main__":
    main()
