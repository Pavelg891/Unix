#!/bin/sh

SHARED_DIR="/shared"
LOCK_FILE="$SHARED_DIR/.lock"

CONTAINER_ID=$(cat /proc/sys/kernel/random/uuid)

COUNTER=0

exec 9>>"$LOCK_FILE"

echo "Container started: $CONTAINER_ID"

while true
do
    COUNTER=$((COUNTER + 1))

    flock -x 9

    NUMBER=1

    while true
    do
        NAME=$(printf "%03d" "$NUMBER")
        FILE="$SHARED_DIR/$NAME"

        if [ ! -e "$FILE" ]; then
            break
        fi

        NUMBER=$((NUMBER + 1))
    done

    printf "%s\n%s\n" "$CONTAINER_ID" "$COUNTER" > "$FILE"

    flock -u 9

    echo "Created: $NAME (file number: $COUNTER)"

    sleep 1

    rm -f "$FILE"

    echo "Deleted: $NAME"
done
