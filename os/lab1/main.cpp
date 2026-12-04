#include <iostream>
#include <string>
#include <pthread.h>
#include <unistd.h>

class Event {
public:
    Event(int id, const std::string& payload)
        : id_(id), payload_(payload) {
    }

    Event(const Event&) = delete;
    Event& operator=(const Event&) = delete;

    int getId() const { return id_; }
    const std::string& getPayload() const { return payload_; }

private:
    int id_;
    std::string payload_;
};

class Monitor {
public:
    Monitor() : ready_(false), stopping_(false), data_(nullptr) {
        pthread_mutex_init(&mutex_, nullptr);
        pthread_cond_init(&condition_, nullptr);
    }

    ~Monitor() {
        pthread_mutex_destroy(&mutex_);
        pthread_cond_destroy(&condition_);
    }

    bool provide(Event* event) {
        pthread_mutex_lock(&mutex_);

        if (ready_) {
            pthread_mutex_unlock(&mutex_);
            return false;
        }

        data_ = event;
        ready_ = true;

        std::cout << "[Поставщик] Событие #" << event->getId()
            << " отправлено: " << event->getPayload() << std::endl;

        pthread_cond_signal(&condition_);
        pthread_mutex_unlock(&mutex_);
        return true;
    }

    Event* consume() {
        pthread_mutex_lock(&mutex_);

        while (!ready_ && !stopping_) {
            pthread_cond_wait(&condition_, &mutex_);
        }

        if (!ready_ && stopping_) {
            pthread_mutex_unlock(&mutex_);
            return nullptr;
        }

        Event* received = data_;
        data_ = nullptr;
        ready_ = false;

        std::cout << "[Потребитель] Событие #" << received->getId()
            << " получено: " << received->getPayload() << std::endl;

        pthread_mutex_unlock(&mutex_);
        return received;
    }

    void stop() {
        pthread_mutex_lock(&mutex_);
        stopping_ = true;
        pthread_cond_broadcast(&condition_);
        pthread_mutex_unlock(&mutex_);
    }

private:
    pthread_mutex_t mutex_;
    pthread_cond_t condition_;
    bool ready_;
    bool stopping_;
    Event* data_;
};

class Producer {
public:
    Producer(Monitor& monitor, int eventsCount)
        : monitor_(monitor), eventsCount_(eventsCount) {
    }

    static void* start(void* arg) {
        static_cast<Producer*>(arg)->run();
        return nullptr;
    }

    void run() {
        for (int i = 1; i <= eventsCount_; ++i) {
            sleep(1);
            Event* event = new Event(i, "Пакет данных №" + std::to_string(i));

            while (!monitor_.provide(event)) {
                usleep(100000);
            }
        }
        monitor_.stop();
    }

private:
    Monitor& monitor_;
    int eventsCount_;
};

class Consumer {
public:
    explicit Consumer(Monitor& monitor) : monitor_(monitor) {}

    static void* start(void* arg) {
        static_cast<Consumer*>(arg)->run();
        return nullptr;
    }

    void run() {
        while (true) {
            Event* event = monitor_.consume();
            if (event == nullptr) {
                break;
            }
            delete event;
        }
    }

private:
    Monitor& monitor_;
};

int main() {
    Monitor monitor;
    Producer producer(monitor, 5);
    Consumer consumer(monitor);

    pthread_t consumerThread;
    pthread_t producerThread;

    pthread_create(&consumerThread, nullptr, &Consumer::start, &consumer);
    pthread_create(&producerThread, nullptr, &Producer::start, &producer);

    pthread_join(producerThread, nullptr);
    pthread_join(consumerThread, nullptr);

    std::cout << "Работа завершена." << std::endl;
    return 0;
}
