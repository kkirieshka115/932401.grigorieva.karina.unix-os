#include <iostream>
#include <cstring>
#include <csignal>
#include <cerrno>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <netinet/in.h>

volatile sig_atomic_t was_sighup = 0;
volatile sig_atomic_t is_running = 1;

void signal_handler(int sig) {
    if (sig == SIGHUP) {
        was_sighup = 1;
    } else if (sig == SIGINT || sig == SIGTERM) {
        is_running = 0;
    }
}

int main() {
    const int port = 8080;

    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd == -1) {
        perror("socket");
        return 1;
    }

    int opt = 1;
    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) == -1) {
        perror("setsockopt");
        close(server_fd);
        return 1;
    }

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    address.sin_port = htons(port);

    if (bind(server_fd, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == -1) {
        perror("bind");
        close(server_fd);
        return 1;
    }

    if (listen(server_fd, 16) == -1) {
        perror("listen");
        close(server_fd);
        return 1;
    }

    struct sigaction action{};
    action.sa_handler = signal_handler;
    sigemptyset(&action.sa_mask);
    action.sa_flags = 0;

    if (sigaction(SIGHUP, &action, nullptr) == -1 ||
        sigaction(SIGINT, &action, nullptr) == -1 ||
        sigaction(SIGTERM, &action, nullptr) == -1) {
        perror("sigaction");
        close(server_fd);
        return 1;
    }

    sigset_t blocked_mask, original_mask;
    sigemptyset(&blocked_mask);
    sigaddset(&blocked_mask, SIGHUP);
    sigaddset(&blocked_mask, SIGINT);
    sigaddset(&blocked_mask, SIGTERM);

    if (sigprocmask(SIG_BLOCK, &blocked_mask, &original_mask) == -1) {
        perror("sigprocmask");
        close(server_fd);
        return 1;
    }

    std::cout << "Сервер запущен на порту " << port << " (PID: " << getpid() << ")" << std::endl;

    int client_fd = -1;
    char buffer[1024];

    while (is_running) {
        fd_set read_fds;
        FD_ZERO(&read_fds);
        FD_SET(server_fd, &read_fds);

        int max_fd = server_fd;
        if (client_fd != -1) {
            FD_SET(client_fd, &read_fds);
            if (client_fd > max_fd) {
                max_fd = client_fd;
            }
        }

        int ready = pselect(max_fd + 1, &read_fds, nullptr, nullptr, nullptr, &original_mask);

        if (ready == -1) {
            if (errno == EINTR) {
                if (was_sighup) {
                    std::cout << "[Сигнал] Получен SIGHUP" << std::endl;
                    was_sighup = 0;
                }
                continue;
            }
            perror("pselect");
            break;
        }

        if (was_sighup) {
            std::cout << "[Сигнал] Получен SIGHUP" << std::endl;
            was_sighup = 0;
        }

        if (FD_ISSET(server_fd, &read_fds)) {
            int new_fd = accept(server_fd, nullptr, nullptr);
            if (new_fd != -1) {
                if (client_fd == -1) {
                    client_fd = new_fd;
                    std::cout << "[Сеть] Принято новое подключение (fd = " << client_fd << ")" << std::endl;
                } else {
                    std::cout << "[Сеть] Новое подключение отклонено и закрыто (уже есть активный клиент)" << std::endl;
                    close(new_fd);
                }
            }
        }

        if (client_fd != -1 && FD_ISSET(client_fd, &read_fds)) {
            ssize_t received = recv(client_fd, buffer, sizeof(buffer), 0);
            if (received > 0) {
                std::cout << "[Данные] Получено байтов: " << received << std::endl;
            } else {
                std::cout << "[Сеть] Активный клиент отключился (fd = " << client_fd << ")" << std::endl;
                close(client_fd);
                client_fd = -1;
            }
        }
    }

    if (client_fd != -1) {
        close(client_fd);
    }
    close(server_fd);
    sigprocmask(SIG_SETMASK, &original_mask, nullptr);
    std::cout << "Сервер корректно завершил работу." << std::endl;

    return 0;
}
