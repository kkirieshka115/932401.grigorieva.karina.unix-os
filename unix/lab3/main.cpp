#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <system_error>
#include <unordered_map>
#include <vector>

#include <openssl/evp.h>

namespace fs = std::filesystem;

namespace {

constexpr std::size_t CHUNK_SIZE = 32768;

std::string bytes_to_hex(const unsigned char* data, unsigned int length) {
    std::ostringstream out;
    out << std::hex << std::setfill('0');
    for (unsigned int i = 0; i < length; ++i) {
        out << std::setw(2) << static_cast<unsigned int>(data[i]);
    }
    return out.str();
}

std::string compute_sha1(const fs::path& file_path) {
    std::ifstream stream(file_path, std::ios::binary);
    if (!stream.is_open()) {
        throw std::runtime_error("не удалось открыть файл: " + file_path.string());
    }

    EVP_MD_CTX* ctx = EVP_MD_CTX_new();
    if (ctx == nullptr) {
        throw std::runtime_error("не удалось выделить контекст SHA-1");
    }

    if (EVP_DigestInit_ex(ctx, EVP_sha1(), nullptr) != 1) {
        EVP_MD_CTX_free(ctx);
        throw std::runtime_error("ошибка инициализации SHA-1");
    }

    std::array<char, CHUNK_SIZE> buffer{};
    while (stream) {
        stream.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
        const std::streamsize read_bytes = stream.gcount();
        if (read_bytes > 0) {
            if (EVP_DigestUpdate(ctx, buffer.data(), static_cast<std::size_t>(read_bytes)) != 1) {
                EVP_MD_CTX_free(ctx);
                throw std::runtime_error("ошибка расчёта SHA-1 для файла: " + file_path.string());
            }
        }
    }

    if (stream.bad()) {
        EVP_MD_CTX_free(ctx);
        throw std::runtime_error("ошибка чтения файла: " + file_path.string());
    }

    unsigned char digest[EVP_MAX_MD_SIZE];
    unsigned int digest_len = 0;
    if (EVP_DigestFinal_ex(ctx, digest, &digest_len) != 1) {
        EVP_MD_CTX_free(ctx);
        throw std::runtime_error("ошибка завершения SHA-1");
    }

    EVP_MD_CTX_free(ctx);
    return bytes_to_hex(digest, digest_len);
}

std::vector<fs::path> scan_regular_files(const fs::path& base_dir) {
    std::vector<fs::path> result;
    std::error_code ec;

    fs::recursive_directory_iterator it(
        base_dir,
        fs::directory_options::skip_permission_denied,
        ec
    );
    if (ec) {
        throw std::runtime_error("не удалось открыть каталог: " + ec.message());
    }

    for (const auto& entry : it) {
        std::error_code status_ec;
        if (fs::is_regular_file(entry.symlink_status(status_ec)) && !status_ec) {
            result.push_back(entry.path());
        }
    }

    std::sort(result.begin(), result.end());
    return result;
}

void link_duplicate(const fs::path& kept_file, const fs::path& target_duplicate) {
    const fs::path parent = target_duplicate.parent_path();
    fs::path temp_link;
    unsigned int attempt = 0;

    do {
        temp_link = parent / (".tmp_dedup_" + std::to_string(++attempt) + "_" +
                              target_duplicate.filename().string());
    } while (fs::exists(temp_link));

    fs::create_hard_link(kept_file, temp_link);
    try {
        fs::rename(temp_link, target_duplicate);
    } catch (...) {
        std::error_code ignore_ec;
        fs::remove(temp_link, ignore_ec);
        throw;
    }
}

}

int main(int argc, char* argv[]) {
    if (argc != 2) {
        std::cerr << "Формат запуска: " << argv[0] << " <путь_к_каталогу>\n";
        return 1;
    }

    try {
        const fs::path target_dir = fs::weakly_canonical(argv[1]);
        if (!fs::exists(target_dir) || !fs::is_directory(target_dir)) {
            std::cerr << "Ошибка: каталог '" << argv[1] << "' не найден.\n";
            return 2;
        }

        const std::vector<fs::path> files = scan_regular_files(target_dir);
        std::cout << "Всего обычных файлов в каталоге: " << files.size() << '\n';

        std::unordered_map<std::string, fs::path> hash_index;
        std::size_t linked_total = 0;

        for (const fs::path& current : files) {
            const std::string sha1 = compute_sha1(current);
            std::cout << sha1 << "  " << current.string() << '\n';

            auto [pos, is_new] = hash_index.emplace(sha1, current);
            if (is_new) {
                continue;
            }

            const fs::path& kept = pos->second;
            if (fs::equivalent(kept, current)) {
                std::cout << "  -> уже ссылается на " << kept.string() << '\n';
                continue;
            }

            link_duplicate(kept, current);
            ++linked_total;
            std::cout << "  -> заменено жёсткой ссылкой на " << kept.string() << '\n';
        }

        std::cout << "Обработка завершена. Создано жёстких ссылок: " << linked_total << '\n';
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "Ошибка выполнения: " << ex.what() << '\n';
        return 3;
    }
}
