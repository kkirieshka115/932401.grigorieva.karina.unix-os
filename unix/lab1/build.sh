#!/bin/sh

if [ "$#" -ne 1 ]; then
    echo "Ошибка: необходимо указать ровно один исходный файл" >&2
    echo "Использование: $0 <исходный_файл>" >&2
    exit 1
fi

SOURCE=$1

if [ ! -f "$SOURCE" ] || [ ! -r "$SOURCE" ]; then
    echo "Ошибка: файл '$SOURCE' не найден или недоступен для чтения" >&2
    exit 2
fi

OUTPUT=$(sed -n -e 's|^[[:space:]]*//[[:space:]]*Output:[[:space:]]*||p' -e 's|^[[:space:]]*%[[:space:]]*Output:[[:space:]]*||p' "$SOURCE" | head -n 1 | tr -d '\r')

if [ -z "$OUTPUT" ]; then
    echo "Ошибка: не найден комментарий 'Output: <имя_выходного_файла>'" >&2
    exit 3
fi

case "$OUTPUT" in
    */*|.|..)
        echo "Ошибка: после 'Output:' должно быть указано только имя файла без пути" >&2
        exit 4
        ;;
esac

LAUNCH_DIR=$(pwd)
WORK_DIR=""

cleanup() {
    rc=$?
    trap - EXIT HUP INT QUIT PIPE TERM
    if [ -n "$WORK_DIR" ] && [ -d "$WORK_DIR" ]; then
        rm -rf -- "$WORK_DIR"
    fi
    exit "$rc"
}

trap cleanup EXIT HUP INT QUIT PIPE TERM

WORK_DIR=$(mktemp -d)
if [ -z "$WORK_DIR" ] || [ ! -d "$WORK_DIR" ]; then
    echo "Ошибка: не удалось создать временный каталог" >&2
    exit 5
fi

SOURCE_NAME=$(basename -- "$SOURCE")

if ! cp -- "$SOURCE" "$WORK_DIR/$SOURCE_NAME"; then
    echo "Ошибка: не удалось скопировать исходный файл во временный каталог" >&2
    exit 6
fi

if ! cd -- "$WORK_DIR"; then
    echo "Ошибка: не удалось перейти во временный каталог" >&2
    exit 7
fi

case "$SOURCE_NAME" in
    *.c)
        echo "Сборка программы на C..."
        if ! cc "$SOURCE_NAME" -o "$OUTPUT" >build.log 2>&1; then
            cat build.log >&2
            exit 10
        fi
        ;;
    *.cpp|*.cc|*.cxx)
        echo "Сборка программы на C++..."
        if ! c++ "$SOURCE_NAME" -o "$OUTPUT" >build.log 2>&1; then
            cat build.log >&2
            exit 10
        fi
        ;;
    *.tex)
        echo "Сборка документа TeX..."
        if ! pdflatex -interaction=nonstopmode -halt-on-error "$SOURCE_NAME" >build.log 2>&1; then
            cat build.log >&2
            exit 10
        fi
        GENERATED_PDF="${SOURCE_NAME%.tex}.pdf"
        if [ ! -f "$GENERATED_PDF" ]; then
            echo "Ошибка: PDF-файл не был сформирован" >&2
            exit 11
        fi
        if [ "$GENERATED_PDF" != "$OUTPUT" ]; then
            mv -- "$GENERATED_PDF" "$OUTPUT"
        fi
        ;;
    *)
        echo "Ошибка: неподдерживаемое расширение файла '$SOURCE_NAME' (ожидается .c, .cpp или .tex)" >&2
        exit 8
        ;;
esac

if [ ! -f "$OUTPUT" ]; then
    echo "Ошибка: выходной файл '$OUTPUT' не создан" >&2
    exit 11
fi

if ! cp -- "$OUTPUT" "$LAUNCH_DIR/$OUTPUT"; then
    echo "Ошибка: не удалось скопировать выходной файл в '$LAUNCH_DIR'" >&2
    exit 12
fi

echo "Успешно: создан файл '$LAUNCH_DIR/$OUTPUT'"
exit 0
