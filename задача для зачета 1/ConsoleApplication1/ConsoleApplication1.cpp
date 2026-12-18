
#ifdef _MSC_VER
#pragma execution_character_set("utf-8")
#endif
#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <fcntl.h>
#include <iostream>
#include <iterator>
#include <map>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <sys/stat.h>
#include <utility>
#include <vector>
#ifdef _WIN32
#define NOMINMAX
#include <io.h>
#include <share.h>
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace lablog {
    using std::string;
    using u32 = std::uint32_t;
    using offset = std::int64_t;
    string header() { return string("LABL\1", 5) + string(11, 0); }
    constexpr size_t max_payload = size_t{ 64 } *1024 * 1024;
    struct error : std::runtime_error {
        using std::runtime_error::runtime_error;
    };
    struct io_error : error {
        int code;
        io_error(const string& action, int c = errno)
            : error(action + " (код " + std::to_string(c) + ")"), code(c) {
        }
    };
    struct corrupt_error : error {
        offset where;
        explicit corrupt_error(offset p)
            : error("Повреждение файла, смещение " + std::to_string(p)), where(p) {
        }
    };
    struct unknown_version : corrupt_error {
        unknown_version() : corrupt_error(4) {}
        const char* what() const noexcept override { return "Неизвестная версия файла"; }
    };
    u32 fletcher(const string& data) {
        u32 a = 0, b = 0;
        for (size_t i = 0; i < data.size(); i += 2) {
            u32 word = static_cast<unsigned char>(data[i]) * 256U;
            if (i + 1 < data.size())
                word += static_cast<unsigned char>(data[i + 1]);
            a = (a + word) % 65535U;
            b = (b + a) % 65535U;
        }
        return (b << 16U) | a;
    }
    string le(u32 n) {
        string bytes;
        for (unsigned i = 0; i < 4; ++i)
            bytes += static_cast<char>((n >> (8U * i)) & 255U);
        return bytes;
    }
    u32 unpack(const string& bytes, size_t at) {
        u32 n = 0;
        for (unsigned i = 0; i < 4; ++i)
            n |= u32(static_cast<unsigned char>(bytes[at + i])) << (8U * i);
        return n;
    }
    bool utf8(const string& s) {
        size_t i = 0;
        while (i < s.size()) {
            unsigned c = static_cast<unsigned char>(s[i++]);
            if (c < 128)
                continue;
            if (c < 194 || c > 244)
                return false;
            unsigned k = c < 224 ? 1 : c < 240 ? 2 : 3;
            unsigned cp = c & (127U >> (k + 1U));
            for (unsigned j = 0; j < k; ++j) {
                if (i == s.size())
                    return false;
                unsigned b = static_cast<unsigned char>(s[i++]);
                if ((b & 192U) != 128)
                    return false;
                cp = cp * 64 + (b & 63U);
            }
            if ((k == 2 && cp < 2048) || (k == 3 && cp < 65536) || cp > 0x10ffff ||
                (cp >= 0xd800 && cp <= 0xdfff))
                return false;
        }
        return true;
    }
    string frame(const string& key, const string* value) {
        if (!utf8(key) || key.size() > max_payload - 9 ||
            (value && value->size() > max_payload - 9 - key.size()))
            throw error("Неверная метка или превышен размер записи");
        string p = string(1, value ? 1 : 2) + le(static_cast<u32>(key.size())) + key;
        if (value)
            p += le(static_cast<u32>(value->size())) + *value;
        return le(static_cast<u32>(p.size())) + le(fletcher(p)) + p + string((8 - p.size() % 8) % 8, 0);
    }

    // Дескриптор принадлежит ровно одному объекту.
    class file {
        int fd = -1;

    public:
        enum mode { existing, create, temporary, optional };
        file(const string& path, mode how = existing) {
#ifdef _WIN32
            int flags = _O_BINARY | _O_NOINHERIT | (how == optional ? _O_RDONLY : _O_RDWR);
            if (how == create || how == temporary)
                flags |= _O_CREAT;
            if (how == temporary)
                flags |= _O_TRUNC;
            int ec = _sopen_s(&fd, path.c_str(), flags, _SH_DENYNO, _S_IREAD | _S_IWRITE);
#else
            unsigned flags = how == optional ? O_RDONLY : O_RDWR;
            if (how == create || how == temporary)
                flags |= static_cast<unsigned>(O_CREAT);
            if (how == temporary)
                flags |= static_cast<unsigned>(O_TRUNC);
            fd = ::open(path.c_str(), static_cast<int>(flags), 0600);
            int ec = errno;
#endif
            if (fd < 0 && !(how == optional && ec == ENOENT))
                throw io_error(path, ec);
        }
        file(const file&) = delete;
        file& operator=(const file&) = delete;
        ~file() {
            if (fd >= 0) {
#ifdef _WIN32
                _close(fd);
#else
                ::close(fd);
#endif
            }
        }
        bool valid() const { return fd >= 0; }
        offset seek(offset p, int way = SEEK_SET) {
#ifdef _WIN32
            auto n = _lseeki64(fd, p, way);
#else
            auto n = ::lseek(fd, p, way);
#endif
            if (n < 0)
                throw io_error("Позиция");
            return n;
        }
        offset size() { return seek(0, SEEK_END); }
        void sync() {
#ifdef _WIN32
            if (_commit(fd) != 0)
                throw io_error("commit");
#else
            while (::fsync(fd) != 0)
                if (errno != EINTR)
                    throw io_error("fsync");
#endif
        }
        void shorten(offset n) {
#ifdef _WIN32
            auto ec = _chsize_s(fd, n);
            if (ec)
                throw io_error("Обрезка", ec);
#else
            if (::ftruncate(fd, n) != 0)
                throw io_error("Обрезка");
#endif
            sync();
        }
        struct range {
            offset pos;
            size_t n;
        };
        string read_at(range r) {
            seek(r.pos);
            size_t n = r.n;
            string s(n, 0);
            for (size_t i = 0; i < n;) {
#ifdef _WIN32
                auto k = _read(fd, &s[i], static_cast<unsigned>(n - i));
#else
                auto k = ::read(fd, &s[i], n - i);
#endif
                if (k < 0 && errno == EINTR)
                    continue;
                if (k <= 0)
                    throw io_error("Чтение", k == 0 ? EIO : errno);
                i += static_cast<size_t>(k);
            }
            return s;
        }
        void write(const string& s) {
            for (size_t i = 0; i < s.size();) {
#ifdef _WIN32
                auto k = _write(fd, s.data() + i, static_cast<unsigned>(s.size() - i));
#else
                auto k = ::write(fd, s.data() + i, s.size() - i);
#endif
                if (k < 0 && errno == EINTR)
                    continue;
                if (k <= 0)
                    throw io_error("Запись", k == 0 ? EIO : errno);
                i += static_cast<size_t>(k);
            }
        }
    };
    void sync_dir(const string& dir) {
#ifndef _WIN32
        file folder(dir, file::optional);
        if (!folder.valid())
            throw io_error(dir, ENOENT);
        folder.sync();
#else
        (void)dir;
#endif
    }
    void replace_file(const string& from, const string& to) {
#ifdef _WIN32
        if (!MoveFileExA(from.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
            throw io_error("Замена файла", static_cast<int>(GetLastError()));
#else
        if (std::rename(from.c_str(), to.c_str()))
            throw io_error("Замена файла");
#endif
    }
    struct entry {
        string key, value;
        bool removed;
        offset next;
    };
    entry decode(file& f, offset pos, offset end) {
        if (end - pos < 8)
            throw corrupt_error(pos);
        auto h = f.read_at({ pos, 8 });
        size_t len = unpack(h, 0);
        offset span = 8 + static_cast<offset>(len + (8 - len % 8) % 8);
        if (span > end - pos)
            throw corrupt_error(pos);
        offset next = pos + span;
        if (next > end || len < 5 || len > max_payload)
            throw corrupt_error(pos);
        auto p = f.read_at({ pos + 8, len });
        size_t n = unpack(p, 1);
        if (fletcher(p) != unpack(h, 4) || n > len - 5)
            throw corrupt_error(pos);
        entry e{ p.substr(5, n), {}, p[0] == 2, next };
        if (!utf8(e.key))
            throw corrupt_error(pos);
        if (e.removed) {
            if (n + 5 != len)
                throw corrupt_error(pos);
        }
        else {
            if (p[0] != 1 || n + 9 > len || unpack(p, n + 5) != len - n - 9)
                throw corrupt_error(pos);
            e.value = p.substr(n + 9);
        }
        return e;
    }
    struct result {
        bool present = false;
        string value;
        explicit operator bool() const { return present; }
        const string& operator*() const {
            if (!present)
                throw error("Нет значения");
            return value;
        }
    };
    struct config {
        size_t ram_limit = size_t{ 1024 } *1024;
    };
    enum class fault { none, half, before_sync, after_sync };
    class logger {
        struct location {
            bool summary;
            offset pos;
        };
        string dir, jpath, spath;
        config cfg;
        std::map<string, location> index;
        size_t operations = 0;
        fault injection = fault::none;
        bool stopped = false;
        mutable std::deque<std::pair<string, string>> fifo;
        mutable size_t used = 0;
        void ready() const {
            if (stopped)
                throw error("Переоткройте регистратор");
        }
        void forget(const string& k) const {
            for (auto i = fifo.begin(); i != fifo.end(); ++i)
                if (i->first == k) {
                    used -= 1 + i->first.size() + i->second.size();
                    fifo.erase(i);
                    return;
                }
        }
        void remember(const string& k, const string& v) const {
            size_t cost = 1 + k.size() + v.size();
            if (cost > cfg.ram_limit)
                return;
            while (used > cfg.ram_limit - cost) {
                used -= 1 + fifo.front().first.size() + fifo.front().second.size();
                fifo.pop_front();
            }
            fifo.emplace_back(k, v);
            used += cost;
        }
        void recover(bool summary) {
            file f(summary ? spath : jpath, summary ? file::optional : file::create);
            if (!f.valid())
                return;
            auto end = f.size();
            if (end == 0 && !summary) {
                f.write(header());
                f.sync();
                sync_dir(dir);
                return;
            }
            if (end < 16)
                throw corrupt_error(0);
            auto h = f.read_at({ 0, 16 });
            if (h.substr(0, 4) != "LABL")
                throw corrupt_error(0);
            if (unpack(h, 4) != 1)
                throw unknown_version();
            if (h != header())
                throw corrupt_error(8);
            for (offset p = 16; p < end;) {
                if (!summary && end - p >= 8 && unpack(f.read_at({ p, 4 }), 0) > max_payload)
                    throw corrupt_error(p);
                entry e;
                try {
                    e = decode(f, p, end);
                }
                catch (const corrupt_error&) {
                    if (summary)
                        throw;
                    // Если за повреждением есть целая запись, это середина файла.
                    for (offset q = p + 8; q <= end - 16; q += 8) {

                        try {
                            auto candidate = f.read_at({ q + 8, 1 });
                            if (candidate[0] != 1 && candidate[0] != 2)
                                continue;
                            decode(f, q, end);

                        }
                        catch (const corrupt_error&) {
                            continue;
                        }
                        throw corrupt_error(p);
                    }
                    f.shorten(p);
                    break;
                }
                if (summary && (e.removed || (!index.empty() && e.key <= index.rbegin()->first)))
                    throw corrupt_error(p);
                if (e.removed)
                    index.erase(e.key);
                else
                    index[e.key] = { summary, p };
                if (!summary)
                    ++operations;
                p = e.next;
            }
        }
        result change(const string& k, const string* value) {
            ready();
            auto bytes = frame(k, value);
            auto previous = lookup(k, false);
            auto fail = injection;
            injection = fault::none;
            file journal(jpath);
            offset start = journal.size();
            try {
                journal.write(fail == fault::half ? bytes.substr(0, bytes.size() / 2) : bytes);
                if (fail == fault::half || fail == fault::before_sync)
                    throw io_error("Сбой до синхронизации", EIO);
                journal.sync();
            }
            catch (const io_error&) {
                try {
                    journal.shorten(start);
                }
                catch (...) {
                    stopped = true;
                    throw;
                }
                throw;
            }
            if (fail == fault::after_sync) {
                stopped = true;
                throw io_error("Сбой после подтверждения на диске", EIO);
            }
            stopped = true;
            forget(k);
            if (value) {
                index[k] = { false, start };
                remember(k, *value);
            }
            else
                index.erase(k);
            ++operations;
            stopped = false;
            if (operations >= 128)
                compact();
            return previous;
        }
        result lookup(const string& k, bool cache) const {
            ready();
            auto it = index.find(k);
            if (it == index.end())
                return {};
            for (const auto& item : fifo)
                if (item.first == k)
                    return { true, item.second };
            auto loc = it->second;
            file source(loc.summary ? spath : jpath, file::optional);
            if (!source.valid())
                throw io_error("Файл данных отсутствует", ENOENT);
            auto e = decode(source, loc.pos, source.size());
            if (e.removed || e.key != k)
                throw corrupt_error(loc.pos);
            if (cache)
                remember(k, e.value);
            return { true, std::move(e.value) };
        }

    public:
        explicit logger(string directory = ".", config settings = {})
            : dir(std::move(directory)), jpath(dir + "/journal.bin"), spath(dir + "/summary.bin"),
            cfg(settings) {
            recover(true);
            recover(false);
            if (operations >= 128)
                compact();
        }
        logger(const logger&) = delete;
        logger& operator=(const logger&) = delete;
        void fail_next(fault f) { injection = f; }
        bool cached(const string& k) const {
            for (const auto& pair : fifo)
                if (pair.first == k)
                    return true;
            return false;
        }
        size_t size() const {
            ready();
            return index.size();
        }
        offset journal_size() const {
            ready();
            return file(jpath).size();
        }
        result record(const string& k, const string& value) { return change(k, &value); }
        result erase(const string& k) { return change(k, nullptr); }
        result read(const string& k) const { return lookup(k, true); }
        void summary() {
            ready();
            auto temp = spath + ".tmp";
            auto replacement = index;
            {
                file out(temp, file::temporary);
                out.write(header());
                for (auto& pair : replacement) {
                    auto item = lookup(pair.first, false);
                    pair.second = { true, out.size() };
                    out.write(frame(pair.first, &item.value));
                }
                out.sync();
            }
            replace_file(temp, spath);
            stopped = true;
            sync_dir(dir);
            index.swap(replacement);
            file(jpath).shorten(16);
            operations = 0;
            stopped = false;
        }
        void compact() { summary(); }
        class iterator {
            const logger* owner;
            std::shared_ptr<std::vector<string>> keys;
            size_t i = 0;
            bool done() const { return !keys || i >= keys->size(); }

        public:
            using value_type = std::pair<string, result>;
            using difference_type = std::ptrdiff_t;
            using iterator_category = std::input_iterator_tag;
            using reference = value_type;
            using pointer = void;
            iterator() : owner(nullptr) {}
            iterator(const logger* log, const string& prefix)
                : owner(log), keys(std::make_shared<std::vector<string>>()) {
                owner->ready();
                for (auto it = log->index.lower_bound(prefix);
                    it != log->index.end() && it->first.compare(0, prefix.size(), prefix) == 0; ++it)
                    keys->push_back(it->first);
            }
            value_type operator*() const {
                if (done())
                    throw error("Конец диапазона");
                const auto& k = (*keys)[i];
                return { k, owner->read(k) };
            }
            iterator& operator++() {
                if (!done())
                    ++i;
                return *this;
            }
            iterator operator++(int) {
                auto old = *this;
                ++*this;
                return old;
            }
            bool operator==(const iterator& other) const {
                if (done() || other.done())
                    return done() && other.done();
                return owner == other.owner && (*keys)[i] == (*other.keys)[other.i];
            }
            bool operator!=(const iterator& other) const { return !(*this == other); }
        };
        iterator begin() const { return iterator(this, ""); }
        iterator end() const { return {}; }
        iterator prefix(const string& p) const { return iterator(this, p); }
    };
} // namespace lablog
#ifndef LABLOG_TEST
int main(int argc, char** argv) {
#ifdef _WIN32
    SetConsoleCP(CP_UTF8);
    SetConsoleOutputCP(CP_UTF8);
#endif
    using namespace lablog;
    try {
        logger db(argc > 1 ? argv[1] : ".");
        std::cout << "LabLog | Вариант 7 | Загружено меток: " << db.size()
            << "\nset метка значение   get метка   del метка\nlist   find префикс   stat   "
            "summary   compact   exit\n";
        string line;
        while (std::cout << "> " && std::getline(std::cin, line)) {
            std::istringstream in(line);
            string cmd, key, value, extra;
            if (!(in >> cmd))
                continue;
            if (cmd == "exit")
                break;
            if (cmd == "set" || cmd == "get" || cmd == "del" || cmd == "find") {
                if (!(in >> key)) {
                    std::cout << "Укажите метку или префикс\n";
                    continue;
                }
            }
            if (cmd != "set" && in >> extra) {
                std::cout << "Лишний аргумент\n";
                continue;
            }
            if (cmd == "set") {
                if (!std::getline(in >> std::ws, value) || value.empty()) {
                    std::cout << "Укажите значение\n";
                    continue;
                }
                auto old = db.record(key, value);
                std::cout << "Сохранено" << (old ? " | Было: " + *old : "") << "\n";
            }
            else if (cmd == "get" || cmd == "del") {
                auto v = cmd == "get" ? db.read(key) : db.erase(key);
                if (v)
                    std::cout << (cmd == "get" ? "Значение: " : "Удалено: ") << *v << "\n";
                else
                    std::cout << "Нет такой метки\n";
            }
            else if (cmd == "list" || cmd == "find") {
                size_t count = 0;
                for (auto it = db.prefix(key); it != db.end(); ++it) {
                    auto pair = *it;
                    if (pair.second) {
                        std::cout << pair.first << " = " << *pair.second << "\n";
                        ++count;
                    }
                }
                std::cout << "Найдено: " << count << "\n";
            }
            else if (cmd == "stat")
                std::cout << "Меток: " << db.size() << " | Журнал: " << db.journal_size()
                << " байт\n";
            else if (cmd == "summary" || cmd == "compact") {
                if (cmd == "summary")
                    db.summary();
                else
                    db.compact();
                std::cout << "Сводка сохранена, журнал: " << db.journal_size() << " байт\n";
            }
            else
                std::cout << "Неизвестная команда\n";
        }
    }
    catch (const std::exception& e) {
        std::cerr << "Ошибка: " << e.what() << "\n";
        return 1;
    }
}
#endif
