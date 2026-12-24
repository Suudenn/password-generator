#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <random>
#include <sstream>
#include <string>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#endif

namespace passgen {

constexpr const char* LOWERCASE_ALL = "abcdefghijklmnopqrstuvwxyz";
constexpr const char* UPPERCASE_ALL = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
constexpr const char* DIGITS_ALL    = "0123456789";
constexpr const char* SPECIAL_BASIC = "!@#$%^&*_-+=";

constexpr const char* LOWERCASE_SAFE = "abcdefghijkmnpqrstuvwxyz";
constexpr const char* UPPERCASE_SAFE = "ABCDEFGHJKLMNPQRSTUVWXYZ";
constexpr const char* DIGITS_SAFE    = "23456789";
constexpr const char* SPECIAL_SAFE   = "!@#$%*-+=";

constexpr const char* VOWELS_LOWER     = "aeiou";
constexpr const char* VOWELS_SAFE      = "aeu";
constexpr const char* CONSONANTS_LOWER = "bcdfghjklmnpqrstvwxyz";
constexpr const char* CONSONANTS_SAFE  = "cdfghkmnpqrtvwxyz";

struct GeneratorConfig {
    std::size_t length = 12;
    int count = 5;
    bool use_lower = true;
    bool use_upper = true;
    bool use_digits = true;
    bool use_special = false;
    bool avoid_ambiguous = true;
    bool pronounceable_mode = false;
    bool require_each_selected_type = true;
    bool save_to_file = false;
    std::string output_filename = "passwords.txt";
};

struct PasswordReport {
    std::string password;
    double entropy_bits = 0.0;
    std::string strength_label;
    bool has_lower = false;
    bool has_upper = false;
    bool has_digit = false;
    bool has_special = false;
};

class RandomEngine {
public:
    RandomEngine() {
        std::seed_seq seq = create_seed_seq();
        rng_.seed(seq);
    }

    std::size_t index(std::size_t max_exclusive) {
        if (max_exclusive <= 1) {
            return 0;
        }
        std::uniform_int_distribution<std::size_t> dist(0, max_exclusive - 1);
        return dist(rng_);
    }

    bool chance(double probability) {
        if (probability <= 0.0) {
            return false;
        }
        if (probability >= 1.0) {
            return true;
        }
        std::bernoulli_distribution dist(probability);
        return dist(rng_);
    }

    template <typename Container>
    void shuffle(Container& c) {
        if (c.size() > 1) {
            std::shuffle(c.begin(), c.end(), rng_);
        }
    }

private:
    std::mt19937_64 rng_;

    static std::seed_seq create_seed_seq() {
        std::random_device rd;
        std::array<std::uint32_t, 8> seeds{};
        for (auto& s : seeds) {
            s = rd();
        }
        return std::seed_seq(seeds.begin(), seeds.end());
    }
};

std::string get_pool(const char* all_chars, const char* safe_chars, bool avoid_ambiguous) {
    return std::string(avoid_ambiguous ? safe_chars : all_chars);
}

std::vector<std::string> build_active_pools(const GeneratorConfig& cfg) {
    std::vector<std::string> pools;
    if (cfg.use_lower) {
        pools.push_back(get_pool(LOWERCASE_ALL, LOWERCASE_SAFE, cfg.avoid_ambiguous));
    }
    if (cfg.use_upper) {
        pools.push_back(get_pool(UPPERCASE_ALL, UPPERCASE_SAFE, cfg.avoid_ambiguous));
    }
    if (cfg.use_digits) {
        pools.push_back(get_pool(DIGITS_ALL, DIGITS_SAFE, cfg.avoid_ambiguous));
    }
    if (cfg.use_special) {
        pools.push_back(get_pool(SPECIAL_BASIC, SPECIAL_SAFE, cfg.avoid_ambiguous));
    }
    return pools;
}

std::string merge_pools(const std::vector<std::string>& pools) {
    std::string combined;
    for (const auto& p : pools) {
        combined += p;
    }
    return combined;
}

std::size_t estimate_alphabet_size(const GeneratorConfig& cfg) {
    if (cfg.pronounceable_mode) {
        std::size_t size = 0;
        if (cfg.use_lower) {
            size += std::string(cfg.avoid_ambiguous ? VOWELS_SAFE : VOWELS_LOWER).size();
            size += std::string(cfg.avoid_ambiguous ? CONSONANTS_SAFE : CONSONANTS_LOWER).size();
        }
        if (cfg.use_upper) {
            size += std::string(cfg.avoid_ambiguous ? VOWELS_SAFE : VOWELS_LOWER).size();
            size += std::string(cfg.avoid_ambiguous ? CONSONANTS_SAFE : CONSONANTS_LOWER).size();
        }
        if (cfg.use_digits) {
            size += std::string(cfg.avoid_ambiguous ? DIGITS_SAFE : DIGITS_ALL).size();
        }
        if (cfg.use_special) {
            size += std::string(cfg.avoid_ambiguous ? SPECIAL_SAFE : SPECIAL_BASIC).size();
        }
        return size > 0 ? size : 26;
    }
    std::string merged = merge_pools(build_active_pools(cfg));
    return merged.empty() ? 26 : merged.size();
}

std::string generate_pronounceable(const GeneratorConfig& cfg, RandomEngine& engine) {
    const std::string vowels = cfg.avoid_ambiguous ? VOWELS_SAFE : VOWELS_LOWER;
    const std::string consonants = cfg.avoid_ambiguous ? CONSONANTS_SAFE : CONSONANTS_LOWER;
    const std::string digits = cfg.avoid_ambiguous ? DIGITS_SAFE : DIGITS_ALL;
    const std::string specials = cfg.avoid_ambiguous ? SPECIAL_SAFE : SPECIAL_BASIC;

    std::size_t digit_tail = 0;
    if (cfg.use_digits && cfg.length >= 4) {
        digit_tail = std::min<std::size_t>(3, std::max<std::size_t>(1, cfg.length / 4));
    }

    std::size_t special_tail = 0;
    if (cfg.use_special && cfg.length > digit_tail + 2) {
        special_tail = 1;
    }

    const std::size_t word_len = (cfg.length > digit_tail + special_tail)
                                     ? (cfg.length - digit_tail - special_tail)
                                     : cfg.length;

    std::string result;
    result.reserve(cfg.length);

    bool use_consonant = true;
    for (std::size_t i = 0; i < word_len; ++i) {
        char ch = 'a';
        if (use_consonant) {
            ch = consonants[engine.index(consonants.size())];
        } else {
            ch = vowels[engine.index(vowels.size())];
        }

        if (cfg.use_upper && (i == 0 || engine.chance(0.20))) {
            ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
        } else if (!cfg.use_lower) {
            ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
        }

        result.push_back(ch);
        use_consonant = !use_consonant;
    }

    for (std::size_t i = 0; i < digit_tail && result.size() < cfg.length; ++i) {
        result.push_back(digits[engine.index(digits.size())]);
    }

    for (std::size_t i = 0; i < special_tail && result.size() < cfg.length; ++i) {
        result.push_back(specials[engine.index(specials.size())]);
    }

    while (result.size() < cfg.length) {
        if (!digits.empty() && cfg.use_digits) {
            result.push_back(digits[engine.index(digits.size())]);
        } else {
            result.push_back(vowels[engine.index(vowels.size())]);
        }
    }

    if (result.size() > cfg.length) {
        result.resize(cfg.length);
    }

    return result;
}

std::string generate_standard(const GeneratorConfig& cfg, RandomEngine& engine) {
    std::vector<std::string> pools = build_active_pools(cfg);
    if (pools.empty()) {
        pools.push_back(get_pool(LOWERCASE_ALL, LOWERCASE_SAFE, cfg.avoid_ambiguous));
    }

    const std::string combined = merge_pools(pools);
    std::vector<char> buffer;
    buffer.reserve(cfg.length);

    if (cfg.require_each_selected_type) {
        for (const auto& pool : pools) {
            if (!pool.empty() && buffer.size() < cfg.length) {
                buffer.push_back(pool[engine.index(pool.size())]);
            }
        }
    }

    while (buffer.size() < cfg.length) {
        buffer.push_back(combined[engine.index(combined.size())]);
    }

    engine.shuffle(buffer);

    return std::string(buffer.begin(), buffer.end());
}

std::string generate_password(const GeneratorConfig& cfg, RandomEngine& engine) {
    if (cfg.pronounceable_mode) {
        return generate_pronounceable(cfg, engine);
    }
    return generate_standard(cfg, engine);
}

std::string classify_strength(double entropy, std::size_t length) {
    if (length < 6 || entropy < 35.0) {
        return "Слабый";
    }
    if (entropy < 55.0) {
        return "Средний";
    }
    if (entropy < 80.0) {
        return "Надёжный";
    }
    return "Очень надёжный";
}

PasswordReport analyze_password(const std::string& password, const GeneratorConfig& cfg) {
    PasswordReport report;
    report.password = password;

    for (unsigned char uc : password) {
        if (std::islower(uc)) {
            report.has_lower = true;
        } else if (std::isupper(uc)) {
            report.has_upper = true;
        } else if (std::isdigit(uc)) {
            report.has_digit = true;
        } else {
            report.has_special = true;
        }
    }

    const std::size_t alphabet = estimate_alphabet_size(cfg);
    if (!password.empty() && alphabet > 1) {
        report.entropy_bits = static_cast<double>(password.size()) * std::log2(static_cast<double>(alphabet));
    }
    report.strength_label = classify_strength(report.entropy_bits, password.size());
    return report;
}

bool save_reports_to_file(const std::string& filename, const std::vector<PasswordReport>& reports) {
    std::ofstream out(filename, std::ios::out | std::ios::trunc);
    if (!out.is_open()) {
        return false;
    }

    out << "Сгенерированные пароли\n";
    out << "====================\n\n";
    for (std::size_t i = 0; i < reports.size(); ++i) {
        out << (i + 1) << ". " << reports[i].password
            << "  [" << reports[i].strength_label
            << ", ~" << std::fixed << std::setprecision(1) << reports[i].entropy_bits << " бит]\n";
    }
    return out.good();
}

void clear_input_line() {
    std::cin.clear();
    std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
}

int read_int_in_range(const std::string& prompt, int min_val, int max_val, int default_val) {
    while (true) {
        std::cout << prompt << " [" << min_val << ".." << max_val << ", по умолч. " << default_val << "]: ";
        std::string line;
        if (!std::getline(std::cin, line)) {
            return default_val;
        }
        if (line.empty()) {
            return default_val;
        }

        std::istringstream iss(line);
        int value = 0;
        char extra = '\0';
        if ((iss >> value) && !(iss >> extra) && value >= min_val && value <= max_val) {
            return value;
        }
        std::cout << "Ошибка: введите целое число от " << min_val << " до " << max_val << ".\n";
    }
}

bool read_yes_no(const std::string& prompt, bool default_val) {
    const char hint = default_val ? 'Y' : 'N';
    while (true) {
        std::cout << prompt << " (y/n, по умолч. " << hint << "): ";
        std::string line;
        if (!std::getline(std::cin, line)) {
            return default_val;
        }
        if (line.empty()) {
            return default_val;
        }

        char c = static_cast<char>(std::tolower(static_cast<unsigned char>(line[0])));
        if (c == 'y' || c == 'д') {
            return true;
        }
        if (c == 'n' || c == 'н') {
            return false;
        }
        std::cout << "Ошибка: введите 'y' (да) или 'n' (нет).\n";
    }
}

std::string read_filename(const std::string& prompt, const std::string& default_name) {
    std::cout << prompt << " [по умолч. " << default_name << "]: ";
    std::string line;
    if (!std::getline(std::cin, line) || line.empty()) {
        return default_name;
    }
    return line;
}

void print_config_summary(const GeneratorConfig& cfg) {
    std::cout << "\n--- Текущие настройки ---\n";
    std::cout << "Режим:               " << (cfg.pronounceable_mode ? "Читаемый (слоги)" : "Стандартный") << "\n";
    std::cout << "Длина пароля:        " << cfg.length << "\n";
    std::cout << "Количество:          " << cfg.count << "\n";
    std::cout << "Строчные буквы (a-z): " << (cfg.use_lower ? "да" : "нет") << "\n";
    std::cout << "Прописные (A-Z):     " << (cfg.use_upper ? "да" : "нет") << "\n";
    std::cout << "Цифры (0-9):         " << (cfg.use_digits ? "да" : "нет") << "\n";
    std::cout << "Спецсимволы:         " << (cfg.use_special ? "да" : "нет") << "\n";
    std::cout << "Без похожих символов: " << (cfg.avoid_ambiguous ? "да" : "нет") << "\n";
    std::cout << "Сохранять в файл:    " << (cfg.save_to_file ? cfg.output_filename : "нет") << "\n";
    std::cout << "-------------------------\n\n";
}

void configure_interactive(GeneratorConfig& cfg) {
    std::cout << "\n=== Настройка генератора обычных паролей ===\n";
    cfg.length = static_cast<std::size_t>(read_int_in_range("Длина пароля", 4, 128, static_cast<int>(cfg.length)));
    cfg.count = read_int_in_range("Сколько паролей сгенерировать", 1, 100, cfg.count);
    cfg.pronounceable_mode = read_yes_no("Использовать читаемый слоговой режим", cfg.pronounceable_mode);
    cfg.use_lower = read_yes_no("Включить строчные буквы", cfg.use_lower);
    cfg.use_upper = read_yes_no("Включить прописные буквы", cfg.use_upper);
    cfg.use_digits = read_yes_no("Включить цифры", cfg.use_digits);
    cfg.use_special = read_yes_no("Включить базовые спецсимволы", cfg.use_special);
    cfg.avoid_ambiguous = read_yes_no("Исключить похожие символы (0/O, 1/l/I)", cfg.avoid_ambiguous);

    if (!cfg.pronounceable_mode) {
        cfg.require_each_selected_type = read_yes_no(
            "Гарантировать наличие хотя бы одного символа из каждого выбранного набора",
            cfg.require_each_selected_type);
    }

    if (!cfg.use_lower && !cfg.use_upper && !cfg.use_digits && !cfg.use_special) {
        std::cout << "Ни один набор не выбран — автоматически включены строчные буквы.\n";
        cfg.use_lower = true;
    }

    cfg.save_to_file = read_yes_no("Сохранить результат в текстовый файл", cfg.save_to_file);
    if (cfg.save_to_file) {
        cfg.output_filename = read_filename("Имя файла", cfg.output_filename);
    }
}

void run_generation(const GeneratorConfig& cfg, RandomEngine& engine) {
    std::vector<PasswordReport> reports;
    reports.reserve(static_cast<std::size_t>(cfg.count));

    for (int i = 0; i < cfg.count; ++i) {
        std::string pwd = generate_password(cfg, engine);
        reports.push_back(analyze_password(pwd, cfg));
    }

    std::cout << "\n=== Результат генерации ===\n";
    for (std::size_t i = 0; i < reports.size(); ++i) {
        const auto& r = reports[i];
        std::cout << std::setw(2) << (i + 1) << ") "
                  << std::setw(static_cast<int>(std::max<std::size_t>(16, cfg.length + 2))) << std::left << r.password
                  << " | " << std::setw(14) << r.strength_label
                  << " | ~" << std::fixed << std::setprecision(1) << r.entropy_bits << " бит\n";
    }

    std::cout << "===========================\n";

    if (cfg.save_to_file) {
        if (save_reports_to_file(cfg.output_filename, reports)) {
            std::cout << "Пароли сохранены в файл: " << cfg.output_filename << "\n";
        } else {
            std::cout << "Ошибка записи в файл: " << cfg.output_filename << "\n";
        }
    }
}

void print_main_menu() {
    std::cout << "\n========================================\n";
    std::cout << "      ГЕНЕРАТОР ОБЫЧНЫХ ПАРОЛЕЙ (C++17)   \n";
    std::cout << "========================================\n";
    std::cout << "1. Быстрая генерация по текущим настройкам\n";
    std::cout << "2. Настроить параметры и сгенерировать\n";
    std::cout << "3. Профиль «Обычный читаемый пароль» (12 симв.)\n";
    std::cout << "4. Профиль «Стандартный аккаунт» (14 симв., без 0/O/1/l/I)\n";
    std::cout << "5. Показать текущие настройки\n";
    std::cout << "0. Выход\n";
    std::cout << "----------------------------------------\n";
}

void apply_readable_preset(GeneratorConfig& cfg) {
    cfg.length = 12;
    cfg.count = 5;
    cfg.pronounceable_mode = true;
    cfg.use_lower = true;
    cfg.use_upper = true;
    cfg.use_digits = true;
    cfg.use_special = false;
    cfg.avoid_ambiguous = true;
}

void apply_standard_account_preset(GeneratorConfig& cfg) {
    cfg.length = 14;
    cfg.count = 5;
    cfg.pronounceable_mode = false;
    cfg.use_lower = true;
    cfg.use_upper = true;
    cfg.use_digits = true;
    cfg.use_special = false;
    cfg.avoid_ambiguous = true;
    cfg.require_each_selected_type = true;
}

void wait_for_enter() {
    if (!std::cin.good()) {
        std::cin.clear();
        return;
    }
    std::cout << "\nНажмите Enter, чтобы вернуться в меню...";
    std::string dummy;
    std::getline(std::cin, dummy);
}

} // namespace passgen

int main() {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif

    std::ios::sync_with_stdio(true);

    passgen::RandomEngine engine;
    passgen::GeneratorConfig config;
    passgen::apply_standard_account_preset(config);

    bool running = true;
    while (running) {
        passgen::print_main_menu();
        int choice = passgen::read_int_in_range("Выберите пункт меню", 0, 5, 1);

        switch (choice) {
            case 1:
                passgen::run_generation(config, engine);
                passgen::wait_for_enter();
                break;
            case 2:
                passgen::configure_interactive(config);
                passgen::run_generation(config, engine);
                passgen::wait_for_enter();
                break;
            case 3:
                passgen::apply_readable_preset(config);
                passgen::print_config_summary(config);
                passgen::run_generation(config, engine);
                passgen::wait_for_enter();
                break;
            case 4:
                passgen::apply_standard_account_preset(config);
                passgen::print_config_summary(config);
                passgen::run_generation(config, engine);
                passgen::wait_for_enter();
                break;
            case 5:
                passgen::print_config_summary(config);
                passgen::wait_for_enter();
                break;
            case 0:
                running = false;
                std::cout << "Выход из программы.\n";
                break;
            default:
                break;
        }
    }

    return 0;
}




