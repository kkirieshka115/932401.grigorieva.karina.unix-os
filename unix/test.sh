#!/bin/sh
set -eu

DEVICE=/dev/zero_block
EXPECTED_SIZE=67108864

if [ "$(id -u)" -ne 0 ]; then
    echo "Запустите проверку с правами root: sudo sh test.sh" >&2
    exit 1
fi

if [ ! -b "$DEVICE" ]; then
    echo "Блочное устройство $DEVICE отсутствует. Загрузите модуль." >&2
    exit 1
fi

test "$(blockdev --getsize64 "$DEVICE")" -eq "$EXPECTED_SIZE"
test "$(blockdev --getro "$DEVICE")" -eq 1
echo "OK: блочное устройство, размер 64 МиБ, режим только для чтения"

TEST_DIR=$(mktemp -d)
trap 'rm -rf -- "$TEST_DIR"' 0
trap 'exit 1' HUP INT TERM

dd if="$DEVICE" of="$TEST_DIR/data" bs=1M count=64 \
    iflag=direct,fullblock status=none
test "$(wc -c < "$TEST_DIR/data")" -eq "$EXPECTED_SIZE"
cmp -n "$EXPECTED_SIZE" "$TEST_DIR/data" /dev/zero
echo "OK: все 64 МиБ содержат только нулевые байты"

dd if="$DEVICE" of="$TEST_DIR/last" bs=512 skip=131071 count=1 status=none
test "$(wc -c < "$TEST_DIR/last")" -eq 512
cmp -n 512 "$TEST_DIR/last" /dev/zero
dd if="$DEVICE" of="$TEST_DIR/end" bs=1M skip=64 count=1 status=none
test ! -s "$TEST_DIR/end"
echo "OK: последний сектор нулевой, на границе устройства возвращается EOF"

if dd if=/dev/zero of="$DEVICE" bs=512 count=1 status=none \
    2> "$TEST_DIR/write-error"; then
    echo "ОШИБКА: устройство разрешило запись" >&2
    exit 1
fi
echo "OK: попытка записи отклонена"
echo "Все проверки пройдены."
