#include <iostream>
#include <string>
#include <pthread.h>
#include <unistd.h>

class Event {
public:
    Event(int num, std::string msg) : number(num), message(std::move(msg)) {}
    Event(const Event&) = delete;
    Event& operator=(const Event&) = delete;

    int number;
    std::string message;
};

class Monitor {
public:
    Monitor() {
        pthread_mutex_init(&mtx, nullptr);
        pthread_cond_init(&cv, nullptr);
    }

    ~Monitor() {
        pthread_mutex_destroy(&mtx);
        pthread_cond_destroy(&cv);
    }

    bool push(Event* event) {
        pthread_mutex_lock(&mtx);
        if (hasEvent) {
            pthread_mutex_unlock(&mtx);
            return false;
        }
        currentEvent = event;
        hasEvent = true;
        std::cout << "[Поставщик] Отправлено событие #" << event->number
                  << " (" << event->message << ")" << std::endl;
        pthread_cond_signal(&cv);
        pthread_mutex_unlock(&mtx);
        return true;
    }

    Event* pop() {
        pthread_mutex_lock(&mtx);
        while (!hasEvent && !finished) {
            pthread_cond_wait(&cv, &mtx);
        }
        if (!hasEvent && finished) {
            pthread_mutex_unlock(&mtx);
            return nullptr;
        }
        Event* event = currentEvent;
        currentEvent = nullptr;
        hasEvent = false;
        std::cout << "[Потребитель] Обработано событие #" << event->number
                  << " (" << event->message << ")" << std::endl;
        pthread_mutex_unlock(&mtx);
        return event;
    }

    void close() {
        pthread_mutex_lock(&mtx);
        finished = true;
        pthread_cond_broadcast(&cv);
        pthread_mutex_unlock(&mtx);
    }

private:
    pthread_mutex_t mtx;
    pthread_cond_t cv;
    Event* currentEvent = nullptr;
    bool hasEvent = false;
    bool finished = false;
};

void* producerTask(void* arg) {
    auto* monitor = static_cast<Monitor*>(arg);
    for (int i = 1; i <= 5; ++i) {
        sleep(1);
        Event* event = new Event(i, "Данные #" + std::to_string(i));
        while (!monitor->push(event)) {
            usleep(100000);
        }
    }
    monitor->close();
    return nullptr;
}

void* consumerTask(void* arg) {
    auto* monitor = static_cast<Monitor*>(arg);
    while (Event* event = monitor->pop()) {
        delete event;
    }
    return nullptr;
}

int main() {
    Monitor monitor;
    pthread_t prodThread, consThread;

    pthread_create(&consThread, nullptr, consumerTask, &monitor);
    pthread_create(&prodThread, nullptr, producerTask, &monitor);

    pthread_join(prodThread, nullptr);
    pthread_join(consThread, nullptr);

    return 0;
}
