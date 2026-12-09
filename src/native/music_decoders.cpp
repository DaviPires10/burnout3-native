// music_decoders.cpp -- the decoders of the custom soundtrack (custom_music.h): dr_mp3, dr_flac, dr_wav and stb_vorbis
// (src/native/third_party, public domain / MIT-0 / MIT; README.md there), behind one Decoder interface.
#include "custom_music.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <filesystem>
#include <map>
#include <memory>
#include <mutex>
#include <thread>

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wunused-variable"
#pragma GCC diagnostic ignored "-Wunused-value"
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wimplicit-fallthrough"
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#pragma GCC diagnostic ignored "-Wshadow"
#endif
#if defined(_MSC_VER)
#pragma warning(push, 0)
#endif
#define DR_MP3_IMPLEMENTATION
#define DR_MP3_NO_STDIO_W_WARNING
#include "third_party/dr_mp3.h"
#define DR_FLAC_IMPLEMENTATION
#define DR_FLAC_NO_OGG   // Ogg is stb_vorbis's
#include "third_party/dr_flac.h"
#define DR_WAV_IMPLEMENTATION
#include "third_party/dr_wav.h"
#define STB_VORBIS_NO_PUSHDATA_API
#include "third_party/stb_vorbis.c"
// stb_vorbis leaves short macro names defined (L, C, R ...): none is used below
#undef L
#undef C
#undef R
#if defined(_MSC_VER)
#pragma warning(pop)
#endif
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif

namespace b3music {
namespace {

#ifdef _WIN32
std::filesystem::path upath(const std::string& s) { return std::filesystem::path(std::u8string(s.begin(), s.end())); }
#endif

std::string lower_ext(const std::string& path) {
    const std::size_t dot = path.find_last_of('.');
    const std::size_t sep = path.find_last_of("/\\");
    if (dot == std::string::npos || (sep != std::string::npos && dot < sep)) return {};
    std::string e = path.substr(dot);
    for (char& c : e) c = char(std::tolower(static_cast<unsigned char>(c)));
    return e;
}

// gh34 (issue #34: a stall after each crash, longer the further into the song): with no seek table, dr_mp3 seeks by
// decoding every frame from the start up to the target (drmp3_seek_to_pcm_frame__brute_force), and the game restarts its
// music at the resume point after every crash camera (Release, then a prepare at the position: Player::start). The
// game thread waited ~20 ms a minute into the song. The seek index: dr_mp3's seek points (drmp3_calculate_seek_points:
// frame headers only, no decoding), made for a song on a worker when it starts (Player::start: mp3_index_request) and
// kept per file; a seek with them decodes from the point before the target (at most kIndexBytes of the file), the same
// cost anywhere in the song. A seek before the index is ready decodes from the start as before (counted).
constexpr std::uint64_t kIndexBytes = 16u << 10;   // a seek point every 16 KB of file (about 1 s at 128 kbit/s)
constexpr std::size_t kIndexFiles = 64;            // files kept (a few KB each)
// ghmusic2: no index for a file larger than this (its seeks as 1.4.0's: decoded from the start), so a quit never waits
// on a long build (the worker is joined at exit); tests lower it
std::atomic<std::uint64_t> g_index_max_bytes{64u << 20};

// ghmusic2: a file's size and modification time; an index is for the file as it was (a song replaced under the same
// name is indexed again, and a decoder of another version of it never binds it)
struct FileStamp {
    std::uint64_t bytes = 0;
    std::int64_t mtime = 0;
    bool ok = false;
};
FileStamp file_stamp(const std::string& path) {
    FileStamp st;
    std::error_code e1, e2;
#ifdef _WIN32
    const std::filesystem::path p(std::u8string(path.begin(), path.end()));
#else
    const std::filesystem::path p(path);
#endif
    st.bytes = std::filesystem::file_size(p, e1);
    const auto t = std::filesystem::last_write_time(p, e2);
    st.ok = !e1 && !e2;
    if (st.ok) st.mtime = std::int64_t(t.time_since_epoch().count());
    return st;
}

struct Mp3Index {
    std::vector<drmp3_seek_point> points;
    std::uint64_t file_bytes = 0;
    std::int64_t mtime = 0;
};

class Mp3IndexService {
public:
    static Mp3IndexService& instance() { static Mp3IndexService s; return s; }
    ~Mp3IndexService() {
        {
            std::lock_guard<std::mutex> l(m_);
            stop_ = true;
        }
        cv_.notify_all();
        if (worker_.joinable()) worker_.join();
    }
    void request(const std::string& path) {
        const FileStamp st = file_stamp(path);   // (outside the lock: a file system call)
        if (!st.ok || st.bytes == 0 || st.bytes > g_index_max_bytes.load()) return;   // no index: 1.4.0's seeks
        std::lock_guard<std::mutex> l(m_);
        if (stop_ || std::find(todo_.begin(), todo_.end(), path) != todo_.end() || busy_ == path) return;
        if (const auto f = done_.find(path); f != done_.end()) {
            if (f->second->file_bytes == st.bytes && f->second->mtime == st.mtime) return;   // the file as indexed
            done_.erase(f);   // changed since: made again
            order_.erase(std::find(order_.begin(), order_.end(), path));
        }
        todo_.push_back(path);
        if (!worker_.joinable()) worker_ = std::thread([this] { run(); });
        cv_.notify_all();
    }
    std::shared_ptr<const Mp3Index> get(const std::string& path) {
        std::lock_guard<std::mutex> l(m_);
        const auto f = done_.find(path);
        return f == done_.end() ? nullptr : f->second;
    }
    bool wait(const std::string& path, int ms) {
        std::unique_lock<std::mutex> l(m_);
        return cv_.wait_for(l, std::chrono::milliseconds(ms), [&] { return done_.count(path) != 0; });
    }
    std::atomic<std::uint64_t> seeks_indexed{0}, seeks_scanned{0};

private:
    void run() {
        std::unique_lock<std::mutex> l(m_);
        for (;;) {
            cv_.wait(l, [&] { return stop_ || !todo_.empty(); });
            if (stop_) return;
            busy_ = todo_.front();
            todo_.pop_front();
            const std::string path = busy_;
            l.unlock();
            auto ix = build(path);
            l.lock();
            busy_.clear();
            if (!ix) ix = std::make_shared<Mp3Index>();   // unreadable: an empty index (seeks decode from the start)
            if (done_.size() >= kIndexFiles && !order_.empty()) {
                done_.erase(order_.front());
                order_.pop_front();
            }
            done_[path] = std::move(ix);
            order_.push_back(path);
            cv_.notify_all();
        }
    }
    static std::shared_ptr<Mp3Index> build(const std::string& path) {
        const FileStamp st = file_stamp(path);
        const std::uint64_t bytes = st.bytes;
        if (!st.ok || bytes == 0 || bytes > g_index_max_bytes.load()) return nullptr;
        drmp3 d{};
#ifdef _WIN32
        if (!drmp3_init_file_w(&d, std::filesystem::path(std::u8string(path.begin(), path.end())).c_str(), nullptr)) return nullptr;
#else
        if (!drmp3_init_file(&d, path.c_str(), nullptr)) return nullptr;
#endif
        auto ix = std::make_shared<Mp3Index>();
        ix->file_bytes = bytes;
        ix->mtime = st.mtime;
        drmp3_uint32 n = drmp3_uint32(std::min<std::uint64_t>(bytes / kIndexBytes + 1, 0xFFFFu));
        ix->points.resize(n);
        if (!drmp3_calculate_seek_points(&d, &n, ix->points.data())) n = 0;
        ix->points.resize(n);
        drmp3_uninit(&d);
        return ix;
    }
    std::mutex m_;
    std::condition_variable cv_;
    std::deque<std::string> todo_;
    std::string busy_;
    std::map<std::string, std::shared_ptr<const Mp3Index>> done_;
    std::deque<std::string> order_;
    std::thread worker_;
    bool stop_ = false;
};

class Mp3 final : public Decoder {
public:
    bool init(const std::string& path) {
#ifdef _WIN32
        if (!drmp3_init_file_w(&d_, upath(path).c_str(), nullptr)) return false;
#else
        if (!drmp3_init_file(&d_, path.c_str(), nullptr)) return false;
#endif
        ok_ = true;
        path_ = path;
        file_bytes_ = file_stamp(path).bytes;   // ghmusic2: the file this decoder reads (an index of another size is not bound)
        rate_ = d_.sampleRate;
        channels_ = d_.channels;
        return rate_ > 0 && channels_ > 0;
    }
    ~Mp3() override { if (ok_) drmp3_uninit(&d_); }
    bool seek(std::uint64_t f) override {
        if (f != 0 && !index_) {   // gh34: the song's seek index when it is ready (bound once: dr_mp3 keeps the pointer)
            auto ix = Mp3IndexService::instance().get(path_);
            if (ix && !ix->points.empty() && ix->file_bytes == file_bytes_) {   // (ghmusic2: of this file's size only)
                index_ = std::move(ix);
                drmp3_bind_seek_table(&d_, drmp3_uint32(index_->points.size()), const_cast<drmp3_seek_point*>(index_->points.data()));
            }
        }
        if (f != 0) ++(index_ ? Mp3IndexService::instance().seeks_indexed : Mp3IndexService::instance().seeks_scanned);
        return drmp3_seek_to_pcm_frame(&d_, f) != 0;
    }

protected:
    std::size_t read_native(float* out, std::size_t n) override { return std::size_t(drmp3_read_pcm_frames_f32(&d_, n, out)); }

private:
    drmp3 d_{};
    bool ok_ = false;
    std::string path_;
    std::uint64_t file_bytes_ = 0;
    std::shared_ptr<const Mp3Index> index_;   // (bound to d_: kept as long as the decoder)
};

class Flac final : public Decoder {
public:
    bool init(const std::string& path) {
#ifdef _WIN32
        d_ = drflac_open_file_w(upath(path).c_str(), nullptr);
#else
        d_ = drflac_open_file(path.c_str(), nullptr);
#endif
        if (!d_) return false;
        rate_ = d_->sampleRate;
        channels_ = d_->channels;
        return rate_ > 0 && channels_ > 0;
    }
    ~Flac() override { if (d_) drflac_close(d_); }
    bool seek(std::uint64_t f) override { return drflac_seek_to_pcm_frame(d_, f) != 0; }

protected:
    std::size_t read_native(float* out, std::size_t n) override { return std::size_t(drflac_read_pcm_frames_f32(d_, n, out)); }

private:
    drflac* d_ = nullptr;
};

class Wav final : public Decoder {
public:
    bool init(const std::string& path) {
#ifdef _WIN32
        if (!drwav_init_file_w(&d_, upath(path).c_str(), nullptr)) return false;
#else
        if (!drwav_init_file(&d_, path.c_str(), nullptr)) return false;
#endif
        ok_ = true;
        rate_ = d_.sampleRate;
        channels_ = d_.channels;
        return rate_ > 0 && channels_ > 0;
    }
    ~Wav() override { if (ok_) drwav_uninit(&d_); }
    bool seek(std::uint64_t f) override { return drwav_seek_to_pcm_frame(&d_, f) != 0; }

protected:
    std::size_t read_native(float* out, std::size_t n) override { return std::size_t(drwav_read_pcm_frames_f32(&d_, n, out)); }

private:
    drwav d_{};
    bool ok_ = false;
};

class Vorbis final : public Decoder {
public:
    bool init(const std::string& path) {
        std::FILE* f = open_file(path);
        if (!f) return false;
        int err = 0;
        v_ = stb_vorbis_open_file(f, 1, &err, nullptr);   // closes f when done (or on failure [C stb_vorbis.c 5073])
        if (!v_) return false;
        const stb_vorbis_info i = stb_vorbis_get_info(v_);
        rate_ = i.sample_rate;
        channels_ = unsigned(i.channels);
        return rate_ > 0 && channels_ > 0;
    }
    ~Vorbis() override { if (v_) stb_vorbis_close(v_); }
    bool seek(std::uint64_t f) override { return stb_vorbis_seek(v_, unsigned(f)) != 0; }

protected:
    std::size_t read_native(float* out, std::size_t n) override {
        std::size_t got = 0;
        while (got < n) {   // stb returns at most one packet's frames per call
            const int r = stb_vorbis_get_samples_float_interleaved(v_, int(channels_), out + got * channels_, int((n - got) * channels_));
            if (r <= 0) break;
            got += std::size_t(r);
        }
        return got;
    }

private:
    stb_vorbis* v_ = nullptr;
};

template <class D>
std::unique_ptr<Decoder> try_open(const std::string& path) {
    auto d = std::make_unique<D>();
    if (!d->init(path)) return nullptr;
    return d;
}

}  // namespace

std::FILE* open_file(const std::string& utf8_path) {
#ifdef _WIN32
    return _wfopen(upath(utf8_path).c_str(), L"rb");
#else
    return std::fopen(utf8_path.c_str(), "rb");
#endif
}

void mp3_index_request(const std::string& path) {
    static const bool off = [] { const char* e = std::getenv("B3NATIVE_MP3_INDEX"); return e && e[0] == '0' && !e[1]; }();
    if (!off && lower_ext(path) == ".mp3") Mp3IndexService::instance().request(path);   // (=0: no index, 1.4.0's seeks)
}
bool mp3_index_wait(const std::string& path, int ms) { return Mp3IndexService::instance().wait(path, ms); }
void mp3_index_set_max_bytes(std::uint64_t bytes) { g_index_max_bytes.store(bytes); }
std::size_t mp3_index_points(const std::string& path) {
    const auto ix = Mp3IndexService::instance().get(path);
    return ix ? ix->points.size() : 0;
}
Mp3SeekCounts mp3_seek_counts() {
    Mp3IndexService& s = Mp3IndexService::instance();
    return {s.seeks_indexed.load(), s.seeks_scanned.load()};
}

bool read_ogg_comments(const std::string& path, Tags& t) {
    std::FILE* f = open_file(path);
    if (!f) return false;
    int err = 0;
    stb_vorbis* v = stb_vorbis_open_file(f, 1, &err, nullptr);
    if (!v) return false;
    const stb_vorbis_comment c = stb_vorbis_get_comment(v);
    for (int k = 0; k < c.comment_list_length; ++k)
        if (c.comment_list[k]) apply_comment(c.comment_list[k], t);
    stb_vorbis_close(v);
    return true;
}

std::unique_ptr<Decoder> Decoder::open(const std::string& path, std::string* why) {
    const std::string e = lower_ext(path);
    std::unique_ptr<Decoder> d;
    if (e == ".mp3") d = try_open<Mp3>(path);
    else if (e == ".flac") d = try_open<Flac>(path);
    else if (e == ".ogg" || e == ".oga") d = try_open<Vorbis>(path);
    else if (e == ".wav") d = try_open<Wav>(path);
    if (!d) {   // a wrong extension: by content
        if (e != ".flac") d = try_open<Flac>(path);
        if (!d && e != ".ogg" && e != ".oga") d = try_open<Vorbis>(path);
        if (!d && e != ".wav") d = try_open<Wav>(path);
        if (!d && e != ".mp3") d = try_open<Mp3>(path);
    }
    if (!d && why) *why = "cannot decode " + path;
    return d;
}

std::size_t Decoder::read(float* lr, std::size_t frames) {
    if (channels_ == 2) return read_native(lr, frames);
    scratch_.resize(frames * channels_);
    const std::size_t got = read_native(scratch_.data(), frames);
    for (std::size_t k = 0; k < got; ++k) {
        const float* s = scratch_.data() + k * channels_;
        lr[2 * k] = s[0];
        lr[2 * k + 1] = channels_ == 1 ? s[0] : s[1];
    }
    return got;
}

}  // namespace b3music
