#pragma once
#include "opt.hpp"

// Optional user-selected output log; serialized by g_print_mutex.
std::ofstream g_log_file;


// Protect complete console and file log messages from concurrent writers.
std::mutex g_print_mutex;


// Serialize one complete progress message to the console and optional log.
template <class... Args> void report(Args &&...args) {
    std::ostringstream s;

    (s << ... << args);

    std::lock_guard guard(g_print_mutex);

    std::cout << s.str() << std::endl;

    if (g_log_file.is_open()) {
        auto now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());

        g_log_file << now << " " << s.str() << std::endl;
        check(bool(g_log_file), "Log write failure", 7);
    }
}


// Require an explicit affirmative answer before the requested action.
void confirm(string msg) {
    std::cout << msg << " [y/N] " << std::flush;

    string answer;

    check(bool(std::getline(std::cin, answer)) && lower(trim(answer)) == "y", "Cancelled", 2);
}


// Derive worker and file-concurrency limits from available CPU and memory.
void resources(Opt &o) {
    U total = 0, avail = 0;
    unsigned cpus = std::max(1u, std::thread::hardware_concurrency());

#ifdef _WIN32
    MEMORYSTATUSEX m{};
    m.dwLength = sizeof(m);
    GlobalMemoryStatusEx(&m);
    total = m.ullTotalPhys;
    avail = m.ullAvailPhys;
    DWORD_PTR mask, system_mask;
    if (GetProcessAffinityMask(GetCurrentProcess(), &mask, &system_mask) && mask)
        cpus = std::popcount(mask);
#elif defined(__linux__)
    cpu_set_t set;
    if (!sched_getaffinity(0, sizeof(set), &set))
        cpus = CPU_COUNT(&set);
    std::ifstream mem("/proc/meminfo");
    string line;
    while (std::getline(mem, line)) {
        std::istringstream f(line);
        string k;
        U n;

        if (f >> k >> n) {
            if (k == "MemTotal:")
                total = n * 1024;

            if (k == "MemAvailable:")
                avail = n * 1024;
        }
    }
    U cap;
    if (std::ifstream("/sys/fs/cgroup/memory.max") >> cap) {
        total = std::min(total, cap);

        U used;

        if (std::ifstream("/sys/fs/cgroup/memory.current") >> used)
            avail = std::min(avail, cap > used ? cap - used : 0);
    }
    U quota, period;
    if (std::ifstream("/sys/fs/cgroup/cpu.max") >> quota >> period && period)
        cpus = unsigned(std::min<U>(cpus, (quota + period - 1) / period));
#else
    size_t len = sizeof(total);
    sysctlbyname("hw.memsize", &total, &len, nullptr, 0);
    avail = total / 2;
#endif

    if (!o.memory)
        o.memory = total ? std::min({total / 8, avail / 4, 8192 * MEBIBYTE}) : 256 * MEBIBYTE;

    check(o.memory >= 64 * MEBIBYTE, "Working memory must be at least 64 MiB", 7);
    o.threads = unsigned(std::min<U>(o.threads ? o.threads : cpus, o.memory / (64 * MEBIBYTE)));
    check(o.threads, "Insufficient resources", 7);

    if (!o.file_jobs)
        o.file_jobs = std::min(2u, o.threads);

    check(o.file_jobs <= o.memory / (64 * MEBIBYTE), "File jobs exceed working memory budget", 1);
}


// Select initial file concurrency from byte-weighted file size, worker count and memory budget.
unsigned automatic_file_jobs(const Opt &options, std::vector<U> sizes) {
    if (sizes.empty())
        return options.file_jobs;
    std::sort(sizes.begin(), sizes.end());
    U total = 0;
    for (U size : sizes)
        total = add(total, size);
    U accumulated = 0, typical = sizes.back();
    U middle = total / 2 + total % 2;
    for (U size : sizes) {
        accumulated = add(accumulated, size);
        if (accumulated >= middle) {
            typical = size;
            break;
        }
    }

    // At most sixteen controllers; large files retain at least two overlapping pipelines.
    constexpr U MAX_AUTO_FILES = 16;
    U blocks = std::max<U>(1, typical / BLOCK_SIZE + (typical % BLOCK_SIZE != 0));
    blocks = std::min<U>(16, blocks);
    U desired = std::max<U>(2, options.threads / blocks + (options.threads % blocks != 0));
    U chosen = std::min({desired, U(options.threads), MAX_AUTO_FILES, U(sizes.size()),
                         options.memory / (64 * MEBIBYTE)});
    return static_cast<unsigned>(std::max<U>(1, chosen));
}


// Parse CLI operations and validate combinations before touching output files.
Opt parse(const std::vector<Path> &argv) {
    Opt o;
    std::set<string> keys;

    for (auto &p : argv) {
        auto s = name(p);

        if (!s.starts_with("-")) {
            check(o.root.empty(), "Multiple input paths", 1);
            o.root = fs::absolute(p);
            continue;
        }

        auto key = s.substr(0, s.find('='));

        check(keys.insert(key).second, "Duplicate option", 1);

        Op op = NONE;

        if (s == "-c" || s == "--compress")
            op = PACK;
        else if (s == "-d" || s == "--decompress")
            op = UNPACK;
        else if (s == "--verify")
            op = VERIFY;
        else if (s == "--clean=original")
            op = CLEANRAW;
        else if (s == "--clean=compressed")
            op = CLEANAZ;
        else if (s == "--delete" || s == "--delete=deferred")
            o.del = 2;
        else if (s == "--delete=immediate")
            o.del = 1;
        else if (s == "--keep")
            o.del = 0;
        else if (s == "--check=quick")
            o.level = 0;
        else if (s == "--check=normal")
            o.level = 1;
        else if (s == "--check=full")
            o.level = 2;
        else if (s == "--dry-run")
            o.dry = true;
        else if (s.starts_with("--threads=")) {
            U n = number(s.substr(10), 1);

            check(n && n <= 1024, "Invalid thread limit", 1);
            o.threads = unsigned(n);
        } else if (s.starts_with("--file-jobs=")) {
            U n = number(s.substr(12), 1);

            check(n && n <= 64, "File jobs must be between 1 and 64", 1);
            o.file_jobs = unsigned(n);
            o.file_jobs_auto = false;
        } else if (s.starts_with("--progress=")) {
            U n = number(s.substr(11), 1);

            check(n <= 3600, "Progress interval must be 0 to 3600 seconds", 1);
            o.progress_seconds = unsigned(n);
        } else if (s.starts_with("--reader=")) {
            auto backend = s.substr(9);
            check(backend == "stream" || backend == "native" || backend == "native-sequential",
                  "Reader must be stream, native or native-sequential", 1);
            o.reader_backend = backend == "stream" ? 0 : backend == "native" ? 1 : 2;
        } else if (s.starts_with("--writer=")) {
            auto backend = s.substr(9);
            check(backend == "stream" || backend == "native", "Writer must be stream or native", 1);
            o.writer_backend = backend == "native" ? 1 : 0;
        } else if (s.starts_with("--crc=")) {
            auto backend = s.substr(6);
            check(backend == "auto" || backend == "portable",
                  "CRC backend must be auto or portable", 1);
            o.portable_crc = backend == "portable";
        } else if (s == "--profile") {
            o.profile = true;
        } else if (s.starts_with("--memory=")) {
            auto t = lower(s.substr(9));

            if (t.ends_with("ib"))
                t.resize(t.size() - 2);

            check(t.size() >= 2 && (t.back() == 'm' || t.back() == 'g'), "Memory requires M or G",
                  1);

            U n = number(t.substr(0, t.size() - 1), 1);

            check(n && n <= 1048576, "Invalid memory", 1);
            o.memory = n * MEBIBYTE * (t.back() == 'm' ? 1 : 1024);
        } else if (s.starts_with("--log=") && s.size() > 6)
            o.log = fs::absolute(Path(p.native().substr(6)));
        else
            throw Failure("Unknown option " + s, 1);

        if (op != NONE) {
            check(o.op == NONE, "Choose one operation", 1);
            o.op = op;
        }
    }
    check(!o.root.empty() && o.op != NONE && (!o.del || o.op <= UNPACK) &&
              !(o.dry && !o.log.empty()),
          "Invalid argument combination", 1);

    check(!keys.count("--reader") || o.op == UNPACK,
          "--reader is currently supported only for decompression", 1);

    check(!keys.count("--writer") || o.op == UNPACK,
          "--writer is currently supported only for decompression", 1);

    check(!(keys.count("--keep") && keys.count("--delete")),
          "--keep and --delete cannot be combined", 1);
    check(!keys.count("--keep") || o.op <= UNPACK,
          "--keep is supported only for compression and decompression", 1);

    if (o.op <= UNPACK && !keys.count("--delete") && !keys.count("--keep"))
        o.del = 2;
    if (o.level < 0)
        o.level = 0;
    if (o.op == UNPACK && !keys.count("--reader"))
        o.reader_backend = 2;

    resources(o);

    return o;
}
