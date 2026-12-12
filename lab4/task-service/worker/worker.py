import os
import json
import time
import pika

RABBIT_HOST = os.getenv("RABBIT_HOST", "rabbitmq")
QUEUE_NAME = "tasks"

def process(task):
    payload = task.get("payload", "")
    result = payload[::-1]
    time.sleep(1)
    print(
        f"[worker pid={os.getpid()}] task={task['id']} "
        f"payload={payload!r} -> result={result!r}",
        flush=True,
    )

def connect():
    while True:
        try:
            conn = pika.BlockingConnection(
                pika.ConnectionParameters(host=RABBIT_HOST)
            )
            ch = conn.channel()
            ch.queue_declare(queue=QUEUE_NAME, durable=True)
            ch.basic_qos(prefetch_count=1)
            return conn, ch
        except pika.exceptions.AMQPConnectionError:
            print("Ждём RabbitMQ...", flush=True)
            time.sleep(2)

def main():
    conn, ch = connect()

    def callback(ch_, method, properties, body):
        try:
            task = json.loads(body)
            process(task)
            ch_.basic_ack(delivery_tag=method.delivery_tag)
        except Exception as e:
            print(f"Ошибка: {e}", flush=True)
            ch_.basic_nack(delivery_tag=method.delivery_tag, requeue=False)

    ch.basic_consume(queue=QUEUE_NAME, on_message_callback=callback)
    print(f"[worker pid={os.getpid()}] готов", flush=True)
    ch.start_consuming()

if __name__ == "__main__":
    main()