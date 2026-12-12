#!/bin/sh

if [ $# -ne 1 ]; then
    echo "Usage: $0 <number_of_containers>"
    exit 1
fi

COUNT=$1

case "$COUNT" in
    ''|*[!0-9]*)
        echo "Error: enter a positive integer"
        exit 1
        ;;
esac

if [ "$COUNT" -lt 1 ]; then
    echo "Error: number must be greater than zero"
    exit 1
fi

docker volume create concurrent-data

docker build -t concurrent-files .

i=1

while [ "$i" -le "$COUNT" ]
do
    docker run -d --rm \
        --name "worker-$i" \
        --mount source=concurrent-data,target=/shared \
        concurrent-files

    i=$((i + 1))
done

echo "Started $COUNT containers"
