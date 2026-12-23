#include "active_files.hpp"
#include "process_usage.hpp"
#include "gui_cancel_event.hpp"
#include "cleanup_report.hpp"


// Print measured stage service times; concurrent codec service times can overlap.
void report_profile(const Task &task) {
    const auto &m = *task.metrics;

    report("PROFILE ", name(task.raw), " read=", double(m.read_ns) / 1e9,
           "s encode=", double(m.encode_ns) / 1e9, "s decode=", double(m.decode_ns) / 1e9,
           "s write=", double(m.write_ns) / 1e9, "s sync=", double(m.sync_ns) / 1e9,
           "s readback=", double(m.readback_ns) / 1e9, "s check=", double(m.check_ns) / 1e9,
           "s full_verify=", static_cast<double>(m.full_verify_ns.load()) / 1e9, "s");

    // Ordered labels correspond to Reader::get categories.
    static constexpr const char *READ_KINDS[] = {"metadata", "sample", "index", "blocks",
                                                 "hash_pass"};

    for (unsigned pass = 0; pass < 2; ++pass) {
        const auto &reads = pass ? m.readback_reads : m.source_reads;
        for (unsigned kind = 0; kind < reads.size(); ++kind) {
            const auto &r = reads[kind];
            if (!r.calls)
                continue;

            // Integer counts remain exact; time conversion is only for approximate display.
            report("PROFILE_IO ", name(task.raw), " source=", pass ? "readback" : "input",
                   " kind=", READ_KINDS[kind], " calls=", r.calls, " bytes=", format_size(r.bytes),
                   " seeks=", r.seek_calls, " alloc_s=", static_cast<double>(r.allocation_ns) / 1e9,
                   " seek_s=", static_cast<double>(r.seek_ns) / 1e9,
                   " io_s=", static_cast<double>(r.io_ns) / 1e9,
                   " max_io_s=", static_cast<double>(r.slowest_ns) / 1e9,
                   " max_offset_bytes=", r.slowest_offset, " max_size_bytes=", r.slowest_bytes);
        }
    }

    // Queue delay is summed across workers; consumer wait is measured on the file controller.
    report("PROFILE_WAIT ", name(task.raw),
           " queue_sum_s=", static_cast<double>(m.queue_ns.load()) / 1e9,
           " consumer_wait_s=", static_cast<double>(m.consumer_wait_ns.load()) / 1e9,
           " consumer_calls=", m.consumer_calls.load());
}


// Scan, verify, convert and conditionally clean the authorized input set.
int execute(Opt o) {
    CleanupReport cleanup_report(o);
    auto started = std::chrono::steady_clock::now();
    auto cpu_started = process_cpu_seconds();
    if (o.op == UNPACK) {
        // Stable backend labels for A/B diagnostic logs.
        static constexpr const char *READER_NAMES[] = {"stream", "native", "native-sequential"};
        report("Reader: ", READER_NAMES[o.reader_backend], " (archive + restored-file readback)");
        report("Writer: ", o.writer_backend ? "native" : "stream");
    }
    std::vector<Task> jobs;
    bool dir = fs::is_directory(o.root);

    if (dir)
        (void)state(o.root);

    check(!fs::is_symlink(fs::symlink_status(o.root)), "Root link not allowed", 3);

    std::map<Path, Path> archives, raws;
    std::set<Path> files;
    bool integrity_failure = false;
    unsigned warnings = 0, errors = 0, orphans = 0;
    auto warn = [&](string s) {
        report("WARNING: ", s);
        ++warnings;
    };
    U encoding_paths = 0;
    auto collect = [&](Path p) {
        bool supported = family(p) || lower(name(p.extension())) == ".az";
        string s = name(p);

        if (supported &&
            std::any_of(s.begin(), s.end(), [](unsigned char c) { return c >= 127 || c < 32; }))
            ++encoding_paths;

        files.insert(p);
        if (o.clean()) {
            bool archive = lower(name(p.extension())) == ".az";
            if ((o.op == CLEANAZ && archive) || (o.op == CLEANRAW && family(p)))
                cleanup_report.add(p);
            else if (!supported)
                cleanup_report.skip(p, "Unsupported file type; not a cleanup candidate");
        }

        if (lower(name(p.extension())) == ".az") {
            auto base = p;

            base.replace_extension();
            check(base.filename() != "." && base.filename() != ".." && !base.filename().empty(),
                  "Unsafe output name", 3);
            check(archives.emplace(base, p).second, "Multiple archives for one output", 3);
        } else if (family(p))
            raws[p] = p;
    };

    if (dir) {
        for (auto it = fs::recursive_directory_iterator(o.root);
             it != fs::recursive_directory_iterator(); ++it) {
            cancel();

            bool link = it->is_symlink();

#ifdef _WIN32
            link = link || (GetFileAttributesW(it->path().c_str()) & FILE_ATTRIBUTE_REPARSE_POINT);
#endif

            if (link) {
                it.disable_recursion_pending();
                warn("Skipped link " + name(it->path()));
                cleanup_report.skip(it->path(), "Symbolic link or reparse point skipped; subtree not scanned");
            } else if (it->is_regular_file())
                collect(it->path());
        }
    } else {
        check(exists_safe(o.root), "Input missing", 1);
        collect(o.root);

        if (archives.empty() && o.op != PACK && !raws.empty() && o.op != UNPACK) {
            Path az = o.root;

            az += ".az";

            if (exists_safe(az))
                archives[o.root] = az;
        }

        check(o.op == PACK ? !raws.empty() : !archives.empty(), "Input not applicable to operation",
              1);
    }

    cleanup_report.scan_complete();

    if (encoding_paths)
        warn("Non-ASCII paths in " + std::to_string(encoding_paths) +
             " supported files; use matching native filename encoding.");

    std::set<Path> bases;

    if (o.op == PACK) {
        for (auto &[p, _] : raws)
            bases.insert(p);
    } else {
        for (auto &[p, _] : archives)
            bases.insert(p);
        for (auto &[p, _] : raws)
            if (!archives.count(p)) {
                ++orphans;
                cleanup_report.skip(p, "Matching .az archive missing; unpaired file retained");
            }
    }

    std::set<std::tuple<U, U, U>> ids;
    auto register_id = [&](State s) {
        check(ids.emplace(s.volume, s.id, s.high).second, "Duplicate file identity", 3);
    };
    std::map<U, Disk> disks;
    U pairs = 0, required = 0;
    auto scan_updated = std::chrono::steady_clock::now();
    U scanned = 0;

    for (const auto &base : bases) {
        ++scanned;

        if (o.progress_seconds && elapsed_ns(scan_updated) >= U(o.progress_seconds) * 1000000000) {
            report("SCAN ", scanned, "/", bases.size(), " ", name(base));
            scan_updated = std::chrono::steady_clock::now();
        }

        cancel();

        try {
            Task j;

            j.raw = base;
            j.az = archives.count(base) ? archives.at(base) : Path(base).concat(".az");
            check(!archives.count(j.az) && lower(name(base.extension())) != ".az",
                  "Overlapping archive paths", 3);
            check(o.log != base && o.log != j.az, "Log conflicts with task", 3);

            bool raw = exists_safe(j.raw), az = exists_safe(j.az);
            if (o.clean() && (o.reverse() ? az : raw))
                cleanup_report.add(o.reverse() ? j.az : j.raw);

            if (o.clean() && !raw) {
                ++orphans;
                cleanup_report.skip(j.az, "Matching original / restored file missing; unpaired archive retained");
                continue;
            }

            if (raw) {
                j.rs = state(j.raw);
                register_id(j.rs);
            }

            if (az) {
                j.as = state(j.az);
                register_id(j.as);

                Reader r(j.az);
                auto a = inspect(r);

                j.estimate = a.size;

                if (family(base) != a.type)
                    warn("Filename extension differs from archive type: " + name(j.az));

                if (!a.footer[4])
                    warn("Verification upgraded to Full: " + name(j.az));
            }

            check(o.op == PACK ? raw : az, "Source disappeared", 3);

            if (o.op == PACK) {
                try {
                    j.plan = classify(base);
                } catch (const Failure &e) {
                    if (e.code == 6)
                        throw Failure(e.what(), 3);

                    throw;
                }
            }

            j.pair = raw && az;

            if (j.pair) {
                ++pairs;
                report("PAIR ", name(base), " <-> ", name(j.az));
            }

            if (o.op <= UNPACK && !j.pair) {
                if (o.op == PACK) {
                    U blocks = add(j.rs.size / BLOCK_SIZE, 1 + j.plan.regions.size());

                    j.estimate = add(j.rs.size,
                                     add(1024 + name(base.filename()).size() * 4, mul(68, blocks)));
                }

                auto &d = disks[state(base.parent_path()).volume];

                d.path = base.parent_path();

                U cost = add(j.estimate, 4096);

                d.worst = add(d.worst, cost);
                d.peak =
                    std::max(d.peak, add(d.net, cost) > d.credit ? d.net + cost - d.credit : 0);
                d.net += cost;

                if (o.del == 1) {
                    U credit = fs::hard_link_count(o.reverse() ? j.az : j.raw) == 1
                                   ? (o.reverse() ? j.as.size : j.rs.size)
                                   : 0;
                    d.credit = add(d.credit, credit);
                    d.positive_growth = add(d.positive_growth, cost > credit ? cost - credit : 0);
                    d.transient_credits.push_back(std::min(cost, credit));
                }

                required = add(required, j.estimate);
            }

            jobs.push_back(std::move(j));
        } catch (const Failure &e) {
            if (e.code == 2)
                throw;

            if (e.code == 6)
                integrity_failure = true;

            ++errors;
            report("ERROR ", name(base), ": ", e.what());
            if (o.clean()) {
                Path target = o.reverse()
                                  ? (archives.count(base) ? archives.at(base) : Path(base).concat(".az"))
                                  : base;
                cleanup_report.skip(target, string("Preflight failed: ") + e.what());
            }
        } catch (const std::exception &e) {
            ++errors;
            report("ERROR ", name(base), ": ", e.what());
            if (o.clean()) {
                Path target = o.reverse()
                                  ? (archives.count(base) ? archives.at(base) : Path(base).concat(".az"))
                                  : base;
                cleanup_report.skip(target, string("Preflight failed: ") + e.what());
            }
        }
    }
    if (o.file_jobs_auto && o.op <= UNPACK) {
        std::vector<U> source_sizes;
        for (const auto &task : jobs)
            if (!task.pair)
                source_sizes.push_back(o.op == PACK ? task.rs.size : task.estimate);
        // Keep explicit file-jobs untouched; choose once before space planning and conversion.
        o.file_jobs = automatic_file_jobs(o, std::move(source_sizes));
    }
    if (o.profile)
        report("PROFILE_CRC backend=", crc_backend_name());

    report("Tasks: ", jobs.size(), "  pairs: ", pairs, "  unpaired skipped: ", orphans,
           "  workers: ", o.threads, "  file jobs: ", o.file_jobs,
           o.file_jobs_auto ? " (auto)" : "", "  memory: ", format_size(o.memory));

    if (pairs && o.op <= UNPACK && !o.dry)
        confirm("Verify all existing targets?");

    Pool pool(o.threads, o.memory);
    U reclaim = 0, validated = 0;

    for (auto &j : jobs)
        if (j.pair || o.op == VERIFY) {
            try {
                auto v = verify(j.az, o.level, j.pair ? j.raw : Path{}, nullptr, &pool, o.threads,
                                o.reader_backend);

                unchanged(j.az, j.as);

                if (j.pair)
                    unchanged(j.raw, j.rs);

                report(v.level == 0 ? "SAMPLED " : v.level == 1 ? "HASHED " : "FULL ", name(j.az));
                ++validated;
                j.ready = true;
            } catch (const Failure &e) {
                if (e.code == 2)
                    throw;

                if (e.code == 6)
                    integrity_failure = true;

                ++errors;
                report("FAILED ", name(j.az), " ", e.what());
                cleanup_report.skip(o.reverse() ? j.az : j.raw, string("Verification failed: ") + e.what());
            } catch (const std::exception &e) {
                ++errors;
                report("FAILED ", name(j.az), " ", e.what());
                cleanup_report.skip(o.reverse() ? j.az : j.raw, string("Verification failed: ") + e.what());
            }
        }
    for (auto &j : jobs)
        if (o.deletes())
            reclaim = add(reclaim, o.reverse() ? j.as.size : j.rs.size);
    report("Verified: ", validated, "  errors: ", errors,
           "  output upper bound: ", format_size(required),
           "  source bytes to remove: ", format_size(reclaim));

    if (errors) {
        cleanup_report.abort("Batch aborted because preflight or verification failed; no deletion attempted");
        return integrity_failure ? 6 : 3;
    }

    bool low = false;

    for (auto &[id, d] : disks) {
        std::error_code ec;
        auto sp = fs::space(d.path, ec);
        U bound = o.del == 1 ? d.peak : d.worst;
        if (o.del == 1 && o.file_jobs > 1) {
            std::sort(d.transient_credits.begin(), d.transient_credits.end(), std::greater<U>());
            bound = d.positive_growth;
            for (size_t index = 0;
                 index < std::min<size_t>(o.file_jobs, d.transient_credits.size()); ++index)
                bound = add(bound, d.transient_credits[index]);
        }

        bound = add(bound, bound / 20);
        report("Volume ", name(d.path), " available: ", ec ? "unknown" : format_size(sp.available),
               "  planned peak + margin: ", format_size(bound));

        if (ec || sp.available < bound)
            low = true;
    }

    if (o.dry) {
        report("DRY RUN: no changes", low ? " (space warning)" : "");

        return 0;
    }

    if (low)
        confirm("WARNING: space may be insufficient. Continue?");

    try {
        if (o.deletes() && o.level == 0 && pairs)
            confirm("WARNING: sampled deletion may permanently lose undetected differences. Proceed "
                    "with deletion?");
        else if (o.clean() && pairs)
            confirm(o.reverse() ? "Delete verified compressed files?"
                                : "Delete verified original files?");
    } catch (const std::exception &error) {
        cleanup_report.abort(string("Deletion confirmation declined or interrupted: ") + error.what());
        throw;
    }

    if (!o.log.empty()) {
        check(!files.count(o.log) && exclusive(o.log), "Log file exists or cannot be created", 5);
        g_log_file.open(o.log, std::ios::app);
        check(bool(g_log_file), "Cannot open log", 5);
        report("Preflight passed. Pairs: ", pairs, " requested level: ", o.level);
    }

    if (o.op == VERIFY || jobs.empty()) {
        report("Verified: ", validated, "  errors: 0");

        return 0;
    }

    U processed = 0, deleted = 0, input = 0, output = 0;
    int status = 0;
    auto guard = [&](Task &j) {
        cancel();
        check(j.ready, "Unverified pair", 5);
        unchanged(j.raw, j.rs);
        unchanged(j.az, j.as);
        check(!(o.reverse() ? j.as : j.rs).readonly(), "Read-only source retained", 5);
    };
    auto remove_source = [&](Task &j) {
        const auto &src = o.reverse() ? j.az : j.raw;
        DeleteGuard keep(o.reverse() ? j.raw : j.az, false);
        DeleteGuard drop(src, true);

        guard(j);
        drop.remove(src);
        ++deleted;
        cleanup_report.deleted(src);
        report("DELETED ", name(src));
        if (o.clean())
            report(deleted, "/", jobs.size(), " CLEANED ", name(src));
    };
    auto issue = [&](const Task &j, const std::exception &e) {
        j.metrics->active = false;

        auto f = dynamic_cast<const Failure *>(&e);

        if (f && (f->code == 2 || f->code == 4 || f->code == 7))
            throw;

        if (dynamic_cast<const std::bad_alloc *>(&e))
            throw;

        ++errors;
        status = std::max(status, f && f->code == 6 ? 6 : 5);
        report("ERROR ", name(j.raw), ": ", e.what());
        cleanup_report.skip(o.reverse() ? j.az : j.raw,
                            string("Deletion / identity guard failed: ") + e.what());
    };

    if (o.del == 1)
        for (auto &j : jobs)
            if (j.pair) {
                try {
                    remove_source(j);
                } catch (const std::exception &e) {
                    issue(j, e);
                }
            }

    if (o.op <= UNPACK) {

        // Keep all filesystem commits and removals on the main thread.
        std::deque<Pending> pending;
        std::atomic<bool> progress_failed{false};
        std::exception_ptr progress_error;
        std::jthread progress([&](std::stop_token stop) {
            try {
                auto last = std::chrono::steady_clock::now();

                while (!stop.stop_requested()) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(100));

                    if (!o.progress_seconds ||
                        elapsed_ns(last) < U(o.progress_seconds) * 1000000000)
                        continue;

                    last = std::chrono::steady_clock::now();
                    if (o.profile) {
                        auto [active, queued] = pool.occupancy();
                        report("POOL active=", active, "/", o.threads, " queued=", queued);
                    }
                    for (const auto &task : jobs)
                        if (task.metrics->active) {
                            const auto &m = *task.metrics;
                            int phase = m.phase.load();
                            const char *label = m.verifying  ? "full-verify"
                                                : phase == 2 ? "codec"
                                                : phase == 3 ? "write"
                                                : phase == 4 ? "sync"
                                                : phase == 5 ? "readback"
                                                : phase == 6 ? "ready"
                                                             : "read/check";

                            report("PROGRESS ", name(task.raw), " stage=", label,
                                   " read=", format_size(m.read_bytes.load()),
                                   " written=", format_size(m.write_bytes.load()),
                                   " blocks=", m.blocks.load());
                        }
                }
            } catch (...) {
                progress_error = std::current_exception();
                progress_failed = true;
            }
        });
        auto publish = [&] {
            std::optional<size_t> ready;
            while (!(ready = ready_pending(pending))) {
                cancel();
                if (progress_failed.load())
                    std::rethrow_exception(progress_error);
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            auto selected = pending.begin() + static_cast<std::ptrdiff_t>(*ready);
            auto work = std::move(*selected);
            pending.erase(selected);

            Task &j = *work.job;

            try {
                auto temp = work.result.get();
                auto &src = o.reverse() ? j.az : j.raw;
                auto &dest = o.reverse() ? j.raw : j.az;
                auto &ss = o.reverse() ? j.as : j.rs;

                unchanged(src, ss);
                temp->commit(dest);

                auto &result = o.reverse() ? j.rs : j.as;

                result = state(dest);
                j.ready = true;
                j.metrics->active = false;
                input += ss.size;
                output += result.size;
                ++processed;
                report(processed, "/", jobs.size() - pairs, " OK ", name(dest), " ",
                       format_size(ss.size), " -> ", format_size(result.size), " elapsed(s)=",
                       std::chrono::duration<double>(std::chrono::steady_clock::now() - started)
                           .count());

                if (o.profile)
                    report_profile(j);

                if (o.del == 1)
                    remove_source(j);
            } catch (const std::exception &e) {
                issue(j, e);
            }
        };
        unsigned max_files = o.file_jobs;

        for (auto &j : jobs)
            if (!j.pair) {
                cancel();
                j.metrics->diagnostics = o.profile;
                j.metrics->active = true;
                pending.push_back(
                    {&j, std::async(std::launch::async, [&pool, &o, task = &j] {
                         ActiveFiles active(pool);
                         auto &j = *task;
                         MetricsScope metrics_scope(j.metrics.get());
                         auto &src = o.reverse() ? j.az : j.raw;
                         auto &dest = o.reverse() ? j.raw : j.az;
                         auto &ss = o.reverse() ? j.as : j.rs;

                         unchanged(src, ss);
                         check(!exists_safe(dest), "Target appeared", 5);

                         auto t = std::make_unique<Temp>(dest);
                         std::error_code ec;
                         auto sp = fs::space(dest.parent_path(), ec);

                         if (!ec && o.reverse())
                             check(sp.available >= j.estimate, "Insufficient space for output", 4);

                         if (o.reverse())
                             unpack(src, *t, pool, o.threads, o.reader_backend, o.writer_backend);
                         else
                             pack(src, *t, j.plan, ss, pool, o.threads);

                         j.metrics->phase = 6;

                         return t;
                     })});

                while (pending.size() >= max_files)
                    publish();
            }

        while (!pending.empty())
            publish();
    }

    if ((o.clean() || o.del == 2) && !errors) {
        for (auto &j : jobs)
            try {
                guard(j);
            } catch (const std::exception &e) {
                issue(j, e);
            }

        if (!errors)
            for (auto &j : jobs)
                try {
                    remove_source(j);
                } catch (const std::exception &e) {
                    issue(j, e);
                    break;
                }
    }

    if (o.profile)
        report("PROFILE_POOL workers=", o.threads, " peak_active=", pool.peak_jobs.load(),
               " completed=", pool.completed_jobs.load(), " queue_peak=", pool.queue_peak.load(),
               " job_service_s=", static_cast<double>(pool.busy_ns.load()) / 1e9);

    auto seconds =
        std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();

    if (o.profile && cpu_started) {
        auto cpu_finished = process_cpu_seconds();
        if (cpu_finished) {
            double cpu_seconds = std::max(0.0, *cpu_finished - *cpu_started);
            report("PROFILE_CPU cpu_s=", cpu_seconds, " wall_s=", seconds,
                   " mean_cores=", seconds > 0 ? cpu_seconds / seconds : 0.0);
        }
    }

    if (errors)
        cleanup_report.abort("Batch deletion stopped after an identity, permission or deletion failure");

    report("Processed: ", processed, "  deleted: ", deleted, "  errors: ", errors,
           "  warnings: ", warnings, "  input: ", format_size(input),
           "  output: ", format_size(output), "  seconds: ", seconds,
           "  speed: ", format_rate(o.reverse() ? output : input, seconds));

    return status;
}
#ifdef _WIN32
// Initialize Windows Unicode output and dispatch the requested command.
int wmain(int argc, wchar_t **argv) {
    SetConsoleOutputCP(CP_UTF8);
#else


// Initialize cancellation and run the requested command with stable exit codes.
int main(int argc, char **argv) {
#endif
    std::signal(SIGINT, [](int) { g_interrupted = 1; });

    try {
        std::vector<Path> args(argv + 1, argv + argc);

        if (argc == 2 && args[0] == "--version") {
            report("AstroZip 1.4.0-dev / AZ 1.2 predictive rANS");

            return 0;
        }

        if (argc == 2 && (args[0] == "--help" || args[0] == "-h")) {
            report(
                "astrozip PATH "
                "-c|-d|--compress|--decompress|--verify|--clean=original|--clean=compressed\n"
                "  [--keep | --delete[=immediate|deferred]] [--check=quick|normal|full]\n"
                "  [--threads=N] [--file-jobs=N] [--memory=SIZE] [--profile] [--progress=SECONDS]\n"
                "  [--crc=auto|portable]\n"
                "  [-d --reader=stream|native|native-sequential] [-d --writer=stream|native]\n"
                "  [--dry-run | --log=NEWFILE]\n"
                "  Defaults: deferred source deletion for -c/-d, Quick checks, native-sequential "
                "reader for -d.\n"
                "  --keep retains sources. New output still requires Full verification.");

            return 0;
        }

#ifdef _WIN32
        GuiCancelEvent gui_cancellation(args);
#endif
        auto options = parse(args);
        g_force_portable_crc.store(options.portable_crc, std::memory_order_relaxed);
        cancel();
        return execute(options);
    } catch (const Failure &e) {
        std::cerr << e.what() << "\n";

        return e.code;
    } catch (const std::exception &e) {
        std::cerr << e.what() << "\n";

        return 7;
    }
}
