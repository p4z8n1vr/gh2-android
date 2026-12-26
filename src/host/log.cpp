#include "host/log.h"

#include "build_info.h"
#include "dev/timing.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <mutex>
#include <streambuf>
#include <string_view>

#include <unistd.h>

namespace gh2::log
{
    namespace
    {
        // Every run is appended. A launch drops the oldest whole runs past
        // kKeep, and a run stops writing past kRunCap (one that loops on a
        // warning), so the file stays under Discord's 10 MB upload.
        constexpr size_t kKeep = 5u << 20;
        constexpr size_t kRunCap = 3u << 20;
        constexpr const char *kClosed = "[log] closed";

        bool s_toFile = false;
        bool s_verbose = true;
        std::chrono::steady_clock::time_point s_start;
        std::mutex s_mutex;
        size_t s_written = 0;
        bool s_capped = false;

        // Minutes, seconds and milliseconds since the start, hours past one.
        std::string stamp()
        {
            const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() -
                                                                                  s_start)
                                .count();
            char text[24];
            const long long s = ms / 1000;
            if (s >= 3600)
                std::snprintf(text, sizeof text, "[%lld:%02lld:%02lld.%03lld] ", s / 3600, s / 60 % 60, s % 60,
                              ms % 1000);
            else
                std::snprintf(text, sizeof text, "[%02lld:%02lld.%03lld] ", s / 60, s % 60, ms % 1000);
            return text;
        }

        // The home folder, each way its separators are written; every line
        // has it as ~.
        std::string s_home[2];

        void unhome(std::string &line)
        {
            for (const std::string &home : s_home)
                for (size_t at = home.empty() ? std::string::npos : line.find(home); at != std::string::npos;
                     at = line.find(home, at + 1))
                {
                    // C:\Users\al is not C:\Users\alex's.
                    const char next = at + home.size() < line.size() ? line[at + home.size()] : '\0';
                    if (next == '\\' || next == '/' || next == '\0' || next == '\n' || next == '"' || next == '\'' ||
                        next == ' ' || next == ')' || next == ',')
                        line.replace(at, home.size(), "~");
                }
        }

        void write(const std::string &line, bool always = false)
        {
            std::lock_guard lock(s_mutex);
            if (s_capped && !always)
                return;
            // PS2Recomp's, every boot: the IOP modules GH2 loads that the
            // host stands in for. A developer's line, not one of ours to keep
            // behind verbose().
            if (!s_verbose && line.find("[IOP:load-failed]") != std::string::npos)
                return;
            std::string out = stamp() + line;
            unhome(out);
            std::fwrite(out.data(), 1, out.size(), stderr);
            s_written += out.size();
            if (s_written > kRunCap && !s_capped)
            {
                s_capped = true;
                const std::string note = stamp() + "[log] " + std::to_string(kRunCap >> 20) +
                                         " MB written; the rest of this run is left out\n";
                std::fwrite(note.data(), 1, note.size(), stderr);
            }
            std::fflush(stderr);
        }

        // Each thread's line until its newline, so lines from two threads
        // never land inside each other.
        class Lines : public std::streambuf
        {
        protected:
            int overflow(int c) override
            {
                if (c == traits_type::eof())
                    return 0;
                const char ch = static_cast<char>(c);
                xsputn(&ch, 1);
                return c;
            }

            std::streamsize xsputn(const char *s, std::streamsize n) override
            {
                thread_local std::string line;
                const char *end = s + n;
                while (s < end)
                {
                    const char *newline = std::find(s, end, '\n');
                    if (newline == end)
                    {
                        line.append(s, end);
                        break;
                    }
                    line.append(s, newline + 1);
                    write(line);
                    line.clear();
                    s = newline + 1;
                }
                return n;
            }
        };
        Lines s_lines;

        // A run's first line is its [system] line, right after the stamp.
        bool startsRun(std::string_view line)
        {
            const size_t at = line.find("] ");
            return at != std::string_view::npos && line.substr(at + 2).rfind("[system] ", 0) == 0;
        }

        // The log's oldest whole runs dropped until the rest fits kKeep.
        // Whether its last run closed, for a line saying it did not.
        bool trim(const std::filesystem::path &path)
        {
            std::string text;
            {
                std::ifstream in(path, std::ios::binary);
                text.assign(std::istreambuf_iterator<char>(in), {});
            }
            const size_t last = text.rfind("] [system] ");
            const bool closed = last == std::string::npos || text.find(kClosed, last) != std::string::npos;
            if (text.size() <= kKeep)
                return closed;
            size_t from = text.size();
            for (size_t line = 0; line < text.size();)
            {
                const size_t end = std::min(text.find('\n', line), text.size() - 1u) + 1u;
                if (text.size() - line <= kKeep && startsRun(std::string_view(text).substr(line, end - line)))
                {
                    from = line;
                    break;
                }
                line = end;
            }
            // One run bigger than all we keep: its end, from a whole line.
            if (from == text.size())
            {
                const size_t newline = text.find('\n', text.size() - kKeep);
                from = newline == std::string::npos ? text.size() - kKeep : newline + 1u;
            }
            std::ofstream(path, std::ios::binary | std::ios::trunc).write(text.data() + from, text.size() - from);
            return closed;
        }

    }

    void open(const std::string &path)
    {
        s_start = std::chrono::steady_clock::now();
        const std::filesystem::path log = path;
        std::error_code error;
        // 0.9.1 kept the run before here; it is in the log itself now.
        std::filesystem::remove(std::filesystem::path(log).replace_extension(".prev.log"), error);
        const bool any = std::filesystem::file_size(log, error) > 0u && !error;
        const bool closed = !any || trim(log);
        if (!std::freopen(path.c_str(), "a", stderr))
            return;
        dup2(fileno(stderr), fileno(stdout));
        std::setvbuf(stderr, nullptr, _IONBF, 0);
        s_toFile = true;
        s_verbose = false;
        const char *home = std::getenv("HOME");
        if (home && std::strlen(home) > 3)
        {
            s_home[0] = home;
            s_home[1] = home;
            std::replace(s_home[1].begin(), s_home[1].end(), '\\', '/');
            if (s_home[1] == s_home[0])
                s_home[1].clear();
        }
        std::cerr.rdbuf(&s_lines);
        std::cout.rdbuf(&s_lines);
        if (!closed)
            std::cerr << "[log] the run above never closed (a crash, a freeze or a kill)\n";
        // A blank line between runs.
        if (any)
            std::fputc('\n', stderr);
    }

    bool toFile() { return s_toFile; }

    void system()
    {
        std::string language;
        int count = 0;
        if (SDL_Locale **locales = SDL_GetPreferredLocales(&count))
        {
            for (int i = 0; i < count && i < 3; ++i)
                language += std::string(i ? " " : "") + locales[i]->language +
                            (locales[i]->country ? std::string("_") + locales[i]->country : "");
            SDL_free(locales);
        }
        const std::time_t now = std::time(nullptr);
        char started[32];
        std::strftime(started, sizeof started, "%Y-%m-%d %H:%M", std::localtime(&now));
        std::cerr << "[system] Guitar Hero 2 " << build::kVersion << ", "
                  << "Android API " << SDL_GetAndroidSDKVersion() << ", " << (language.empty() ? "language ?" : language) << ", "
                  << "ARM64, " << SDL_GetNumLogicalCPUCores() << " threads, "
                  << (SDL_GetSystemRAM() + 512) / 1024 << " GB, started " << started << std::endl;
    }

    uint64_t memoryBytes()
    {
        // statm's second field: resident pages. No allocation, for the
        // song's end line.
        FILE *statm = std::fopen("/proc/self/statm", "r");
        unsigned long long pages = 0, resident = 0;
        if (statm)
        {
            if (std::fscanf(statm, "%llu %llu", &pages, &resident) != 2)
                resident = 0;
            std::fclose(statm);
        }
        return resident * static_cast<uint64_t>(sysconf(_SC_PAGESIZE));
    }

    void setVerbose() { s_verbose = true; }

    bool verbose() { return s_verbose; }

    void screen(const char *name)
    {
        std::cerr << "[screen] " << name << std::endl;
    }

    void closed()
    {
        static std::atomic<bool> once{false};
        if (!s_toFile || once.exchange(true))
            return;
        std::cout.flush();
        write(std::string(kClosed) + "\n", true);
    }
}
