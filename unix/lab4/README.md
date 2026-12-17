# Практическая работа №4 «Горизонтально масштабируемый сервис»

Сервис построен по микросервисной архитектуре: управляющий контейнер создаёт задания со строковым содержимым, брокер RabbitMQ хранит и распределяет их, а реплицируемые контейнеры-работники вычисляют SHA-256 хэш каждого задания.

## Состав сервиса

* `producer` — управляющий контейнер, раз в секунду отправляет JSON-задание в очередь `jobs` (`Dockerfile.producer`, `producer.py`). Отправляет 10 заданий и завершает работу;
* `broker` — брокер сообщений RabbitMQ (`rabbitmq:3-management`);
* `worker` — реплицируемый контейнер-работник, вычисляет SHA-256 хэш от полученной строки (`Dockerfile.worker`, `worker.py`).

`producer` и `worker` собираются из разных Dockerfile. Все реплики `worker` создаются из одного образа.

## Файлы

* `producer.py` — генератор заданий;
* `worker.py` — обработчик заданий;
* `Dockerfile.producer` — описание сборки образа `producer`;
* `Dockerfile.worker` — описание сборки образа `worker`;
* `compose.yaml` — описание всех сервисов и их взаимодействия;
* `README.md` — инструкция по запуску и проверке.

## Запуск и проверка

Запуск с одним работником:

```sh
docker compose up --build --scale worker=1
```

Проверка горизонтального масштабирования (3 и 10 работников):

```sh
docker compose up --build --scale worker=3
docker compose up --build --scale worker=10
```

В логах отображаются разные идентификаторы контейнеров-работников (`worker-1`, `worker-2`, `worker-3`), равномерно получающих задания из общей очереди:

```text
producer-1  | Producer: sent job 1, payload=job-1-94788a92
worker-1    | Worker 03e24d7bd53d: job 1, payload=job-1-94788a92, sha256=b7194fe76022...
producer-1  | Producer: sent job 2, payload=job-2-8cfc70aa
worker-2    | Worker f3ef2875bb8e: job 2, payload=job-2-8cfc70aa, sha256=c7cf14b4a0f0...
producer-1  | Producer: sent job 3, payload=job-3-e1123bdf
worker-3    | Worker fc248b41949c: job 3, payload=job-3-e1123bdf, sha256=298377eb5125...
```

## Остановка

После завершения отправки заданий нажмите `Ctrl+C`, затем выполните:

```sh
docker compose down
```

## Балансировка нагрузки и завершение работы

Все работники слушают одну устойчивую очередь RabbitMQ `jobs`. Брокер выдаёт каждое сообщение только одному свободному работнику благодаря параметрам в `worker.py`:

* `prefetch_count=1` — у работника может быть только одно неподтверждённое задание;
* `global_qos=False` — лимит применяется отдельно к каждому потребителю;
* `auto_ack=False` — включено ручное подтверждение обработки через `basic_ack()`.

В обоих Dockerfile указано `STOPSIGNAL SIGTERM`. При получении сигнала обработчики в `producer.py` и `worker.py` выставляют флаг завершения, заканчивают текущую операцию, закрывают соединение с RabbitMQ и штатно завершают работу.
