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
#include <conio.h>
#include <windows.h>
#else
#include <termios.h>
#include <unistd.h>
#endif

namespace passgen {

// --- ANSI Цвета и стили ---
namespace ui {
    constexpr const char* RESET   = "\033[0m";
    constexpr const char* BOLD    = "\033[1m";
    constexpr const char* DIM     = "\033[2m";

    constexpr const char* CYAN    = "\033[38;5;51m";
    constexpr const char* BLUE    = "\033[38;5;39m";
    constexpr const char* PURPLE  = "\033[38;5;141m";
    constexpr const char* GREEN   = "\033[38;5;84m";
    constexpr const char* YELLOW  = "\033[38;5;221m";
    constexpr const char* ORANGE  = "\033[38;5;208m";
    constexpr const char* RED     = "\033[38;5;203m";
    constexpr const char* WHITE   = "\033[38;5;255m";
    constexpr const char* GRAY    = "\033[38;5;244m";

    constexpr const char* BG_SEL  = "\033[48;5;24m"; // Фон активной «кнопки»

    void init_console() {
#ifdef _WIN32
        SetConsoleOutputCP(CP_UTF8);
        SetConsoleCP(CP_UTF8);
        HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
        if (hOut != INVALID_HANDLE_VALUE) {
            DWORD mode = 0;
            if (GetConsoleMode(hOut, &mode)) {
                mode |= ENABLE_VIRTUAL_TERMINAL_PROCESSING;
                SetConsoleMode(hOut, mode);
            }
        }
#endif
    }

    void clear_screen() {
        std::cout << "\033[2J\033[H" << std::flush;
    }

    void print_banner() {
        std::cout << CYAN << BOLD;
        std::cout << "  ╔══════════════════════════════════════════════════════════╗\n";
        std::cout << "  ║" << PURPLE << "   ██████╗  █████╗ ███████╗███████╗ ██████╗ ███████╗███╗  " << CYAN << "║\n";
        std::cout << "  ║" << PURPLE << "   ██╔══██╗██╔══██╗██╔════╝██╔════╝██╔════╝ ██╔════╝████╗ " << CYAN << "║\n";
        std::cout << "  ║" << BLUE   << "   ██████╔╝███████║███████╗███████╗██║  ███╗█████╗  ██╔██╗" << CYAN << "║\n";
        std::cout << "  ║" << BLUE   << "   ██╔═══╝ ██╔══██║╚════██║╚════██║██║   ██║██╔══╝  ██║╚██║" << CYAN << "║\n";
        std::cout << "  ║" << CYAN   << "   ██║     ██║  ██║███████║███████║╚██████╔╝███████╗██║ ╚█║" << CYAN << "║\n";
        std::cout << "  ║" << GRAY   << "               ГЕНЕРАТОР НАДЁЖНЫХ ПАРОЛЕЙ C++17            " << CYAN << "║\n";
        std::cout << "  ╚══════════════════════════════════════════════════════════╝\n";
        std::cout << RESET << "\n";
    }

    // Чтение клавиши (стрелки вверх/вниз, Enter, цифры)
    int read_key() {
#ifdef _WIN32
        int ch = _getch();
        if (ch == 0 || ch == 224) {
            int ext = _getch();
            if (ext == 72) return 1001; // UP
            if (ext == 80) return 1002; // DOWN
            return 0;
        }
        return ch;
#else
        struct termios oldt, newt;
        tcgetattr(STDIN_FILENO, &oldt);
        newt = oldt;
        newt.c_lflag &= ~(ICANON | ECHO);
        tcsetattr(STDIN_FILENO, TCSANOW, &newt);
        int ch = getchar();
        if (ch == 27) {
            if (getchar() == '[') {
                int arrow = getchar();
                tcsetattr(STDIN_FILENO, TCSANOW, &oldt);
                if (arrow == 'A') return 1001; // UP
                if (arrow == 'B') return 1002; // DOWN
                return 0;
            }
        }
        tcsetattr(STDIN_FILENO, TCSANOW, &oldt);
        return ch;
#endif
    }

    std::string strength_bar(double entropy) {
        int filled = std::clamp(static_cast<int>(entropy / 10.0), 1, 10);
        const char* color = RED;
        if (entropy >= 80.0) color = GREEN;
        else if (entropy >= 55.0) color = CYAN;
        else if (entropy >= 35.0) color = YELLOW;

        std::string bar = color;
        for (int i = 0; i < filled; ++i) bar += "█";
        bar += GRAY;
        for (int i = filled; i < 10; ++i) bar += "░";
        bar += RESET;
        return bar;
    }
} // namespace ui

// --- Константы алфавитов ---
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
        if (max_exclusive <= 1) return 0;
        std::uniform_int_distribution<std::size_t> dist(0, max_exclusive - 1);
        return dist(rng_);
    }

    bool chance(double probability) {
        if (probability <= 0.0) return false;
        if (probability >= 1.0) return true;
        std::bernoulli_distribution dist(probability);
        return dist(rng_);
    }

    template <typename Container>
    void shuffle(Container& c) {
        if (c.size() > 1) std::shuffle(c.begin(), c.end(), rng_);
    }

private:
    std::mt19937_64 rng_;

    static std::seed_seq create_seed_seq() {
        std::random_device rd;
        std::array<std::uint32_t, 8> seeds{};
        for (auto& s : seeds) s = rd();
        return std::seed_seq(seeds.begin(), seeds.end());
    }
};

std::string get_pool(const char* all_chars, const char* safe_chars, bool avoid_ambiguous) {
    return std::string(avoid_ambiguous ? safe_chars : all_chars);
}

std::vector<std::string> build_active_pools(const GeneratorConfig& cfg) {
    std::vector<std::string> pools;
    if (cfg.use_lower)   pools.push_back(get_pool(LOWERCASE_ALL, LOWERCASE_SAFE, cfg.avoid_ambiguous));
    if (cfg.use_upper)   pools.push_back(get_pool(UPPERCASE_ALL, UPPERCASE_SAFE, cfg.avoid_ambiguous));
    if (cfg.use_digits)  pools.push_back(get_pool(DIGITS_ALL, DIGITS_SAFE, cfg.avoid_ambiguous));
    if (cfg.use_special) pools.push_back(get_pool(SPECIAL_BASIC, SPECIAL_SAFE, cfg.avoid_ambiguous));
    return pools;
}

std::string merge_pools(const std::vector<std::string>& pools) {
    std::string combined;
    for (const auto& p : pools) combined += p;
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
        if (cfg.use_digits)  size += std::string(cfg.avoid_ambiguous ? DIGITS_SAFE : DIGITS_ALL).size();
        if (cfg.use_special) size += std::string(cfg.avoid_ambiguous ? SPECIAL_SAFE : SPECIAL_BASIC).size();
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

    std::size_t digit_tail = (cfg.use_digits && cfg.length >= 4)
        ? std::min<std::size_t>(3, std::max<std::size_t>(1, cfg.length / 4)) : 0;
    std::size_t special_tail = (cfg.use_special && cfg.length > digit_tail + 2) ? 1 : 0;
    const std::size_t word_len = (cfg.length > digit_tail + special_tail)
        ? (cfg.length - digit_tail - special_tail) : cfg.length;

    std::string result;
    result.reserve(cfg.length);

    bool use_consonant = true;
    for (std::size_t i = 0; i < word_len; ++i) {
        char ch = use_consonant ? consonants[engine.index(consonants.size())]
                                : vowels[engine.index(vowels.size())];
        if (cfg.use_upper && (i == 0 || engine.chance(0.20))) {
            ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
        } else if (!cfg.use_lower) {
            ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
        }
        result.push_back(ch);
        use_consonant = !use_consonant;
    }

    for (std::size_t i = 0; i < digit_tail && result.size() < cfg.length; ++i)
        result.push_back(digits[engine.index(digits.size())]);
    for (std::size_t i = 0; i < special_tail && result.size() < cfg.length; ++i)
        result.push_back(specials[engine.index(specials.size())]);
    while (result.size() < cfg.length)
        result.push_back((!digits.empty() && cfg.use_digits)
            ? digits[engine.index(digits.size())] : vowels[engine.index(vowels.size())]);
    if (result.size() > cfg.length) result.resize(cfg.length);
    return result;
}

std::string generate_standard(const GeneratorConfig& cfg, RandomEngine& engine) {
    std::vector<std::string> pools = build_active_pools(cfg);
    if (pools.empty())
        pools.push_back(get_pool(LOWERCASE_ALL, LOWERCASE_SAFE, cfg.avoid_ambiguous));

    const std::string combined = merge_pools(pools);
    std::vector<char> buffer;
    buffer.reserve(cfg.length);

    if (cfg.require_each_selected_type) {
        for (const auto& pool : pools) {
            if (!pool.empty() && buffer.size() < cfg.length)
                buffer.push_back(pool[engine.index(pool.size())]);
        }
    }
    while (buffer.size() < cfg.length)
        buffer.push_back(combined[engine.index(combined.size())]);

    engine.shuffle(buffer);
    return std::string(buffer.begin(), buffer.end());
}

std::string generate_password(const GeneratorConfig& cfg, RandomEngine& engine) {
    return cfg.pronounceable_mode ? generate_pronounceable(cfg, engine)
                                  : generate_standard(cfg, engine);
}

std::string classify_strength(double entropy, std::size_t length) {
    if (length < 6 || entropy < 35.0) return "Слабый";
    if (entropy < 55.0) return "Средний";
    if (entropy < 80.0) return "Надёжный";
    return "Очень надёжный";
}

PasswordReport analyze_password(const std::string& password, const GeneratorConfig& cfg) {
    PasswordReport report;
    report.password = password;
    for (unsigned char uc : password) {
        if (std::islower(uc)) report.has_lower = true;
        else if (std::isupper(uc)) report.has_upper = true;
        else if (std::isdigit(uc)) report.has_digit = true;
        else report.has_special = true;
    }
    const std::size_t alphabet = estimate_alphabet_size(cfg);
    if (!password.empty() && alphabet > 1)
        report.entropy_bits = static_cast<double>(password.size()) * std::log2(static_cast<double>(alphabet));
    report.strength_label = classify_strength(report.entropy_bits, password.size());
    return report;
}

bool save_reports_to_file(const std::string& filename, const std::vector<PasswordReport>& reports) {
    std::ofstream out(filename, std::ios::out | std::ios::trunc);
    if (!out.is_open()) return false;
    out << "Сгенерированные пароли\n====================\n\n";
    for (std::size_t i = 0; i < reports.size(); ++i) {
        out << (i + 1) << ". " << reports[i].password
            << "  [" << reports[i].strength_label
            << ", ~" << std::fixed << std::setprecision(1) << reports[i].entropy_bits << " бит]\n";
    }
    return out.good();
}

int read_int_in_range(const std::string& prompt, int min_val, int max_val, int default_val) {
    while (true) {
        std::cout << ui::CYAN << "  ▸ " << ui::WHITE << prompt << ui::GRAY
                  << " [" << min_val << ".." << max_val << ", Enter = " << default_val << "]: " << ui::RESET;
        std::string line;
        if (!std::getline(std::cin, line) || line.empty()) return default_val;
        std::istringstream iss(line);
        int value = 0;
        char extra = '\0';
        if ((iss >> value) && !(iss >> extra) && value >= min_val && value <= max_val) return value;
        std::cout << ui::RED << "  ✗ Введите целое число от " << min_val << " до " << max_val << ".\n" << ui::RESET;
    }
}

bool read_yes_no(const std::string& prompt, bool default_val) {
    const char hint = default_val ? 'Y' : 'N';
    while (true) {
        std::cout << ui::CYAN << "  ▸ " << ui::WHITE << prompt << ui::GRAY
                  << " (y/n, Enter = " << hint << "): " << ui::RESET;
        std::string line;
        if (!std::getline(std::cin, line) || line.empty()) return default_val;
        char c = static_cast<char>(std::tolower(static_cast<unsigned char>(line[0])));
        if (c == 'y' || c == 'д') return true;
        if (c == 'n' || c == 'н') return false;
        std::cout << ui::RED << "  ✗ Введите 'y' (да) или 'n' (нет).\n" << ui::RESET;
    }
}

std::string read_filename(const std::string& prompt, const std::string& default_name) {
    std::cout << ui::CYAN << "  ▸ " << ui::WHITE << prompt << ui::GRAY
              << " [Enter = " << default_name << "]: " << ui::RESET;
    std::string line;
    if (!std::getline(std::cin, line) || line.empty()) return default_name;
    return line;
}

void print_config_summary(const GeneratorConfig& cfg) {
    auto badge = [](bool v) {
        return v ? std::string(ui::GREEN) + " ВКЛ " + ui::RESET
                 : std::string(ui::RED)   + "ВЫКЛ " + ui::RESET;
    };

    std::cout << ui::PURPLE << "  ╭────────────────── Текущие настройки ──────────────────╮\n" << ui::RESET;
    std::cout << ui::PURPLE << "  │ " << ui::GRAY << "Режим:                 " << ui::WHITE
              << std::left << std::setw(31) << (cfg.pronounceable_mode ? "Читаемый (слоги)" : "Стандартный")
              << ui::PURPLE << "│\n" << ui::RESET;
    std::cout << ui::PURPLE << "  │ " << ui::GRAY << "Длина / Количество:    " << ui::CYAN << cfg.length
              << ui::GRAY << " симв.  /  " << ui::CYAN << cfg.count << ui::GRAY << " шт."
              << std::string(std::max(0, 19 - static_cast<int>(std::to_string(cfg.length).size() + std::to_string(cfg.count).size())), ' ')
              << ui::PURPLE << "│\n" << ui::RESET;
    std::cout << ui::PURPLE << "  │ " << ui::GRAY << "Строчные (a-z):        " << badge(cfg.use_lower)
              << "                          " << ui::PURPLE << "│\n" << ui::RESET;
    std::cout << ui::PURPLE << "  │ " << ui::GRAY << "Прописные (A-Z):       " << badge(cfg.use_upper)
              << "                          " << ui::PURPLE << "│\n" << ui::RESET;
    std::cout << ui::PURPLE << "  │ " << ui::GRAY << "Цифры (0-9):           " << badge(cfg.use_digits)
              << "                          " << ui::PURPLE << "│\n" << ui::RESET;
    std::cout << ui::PURPLE << "  │ " << ui::GRAY << "Спецсимволы:           " << badge(cfg.use_special)
              << "                          " << ui::PURPLE << "│\n" << ui::RESET;
    std::cout << ui::PURPLE << "  │ " << ui::GRAY << "Без похожих (0/O/1/l): " << badge(cfg.avoid_ambiguous)
              << "                          " << ui::PURPLE << "│\n" << ui::RESET;
    std::cout << ui::PURPLE << "  │ " << ui::GRAY << "Сохранение в файл:     " << ui::WHITE
              << std::left << std::setw(31) << (cfg.save_to_file ? cfg.output_filename : "нет")
              << ui::PURPLE << "│\n" << ui::RESET;
    std::cout << ui::PURPLE << "  ╰───────────────────────────────────────────────────────╯\n\n" << ui::RESET;
}

void configure_interactive(GeneratorConfig& cfg) {
    ui::clear_screen();
    ui::print_banner();
    std::cout << ui::CYAN << ui::BOLD << "  [ НАСТРОЙКА ПАРАМЕТРОВ ]\n\n" << ui::RESET;

    cfg.length = static_cast<std::size_t>(read_int_in_range("Длина пароля", 4, 128, static_cast<int>(cfg.length)));
    cfg.count = read_int_in_range("Количество паролей", 1, 100, cfg.count);
    cfg.pronounceable_mode = read_yes_no("Читаемый слоговой режим", cfg.pronounceable_mode);
    cfg.use_lower = read_yes_no("Строчные буквы (a-z)", cfg.use_lower);
    cfg.use_upper = read_yes_no("Прописные буквы (A-Z)", cfg.use_upper);
    cfg.use_digits = read_yes_no("Цифры (0-9)", cfg.use_digits);
    cfg.use_special = read_yes_no("Спецсимволы (!@#$...)", cfg.use_special);
    cfg.avoid_ambiguous = read_yes_no("Исключить похожие (0/O, 1/l/I)", cfg.avoid_ambiguous);

    if (!cfg.pronounceable_mode) {
        cfg.require_each_selected_type = read_yes_no("Минимум 1 символ каждого типа", cfg.require_each_selected_type);
    }
    if (!cfg.use_lower && !cfg.use_upper && !cfg.use_digits && !cfg.use_special) {
        std::cout << ui::YELLOW << "  ! Ни один набор не выбран — включены строчные буквы.\n" << ui::RESET;
        cfg.use_lower = true;
    }
    cfg.save_to_file = read_yes_no("Сохранить результат в файл", cfg.save_to_file);
    if (cfg.save_to_file) cfg.output_filename = read_filename("Имя файла", cfg.output_filename);
}

void run_generation(const GeneratorConfig& cfg, RandomEngine& engine) {
    std::vector<PasswordReport> reports;
    reports.reserve(static_cast<std::size_t>(cfg.count));
    for (int i = 0; i < cfg.count; ++i)
        reports.push_back(analyze_password(generate_password(cfg, engine), cfg));

    std::cout << ui::CYAN << "  ╭────────────────── Результат генерации ──────────────────╮\n" << ui::RESET;
    for (std::size_t i = 0; i < reports.size(); ++i) {
        const auto& r = reports[i];
        const char* st_color = (r.entropy_bits >= 80.0) ? ui::GREEN :
                               (r.entropy_bits >= 55.0) ? ui::CYAN :
                               (r.entropy_bits >= 35.0) ? ui::YELLOW : ui::RED;
        std::cout << "  " << ui::GRAY << std::setw(2) << (i + 1) << ". "
                  << ui::WHITE << ui::BOLD << std::left << std::setw(static_cast<int>(std::max<std::size_t>(16, cfg.length + 2))) << r.password
                  << ui::RESET << " " << ui::strength_bar(r.entropy_bits) << " "
                  << st_color << std::setw(14) << r.strength_label
                  << ui::GRAY << " ~" << std::fixed << std::setprecision(1) << r.entropy_bits << " бит\n" << ui::RESET;
    }
    std::cout << ui::CYAN << "  ╰─────────────────────────────────────────────────────────╯\n" << ui::RESET;

    if (cfg.save_to_file) {
        if (save_reports_to_file(cfg.output_filename, reports))
            std::cout << ui::GREEN << "\n  ✓ Пароли сохранены в файл: " << cfg.output_filename << "\n" << ui::RESET;
        else
            std::cout << ui::RED << "\n  ✗ Ошибка записи в файл: " << cfg.output_filename << "\n" << ui::RESET;
    }
}

void apply_readable_preset(GeneratorConfig& cfg) {
    cfg.length = 12; cfg.count = 5; cfg.pronounceable_mode = true;
    cfg.use_lower = true; cfg.use_upper = true; cfg.use_digits = true;
    cfg.use_special = false; cfg.avoid_ambiguous = true;
}

void apply_standard_account_preset(GeneratorConfig& cfg) {
    cfg.length = 14; cfg.count = 5; cfg.pronounceable_mode = false;
    cfg.use_lower = true; cfg.use_upper = true; cfg.use_digits = true;
    cfg.use_special = false; cfg.avoid_ambiguous = true; cfg.require_each_selected_type = true;
}

void wait_for_enter() {
    std::cout << ui::GRAY << "\n  Нажмите Enter, чтобы вернуться в меню..." << ui::RESET;
    std::string dummy;
    std::getline(std::cin, dummy);
}

// Интерактивное меню с «кнопками» и управлением стрелками
int show_interactive_menu() {
    const std::vector<std::pair<std::string, std::string>> items = {
        {"1", "⚡ Быстрая генерация по текущим настройкам"},
        {"2", "⚙  Настроить параметры и сгенерировать"},
        {"3", "📖 Профиль «Читаемый пароль» (12 симв.)"},
        {"4", "🛡  Профиль «Стандартный аккаунт» (14 симв.)"},
        {"5", "📋 Показать текущие настройки"},
        {"0", "✖  Выход"}
    };

    int selected = 0;
    while (true) {
        ui::clear_screen();
        ui::print_banner();
        std::cout << ui::GRAY << "  Управление: " << ui::WHITE << "↑ / ↓" << ui::GRAY
                  << " выбор   " << ui::WHITE << "Enter" << ui::GRAY << " подтвердить   "
                  << ui::WHITE << "1-5 / 0" << ui::GRAY << " быстрый запуск\n\n" << ui::RESET;

        for (std::size_t i = 0; i < items.size(); ++i) {
            bool active = (static_cast<int>(i) == selected);
            if (active) {
                std::cout << "   " << ui::CYAN << "╭──────────────────────────────────────────────────────╮\n" << ui::RESET;
                std::cout << "   " << ui::CYAN << "│" << ui::BG_SEL << ui::WHITE << ui::BOLD
                          << "  ▸ [" << items[i].first << "] " << items[i].second
                          << std::string(std::max(0, 48 - static_cast<int>(items[i].second.size())), ' ')
                          << ui::RESET << ui::CYAN << "│\n" << ui::RESET;
                std::cout << "   " << ui::CYAN << "╰──────────────────────────────────────────────────────╯\n" << ui::RESET;
            } else {
                std::cout << "   " << ui::GRAY << "  [" << items[i].first << "] " << items[i].second << "\n" << ui::RESET;
            }
        }

        int key = ui::read_key();
        if (key == 1001) { // UP
            selected = (selected - 1 + static_cast<int>(items.size())) % static_cast<int>(items.size());
        } else if (key == 1002) { // DOWN
            selected = (selected + 1) % static_cast<int>(items.size());
        } else if (key == '\r' || key == '\n') {
            return std::stoi(items[selected].first);
        } else if (key >= '0' && key <= '5') {
            return key - '0';
        }
    }
}

} // namespace passgen

int main() {
    passgen::ui::init_console();
    passgen::RandomEngine engine;
    passgen::GeneratorConfig config;
    passgen::apply_standard_account_preset(config);

    bool running = true;
    while (running) {
        int choice = passgen::show_interactive_menu();
        passgen::ui::clear_screen();
        passgen::ui::print_banner();

        switch (choice) {
            case 1:
                passgen::run_generation(config, engine);
                passgen::wait_for_enter();
                break;
            case 2:
                passgen::configure_interactive(config);
                std::cout << "\n";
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
                std::cout << passgen::ui::CYAN << "  До встречи! Берегите свои пароли.\n" << passgen::ui::RESET;
                break;
            default:
                break;
        }
    }
    return 0;
}


