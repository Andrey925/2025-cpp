
#ifdef _MSC_VER
#pragma execution_character_set("utf-8")
#endif
#include <algorithm>
#include <atomic>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <cstring>
#include <exception>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <limits>
#include <mutex>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#endif
namespace wavebench {
    using std::size_t;
    using std::string;
    using grid = std::vector<double>;
    using field_fn = std::function<double(double, double)>;
    constexpr double pi = 3.14159265358979323846;
    struct error : std::runtime_error {
        using std::runtime_error::runtime_error;
    };
    struct config_error : error {
        using error::error;
    };
    struct numerics_error : error {
        size_t region, step, x, y;
        numerics_error(size_t r, size_t n, size_t i, size_t j)
            : error("NaN/Inf: область " + std::to_string(r) + ", шаг " + std::to_string(n) +
                ", узел (" + std::to_string(i) + "," + std::to_string(j) + ")"),
            region(r), step(n), x(i), y(j) {
        }
    };
    enum class edge { fixed, mirror, periodic };
    struct config {
        size_t w = 256, h = 256, threads = 4, cols = 4, rows = 4, interval = 24;
        double rho = 0.5, gamma = 0, epsilon = 0;
        edge boundary = edge::mirror;
        field_fn initial, initial_prev;
        string directory = ".";
        size_t nan_step = 0, nan_index = 0;
    };
    config preset(bool control = false) {
        config c;
        if (control) {
            c.w = 12;
            c.h = 9;
        }
        c.initial = [](double x, double y) { return .1 * std::sin(pi * x) * std::sin(pi * y); };
        return c;
    }
    struct block {
        size_t x0, x1, y0, y1;
    };
    struct report {
        double peak = 0, energy = 0;
        size_t bad = SIZE_MAX;
    };
    struct metrics {
        size_t steps = 0, threads = 0;
        double peak = 0, energy = 0;
    };
    void validate(const config& c) {
        if (c.w < 3 || c.h < 3 || c.w > 16777216 / c.h || !c.initial)
            throw config_error("Размер сетки или начальный профиль");
        if (!c.threads || !c.rows || !c.cols || c.cols > c.w || c.rows > c.h)
            throw config_error("Проверьте число потоков и блоков");
        if (!(c.rho > 0 && c.rho <= std::sqrt(.5)) || !std::isfinite(c.gamma) || c.gamma < 0 ||
            !std::isfinite(c.epsilon) || c.epsilon < 0)
            throw config_error("Проверьте CFL, затухание и порог амплитуды");
    }
    std::vector<block> partition(const config& c) {
        std::vector<block> blocks;
        for (size_t j = 0; j < c.rows; ++j)
            for (size_t i = 0; i < c.cols; ++i)
                blocks.push_back({ i * c.w / c.cols, (i + 1) * c.w / c.cols, j * c.h / c.rows,
                                  (j + 1) * c.h / c.rows });
        return blocks;
    }
    bool fixed(const config& c, size_t x, size_t y) {
        return c.boundary == edge::fixed && (!x || !y || x + 1 == c.w || y + 1 == c.h);
    }
    report update(const config& c, const block& b, const grid& u, grid& prev, size_t step) {
        report r;
        const bool torus = c.boundary == edge::periodic;
        const size_t w = c.w, h = c.h;
        for (size_t y = b.y0; y < b.y1; ++y) {
            size_t up = (y ? y - 1
                : torus ? h - 1
                : 1) *
                w,
                down = (y + 1 < h ? y + 1
                    : torus ? 0
                    : h - 2) *
                w;
            for (size_t x = b.x0; x < b.x1; ++x) {
                size_t k = y * w + x;
                size_t left = x ? x - 1
                    : torus ? w - 1
                    : 1,
                    right = x + 1 < w ? x + 1
                    : torus ? 0
                    : w - 2;
                double a = u[y * w + right], d = u[y * w + left], f = u[down + x], g = u[up + x];
                double current = u[k], old = prev[k];
                double next = fixed(c, x, y)
                    ? 0
                    : 2 * current - old + c.rho * c.rho * (a + d + f + g - 4 * current) -
                    c.gamma * c.rho * (current - old);
                if (c.nan_step == step && k == c.nan_index)
                    next = std::numeric_limits<double>::quiet_NaN();
                if (!std::isfinite(next) && r.bad == SIZE_MAX)
                    r.bad = k;
                double v = (next - old) / (2 * c.rho);
                r.energy += .5 * v * v + .125 * ((a - d) * (a - d) + (f - g) * (f - g));
                r.peak = std::max(r.peak, std::abs(next));
                // Только владелец узла читает его старый слой. Соседи берутся из u.
                prev[k] = next;
            }
        }
        return r;
    }
    struct frame {
        size_t w, h, step;
        grid data;
    };
    static_assert(sizeof(double) == 8 && std::numeric_limits<double>::is_iec559, "IEEE 754 required");
    template <unsigned count> void put(std::ostream& out, std::uint64_t bits) {
        for (unsigned i = 0; i < count; ++i)
            out.put(static_cast<char>((bits >> (8U * i)) & 255U));
    }
    std::uint64_t get(std::istream& in, unsigned count) {
        std::uint64_t n = 0;
        for (unsigned i = 0; i < count; ++i) {
            int b = in.get();
            if (b < 0)
                throw error("Обрезанный кадр");
            n |= static_cast<std::uint64_t>(b) << (8U * i);
        }
        return n;
    }
    void save(const string& path, size_t w, size_t h, size_t step, const grid& u) {
        std::ofstream out(path, std::ios::binary);
        out.write("WBCH", 4);
        for (size_t n : {size_t(1), w, h, step})
            put<4>(out, n);
        for (double value : u) {
            std::uint64_t bits;
            std::memcpy(&bits, &value, 8);
            put<8>(out, bits);
        }
        out.close();
        if (!out)
            throw error("Не удалось записать " + path);
    }
    frame load(const string& path) {
        std::ifstream in(path, std::ios::binary);
        if (!in || get(in, 4) != 0x48434257)
            throw error("Не найден кадр WBCH");
        if (get(in, 4) != 1)
            throw error("Неизвестная версия WBCH");
        frame f{ static_cast<size_t>(get(in, 4)),
                static_cast<size_t>(get(in, 4)),
                static_cast<size_t>(get(in, 4)),
                {} };
        if (f.w < 3 || f.h < 3 || f.w > 16777216 / f.h)
            throw error("Неверные размеры кадра");
        in.seekg(0, std::ios::end);
        if (in.tellg() != static_cast<std::streamoff>(20 + 8 * f.w * f.h))
            throw error("Неверный размер файла");
        in.seekg(20);
        f.data.resize(f.w * f.h);
        for (double& value : f.data) {
            auto bits = get(in, 8);
            std::memcpy(&value, &bits, 8);
        }
        return f;
    }
    string frame_name(size_t n) {
        std::ostringstream s;
        s << "frame_" << std::setw(4) << std::setfill('0') << n << ".bin";
        return s.str();
    }
    void picture(const string& path, const grid& u, size_t w, size_t h) {
        double peak = 0;
        for (double z : u) {
            if (!std::isfinite(z))
                throw error("Не конечное число");
            peak = std::max(peak, std::abs(z));
        }
        std::ofstream out(path, std::ios::binary);
        out << "P5\n" << w << " " << h << "\n255\n";
        for (double z : u)
            out.put(static_cast<char>(std::lround(127.5 * (1 + (peak > 0 ? z / peak : 0)))));
        out.close();
        if (!out)
            throw error("Ошибка записи PGM");
    }
    // Один управляющий поток публикует задание, затем ждёт все отчёты.
    class team {
        std::mutex mutex;
        std::condition_variable start, finished;
        std::vector<std::thread> workers;
        size_t generation = 0, remaining = 0;
        bool closing = false;
        std::function<void(size_t)> task;
        std::exception_ptr failure;
        void worker(size_t id) {
            size_t seen = 0;
            std::unique_lock<std::mutex> lock(mutex);
            for (;;) {
                start.wait(lock, [&] { return closing || generation != seen; });
                if (closing)
                    return;
                seen = generation;
                lock.unlock();
                try {
                    task(id);
                }
                catch (...) {
                    std::lock_guard<std::mutex> guard(mutex);
                    if (!failure)
                        failure = std::current_exception();
                }
                lock.lock();
                if (--remaining == 0)
                    finished.notify_one();
            }
        }
        void close() {
            {
                std::lock_guard<std::mutex> guard(mutex);
                closing = true;
            }
            start.notify_all();
            for (auto& t : workers)
                if (t.joinable())
                    t.join();
        }

    public:
        team(size_t count, std::function<void(size_t)> fn) : task(std::move(fn)) {
            try {
                workers.reserve(count);
                for (size_t id = 0; id < count; ++id)
                    workers.emplace_back(&team::worker, this, id);
            }
            catch (...) {
                close();
                throw;
            }
        }
        ~team() { close(); }
        void step() {
            std::unique_lock<std::mutex> lock(mutex);
            remaining = workers.size();
            ++generation;
            start.notify_all();
            finished.wait(lock, [&] { return remaining == 0; });
            if (failure)
                std::rethrow_exception(failure);
        }
    };
    class bench {
        config c;
        grid current, previous;
        std::vector<block> blocks;
        mutable std::mutex state;
        bool active = false, broken = false;
        std::atomic<bool> cancel{ false };
        metrics m;
        void idle() const {
            if (active)
                throw error("Дождитесь завершения расчёта");
        }
        void compute(size_t count) {
            if (!count)
                return;
            std::vector<report> reports(blocks.size());
            size_t next = m.steps;
            team pool(c.threads, [&](size_t id) {
                for (size_t i = id; i < blocks.size(); i += c.threads)
                    reports[i] = update(c, blocks[i], current, previous, next);
                });
            for (size_t n = 0; n < count; ++n) {
                ++next;
                pool.step();
                double peak = 0, energy = 0;
                for (size_t i = 0; i < reports.size(); ++i) {
                    const auto& r = reports[i];
                    if (r.bad != SIZE_MAX) {
                        broken = true;
                        throw numerics_error(i, next, r.bad % c.w, r.bad / c.w);
                    }
                    energy += r.energy;
                    peak = std::max(peak, r.peak);
                }
                current.swap(previous);
                {
                    std::lock_guard<std::mutex> guard(state);
                    m = { next, c.threads, peak, energy };
                }
                if (c.interval && next % c.interval == 0)
                    save(c.directory + "/" + frame_name(next), c.w, c.h, next, current);
                if (cancel.load() || peak < c.epsilon)
                    break;
            }
        }

    public:
        explicit bench(config cfg) : c(std::move(cfg)) {
            validate(c);
            blocks = partition(c);
            m.threads = c.threads;
            current.resize(c.w * c.h);
            previous.resize(current.size());
            size_t shift = c.boundary == edge::periodic ? 0 : 1;
            for (size_t j = 0; j < c.h; ++j)
                for (size_t i = 0; i < c.w; ++i) {
                    size_t k = j * c.w + i;
                    if (fixed(c, i, j))
                        continue;
                    double x = double(i) / double(c.w - shift), y = double(j) / double(c.h - shift);
                    current[k] = c.initial(x, y);
                    previous[k] = c.initial_prev ? c.initial_prev(x, y) : current[k];
                    m.peak = std::max(m.peak, std::abs(current[k]));
                }
        }
        void run(size_t count) {
            {
                std::lock_guard<std::mutex> guard(state);
                idle();
                if (broken)
                    throw error("После аварии создайте стенд заново");
                if (count > UINT32_MAX - m.steps)
                    throw config_error("Слишком много шагов");
                cancel.store(false);
                active = true;
            }
            try {
                compute(count);
            }
            catch (...) {
                std::lock_guard<std::mutex> guard(state);
                active = false;
                throw;
            }
            std::lock_guard<std::mutex> guard(state);
            active = false;
        }
        void stop() { cancel.store(true); }
        bool running() const {
            std::lock_guard<std::mutex> guard(state);
            return active;
        }
        metrics stats() const {
            std::lock_guard<std::mutex> guard(state);
            return m;
        }
        size_t steps_done() const { return stats().steps; }
        grid field() const {
            std::lock_guard<std::mutex> guard(state);
            idle();
            return current;
        }
        void snapshot(const string& path) const {
            std::lock_guard<std::mutex> guard(state);
            idle();
            save(path, c.w, c.h, m.steps, current);
        }
    };
} // namespace wavebench
#ifndef WAVEBENCH_TEST
#include <memory>
namespace {
    using namespace wavebench;
    void show(metrics m) {
        std::cout << "Шаг " << m.steps << " | Потоков " << m.threads << " | max|u| = " << m.peak;
        if (m.steps)
            std::cout << " | E[" << m.steps - 1 << "] = " << m.energy;
        std::cout << "\n";
    }
    void control() {
        bench b(preset(true));
        for (int i = 1; i <= 2; ++i) {
            b.run(1);
            auto u = b.field();
            std::cout << "Шаг " << i << " | (5,4) = " << u[53] << " | (0,4) = " << u[48] << "\n";
        }
    }
    class session {
        config c = preset();
        std::unique_ptr<bench> b{ new bench(c) };
        std::thread job;
        std::atomic<bool> finished{ true };
        std::exception_ptr problem;
        void join() {
            if (job.joinable())
                job.join();
            if (problem) {
                auto p = problem;
                problem = nullptr;
                std::rethrow_exception(p);
            }
        }
        void reset(bool example) {
            auto cfg = preset();
            if (example) {
                cfg.interval = 16;
                cfg.epsilon = 1e-8;
            }
            b.reset(new bench(cfg));
            c = cfg;
            std::cout << "Шаг 0 | K = " << c.interval << " | Порог = " << c.epsilon << "\n";
        }

    public:
        ~session() {
            if (job.joinable()) {
                b->stop();
                job.join();
            }
        }
        bool command(const string& line) {
            std::istringstream in(line);
            string cmd, arg, extra;
            if (!(in >> cmd))
                return true;
            in >> arg;
            if (in >> extra)
                throw error("Лишний аргумент");
            if (finished.load())
                join();
            if (cmd == "exit")
                return false;
            if (cmd == "stat") {
                show(b->stats());
                return true;
            }
            if (cmd == "stop" || cmd == "wait") {
                if (cmd == "stop")
                    b->stop();
                join();
                show(b->stats());
                return true;
            }
            if (job.joinable())
                throw error("Идёт расчёт. Команды: stat, stop, wait");
            if (cmd == "check")
                control();
            else if (cmd == "reset" || cmd == "example")
                reset(cmd == "example");
            else if (cmd == "save") {
                b->snapshot("snapshot.bin");
                std::cout << "snapshot.bin\n";
            }
            else if (cmd == "image") {
                picture("wave.pgm", b->field(), c.w, c.h);
                std::cout << "wave.pgm\n";
            }
            else if (cmd == "open") {
                auto f = load(arg);
                std::cout << f.w << " x " << f.h << " | Шаг " << f.step
                    << " | Центр = " << f.data[(f.h / 2) * f.w + f.w / 2] << "\n";
            }
            else if (cmd == "run" || cmd == "start") {
                size_t count = 0;
                std::istringstream number(arg);
                if (arg.empty() || arg[0] == '-' || !(number >> count) || !number.eof() || !count ||
                    count > 100000)
                    throw error("Задайте от 1 до 100000 шагов");
                if (cmd == "run") {
                    b->run(count);
                    show(b->stats());
                }
                else {
                    finished.store(false);
                    job = std::thread([this, count] {
                        try {
                            b->run(count);
                        }
                        catch (...) {
                            problem = std::current_exception();
                        }
                        finished.store(true);
                        });
                    while (!finished.load() && !b->running())
                        std::this_thread::yield();
                    std::cout << "Расчёт запущен. Для остановки введите stop\n";
                }
            }
            else
                throw error("Неизвестная команда");
            return true;
        }
    };
} // namespace
int main() try {
#ifdef _WIN32
    SetConsoleCP(CP_UTF8);
    SetConsoleOutputCP(CP_UTF8);
#endif
    std::cout << std::setprecision(16)
        << "WaveBench 7 | 256 x 256 | 4 потока | кадр каждые 24 шага\n"
        << "check — проверка | run N — расчёт | start N — в фоне\n"
        << "stat — состояние | stop — остановить | wait — дождаться\n"
        << "save — снимок | image — рисунок | open файл.bin — проверить файл\n"
        << "reset — сначала | example — режим примера | exit — выход\n";
    session s;
    string line;
    while (std::cout << "> " && std::getline(std::cin, line)) {
        try {
            if (!s.command(line))
                break;
        }
        catch (const std::exception& e) {
            std::cerr << "Ошибка: " << e.what() << "\n";
        }
    }
}
catch (const std::exception& e) {
    std::cerr << e.what() << "\n";
    return 1;
}
#endif
