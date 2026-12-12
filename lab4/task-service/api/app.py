import os
import json
import uuid
import time
import pika
from flask import Flask, request, jsonify

app = Flask(__name__)

RABBIT_HOST = os.getenv("RABBIT_HOST", "rabbitmq")
QUEUE_NAME = "tasks"

def get_channel():
    for _ in range(30):
        try:
            conn = pika.BlockingConnection(
                pika.ConnectionParameters(host=RABBIT_HOST)
            )
            ch = conn.channel()
            ch.queue_declare(queue=QUEUE_NAME, durable=True)
            return conn, ch
        except pika.exceptions.AMQPConnectionError:
            time.sleep(1)
    raise RuntimeError("RabbitMQ недоступен")

@app.route("/health", methods=["GET"])
def health():
    return jsonify(status="ok")

@app.route("/tasks", methods=["POST"])
def create_task():
    data = request.get_json(silent=True) or {}
    task_id = str(uuid.uuid4())
    task = {
        "id": task_id,
        "payload": data.get("payload", ""),
        "created_at": time.time(),
    }
    conn, ch = get_channel()
    ch.basic_publish(
        exchange="",
        routing_key=QUEUE_NAME,
        body=json.dumps(task),
        properties=pika.BasicProperties(delivery_mode=2),
    )
    conn.close()
    return jsonify({"task_id": task_id, "status": "queued"}), 202

@app.route("/info", methods=["GET"])
def info():
    return jsonify(service="api", pid=os.getpid())

if __name__ == "__main__":
    app.run(host="0.0.0.0", port=5000)