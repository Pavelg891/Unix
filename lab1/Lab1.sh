#!/bin/sh

if [ $# -ne 1 ]; then
    echo "Использование: $0 <source_file>" >&2
    exit 1
fi

SRC=$1

if [ ! -f "$SRC" ]; then
    echo "Ошибка: исходный файл не найден" >&2
    exit 2
fi

DIR=$(pwd)
BASE=$(basename "$SRC")

OUTPUT=$(grep -m 1 'Output:' "$SRC" | sed 's/.*Output:[ ]*//')

if [ -z "$OUTPUT" ]; then
    echo "Ошибка: не найден комментарий Output:" >&2
    exit 3
fi

TMP=$(mktemp -d)
if [ ! -d "$TMP" ]; then
    echo "Ошибка: не удалось создать временный каталог" >&2
    exit 4
fi

cleanup() {
    rm -rf "$TMP"
}

trap cleanup 0

trap 'exit 129' HUP
trap 'exit 130' INT
trap 'exit 143' TERM

cp "$SRC" "$TMP/$BASE" || exit 5
cd "$TMP" || exit 5

EXT=${SRC##*.}

case "$EXT" in
    c)
        cc -o "$OUTPUT" "$BASE"
        STATUS=$?
        RESULT="$OUTPUT"
        ;;

    cpp)
        c++ -o "$OUTPUT" "$BASE"
        STATUS=$?
        RESULT="$OUTPUT"
        ;;

    tex)
        pdflatex -interaction=nonstopmode "$BASE"
        STATUS=$?
        RESULT="${BASE%.*}.pdf"
        ;;

    *)
        echo "Ошибка: неподдерживаемый тип файла: $EXT" >&2
        exit 6
        ;;
esac

if [ "$STATUS" -ne 0 ] || [ ! -f "$RESULT" ]; then
    echo "Ошибка: сборка завершилась неудачно" >&2
    exit 7
fi

cp "$RESULT" "$DIR/$OUTPUT"

if [ $? -ne 0 ]; then
    echo "Ошибка: не удалось сохранить конечный файл" >&2
    exit 8
fi

echo "Сборка успешно завершена: $DIR/$OUTPUT"

exit 0
