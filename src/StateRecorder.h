#pragma once

#include "GameDataManager.h"
#include "paths.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

// Writes one CSV row per ~16 ms with the full state of the local player and the enemy.
// A new file is started after a 5 s gap (new match). Files are capped in size and count.
// Recordings are plain data for offline analysis; nothing here sends input.
class StateRecorder {
public:
    ~StateRecorder() { Close(); }

    // Names of extra raw-probe columns written after each actor's standard columns (see Record).
    void SetProbeColumns(std::vector<std::string> names) { probeNames_ = std::move(names); }

    // keysMask: physical keys held (bit 1 A, 2 D, 4 W, 8 S, 16 Space, 32 J, 64 K, 128 L, 256 Shift, 512-4096 arrows).
    // localSource: how the local fighter was chosen (2 calibration, 4 only one fighter visible).
    void Record(const Actor& local, const Actor& enemy, bool active, bool dryRun, bool safeMode, bool dodgeRecent,
                int keysMask, int localSource,
                const std::vector<std::string>& localProbe, const std::vector<std::string>& enemyProbe) {
        using namespace std::chrono;
        const long long nowEpochMs = duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
        if (file_.is_open() && nowEpochMs - lastWriteMs_ > kGapMs) Close();
        if (file_.is_open() && nowEpochMs - lastWriteMs_ < kMinIntervalMs) return;
        if (!file_.is_open() && !Open(nowEpochMs)) return;
        if (bytes_ >= kMaxFileBytes) return;

        std::ostringstream row;
        row << std::fixed << std::setprecision(3) << nowEpochMs;
        WriteActor(row, local);
        WriteProbe(row, localProbe);
        WriteActor(row, enemy);
        WriteProbe(row, enemyProbe);
        row << ',' << (active ? 1 : 0) << ',' << (dryRun ? 1 : 0) << ',' << (safeMode ? 1 : 0) << ',' << (dodgeRecent ? 1 : 0) << ',' << keysMask << ',' << localSource << '\n';
        const std::string text = row.str();
        file_ << text;
        bytes_ += text.size();
        lastWriteMs_ = nowEpochMs;
        if (++rowsSinceFlush_ >= 32) {
            file_.flush();
            rowsSinceFlush_ = 0;
        }
    }

    void Close() {
        if (file_.is_open()) {
            file_.flush();
            file_.close();
        }
        bytes_ = 0;
        rowsSinceFlush_ = 0;
    }

private:
    static constexpr long long kGapMs = 5000;
    static constexpr long long kMinIntervalMs = 16;
    static constexpr std::uintmax_t kMaxFileBytes = 100ull * 1024 * 1024;
    static constexpr std::size_t kMaxFiles = 20;

    static void WriteActor(std::ostringstream& row, const Actor& a) {
        row << ',' << a.dp << ',' << a.pos_x << ',' << a.pos_y << ',' << a.facing << ',' << a.airborne
            << ',' << a.can_dodge << ',' << a.is_stunned << ',' << (a.is_attacking ? 1 : 0) << ',' << a.attack_id
            << ',' << a.damage << ',' << a.stocks << ',' << (a.is_dead ? 1 : 0) << ',' << (a.is_edging ? 1 : 0)
            << ',' << a.remaining_options << ',' << a.knocked_back << ',' << a.legend_id << ',' << a.weapon_type_id;
    }

    void WriteProbe(std::ostringstream& row, const std::vector<std::string>& values) const {
        for (std::size_t i = 0; i < probeNames_.size(); ++i) row << ',' << (i < values.size() ? values[i] : std::string());
    }

    static const char* ActorColumns() {
        return "dp,x,y,facing,airborne,can_dodge,stunned,attacking,attack_id,damage,stocks,dead,edging,"
               "remaining_options,knocked_back,legend_id,weapon_type_id";
    }

    bool Open(long long nowEpochMs) {
        namespace fs = std::filesystem;
        std::error_code ec;
        const fs::path dir = ExecutableDirectory() / "data" / "recordings";
        fs::create_directories(dir, ec);
        if (ec) return false;
        Prune(dir);

        const std::time_t t = static_cast<std::time_t>(nowEpochMs / 1000);
        std::tm tmv{};
        localtime_s(&tmv, &t);
        char stamp[32] = {};
        std::strftime(stamp, sizeof(stamp), "%Y%m%d_%H%M%S", &tmv);
        file_.open(dir / (std::string("match_") + stamp + ".csv"), std::ios::out | std::ios::trunc);
        if (!file_.is_open()) return false;

        std::string header = "epoch_ms";
        for (const char* side : {"local_", "enemy_"}) {
            std::string columns = ActorColumns();
            std::string prefixed = side;
            for (char c : columns) {
                prefixed += c;
                if (c == ',') prefixed += side;
            }
            for (const std::string& name : probeNames_) prefixed += std::string(",") + side + name;
            header += "," + prefixed;
        }
        header += ",bot_active,dry_run,safe_mode,dodge_recent,keys,local_source\n";
        file_ << header;
        bytes_ = header.size();
        lastWriteMs_ = nowEpochMs;
        return true;
    }

    static void Prune(const std::filesystem::path& dir) {
        namespace fs = std::filesystem;
        std::vector<fs::path> files;
        std::error_code ec;
        for (const auto& entry : fs::directory_iterator(dir, ec)) {
            if (entry.is_regular_file(ec) && entry.path().extension() == ".csv") files.push_back(entry.path());
        }
        if (files.size() < kMaxFiles) return;
        std::sort(files.begin(), files.end());
        for (std::size_t i = 0; i + kMaxFiles - 1 < files.size(); ++i) fs::remove(files[i], ec);
    }

    std::vector<std::string> probeNames_;
    std::ofstream file_;
    std::uintmax_t bytes_ = 0;
    long long lastWriteMs_ = 0;
    int rowsSinceFlush_ = 0;
};
