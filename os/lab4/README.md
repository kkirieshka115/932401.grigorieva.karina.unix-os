# Практическая работа №4 «Очереди работ (workqueue) в ядре Linux»

Загружаемый модуль ядра Linux (`tsulab.ko`), демонстрирующий отложенное и асинхронное выполнение задач в пространстве ядра с использованием собственной очереди работ (`workqueue`) и ограничением числа одновременно активных обработчиков.

При загрузке модуль выводит приветствие в кольцевой буфер ядра (`dmesg`), создаёт собственную очередь работ через `alloc_workqueue()` с параметром `max_active = 2` и ставит в неё 4 задачи (`queue_work()`), каждая из которых получает случайное количество этапов от 2 до 5 (`get_random_bytes()`). Обработчик получает структуру задачи через `container_of()` и последовательно выполняет этапы с паузой `msleep(1000)`, при этом одновременно выполняются не более двух работ. При выгрузке модуль выставляет флаг остановки, корректно завершает или отменяет задачи через `cancel_work_sync()`, освобождает память и очередь (`destroy_workqueue()`, `kfree()`) и записывает финальное сообщение в журнал.

## Сборка и проверка в Linux

Для сборки требуются установленные заголовочные файлы текущего ядра (`linux-headers-$(uname -r)`) и утилита `make`.

```bash
# Сборка модуля tsulab.ko
make

# Загрузка модуля в ядро (постановка 4 работ в очередь)
sudo insmod tsulab.ko

# Просмотр логов ядра в реальном времени (выполнение занимает ~6–10 секунд)
sudo dmesg -w

# Выгрузка модуля из ядра и проверка завершения
sudo rmmod tsulab
sudo dmesg | tail -n 10

# Очистка временных файлов сборки
make clean
```

## Ожидаемый вывод при проверке

```text
Welcome to the Tomsk State University
tsulab: queued work 1 (2 stages)
tsulab: queued work 2 (3 stages)
tsulab: queued work 3 (4 stages)
tsulab: queued work 4 (2 stages)
tsulab: work 1 — stage 1/2
tsulab: work 2 — stage 1/3
tsulab: work 1 — stage 2/2
tsulab: work 2 — stage 2/3
tsulab: work 1 finished (2/2 stages)
tsulab: work 3 — stage 1/4
tsulab: work 2 — stage 3/3
tsulab: work 3 — stage 2/4
tsulab: work 2 finished (3/3 stages)
tsulab: work 4 — stage 1/2
tsulab: work 3 — stage 3/4
tsulab: work 4 — stage 2/2
tsulab: work 3 — stage 4/4
tsulab: work 4 finished (2/2 stages)
tsulab: work 3 finished (4/4 stages)
tsulab: work 1 completed or stopped
tsulab: work 2 completed or stopped
tsulab: work 3 completed or stopped
tsulab: work 4 completed or stopped
tsulab: all works finalized, workqueue destroyed
Tomsk State University forever!
```
