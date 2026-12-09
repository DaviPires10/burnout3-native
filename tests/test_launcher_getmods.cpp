// getmods: the launcher's GET MODS page without SDL or a network (src/b3launcher/getmods.h): the mod list's parser,
// the hosts a download may come from (each redirect too), the SHA-256 check before anything is written, the archive's
// mod.ini against the list, the safe unpack (zip-slip, links), installed / update by version, and the repository's own
// mods/catalogue.ini. Archives are written by the test; the "server" is a map of canned answers.
#include "test.h"
#include "../src/b3launcher/getmods.h"
#include "../src/b3launcher/getmods_testlist.h"
#include "../src/b3launcher/update_key.h"

#include "b3report/zip.h"

#include <ctime>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>

using namespace b3launcher;
namespace fs = std::filesystem;
namespace gm = b3launcher::getmods;

namespace {

const fs::path kRoot = fs::path("build") / "test_launcher_getmods.scratch";

std::string read_file(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    std::ostringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

// A zip made with the bug report's writer (an ordinary archive)
std::string make_zip(const fs::path& p, const std::vector<std::pair<std::string, std::string>>& files) {
    fs::create_directories(p.parent_path());
    b3port::ZipWriter w;
    w.open(p);
    for (const auto& [n, d] : files) w.add(n, d, std::time_t(1700000000));
    w.close();
    return read_file(p);
}

void put16(std::string& b, unsigned v) { b += char(v & 0xFF); b += char((v >> 8) & 0xFF); }
void put32(std::string& b, std::uint32_t v) { put16(b, v & 0xFFFF); put16(b, v >> 16); }
struct RawEntry {
    std::string name, data;
    std::uint16_t made_by = 20;
    std::uint32_t external = 0;
};
// A zip written byte by byte (stored entries), so an entry can say anything a hostile archive could
std::string raw_zip(const std::vector<RawEntry>& es) {
    std::string out, cd;
    for (const RawEntry& e : es) {
        const std::uint32_t crc = b3port::crc32_of(e.data.data(), e.data.size()), sz = std::uint32_t(e.data.size()), off = std::uint32_t(out.size());
        put32(out, 0x04034b50u); put16(out, 20); put16(out, 0); put16(out, 0); put16(out, 0); put16(out, 0x21);
        put32(out, crc); put32(out, sz); put32(out, sz); put16(out, unsigned(e.name.size())); put16(out, 0);
        out += e.name + e.data;
        put32(cd, 0x02014b50u); put16(cd, e.made_by); put16(cd, 20); put16(cd, 0); put16(cd, 0); put16(cd, 0); put16(cd, 0x21);
        put32(cd, crc); put32(cd, sz); put32(cd, sz); put16(cd, unsigned(e.name.size())); put16(cd, 0); put16(cd, 0);
        put16(cd, 0); put16(cd, 0); put32(cd, e.external); put32(cd, off);
        cd += e.name;
    }
    const std::uint32_t cd_off = std::uint32_t(out.size());
    out += cd;
    put32(out, 0x06054b50u); put16(out, 0); put16(out, 0); put16(out, unsigned(es.size())); put16(out, unsigned(es.size()));
    put32(out, std::uint32_t(cd.size())); put32(out, cd_off); put16(out, 0);
    return out;
}

const char* kAsset = "https://github.com/someone/b3-test-mod/releases/download/v1.0/test-mod-1.0.zip";
const char* kCdn = "https://release-assets.githubusercontent.com/github-production-release-asset/1/abc?sig=1";

// GitHub as the launcher meets it: the release's address answers with a redirect to its file server
struct Server {
    std::map<std::string, update::Response> answers;
    std::vector<std::string> asked;
    void file(const std::string& url, const std::string& body) {
        update::Response r;
        r.ok = true;
        r.status = 200;
        r.body = body;
        answers[url] = r;
    }
    void redirect(const std::string& from, const std::string& to, int status = 302) {
        update::Response r;
        r.ok = true;
        r.status = status;
        r.location = to;
        answers[from] = r;
    }
    gm::Fetch fetch() {
        return [this](const std::string& url, std::size_t max) {
            asked.push_back(url);
            const auto it = answers.find(url);
            update::Response r;
            if (it == answers.end()) {
                r.ok = true;
                r.status = 404;
                return r;
            }
            r = it->second;
            if (r.body.size() > max) {
                r = update::Response{};
                r.error = "the answer is too large";
            }
            return r;
        };
    }
};

gm::Entry entry(const std::string& id, const std::string& version, const std::string& bytes, gm::Kind kind = gm::Kind::kData, bool gameplay = false) {
    gm::Entry e;
    e.id = id;
    e.name = id;
    e.version = version;
    e.kind = kind;
    e.gameplay = gameplay;
    e.linux_ = e.windows = e.macos = gm::Download{kAsset, gm::sha256_hex(bytes.data(), bytes.size())};
    return e;
}

const std::string kModIni = "[mod]\nid = test-mod\nname = Test mod\nversion = 1.0\napi = 1\ndescription = A test.\n";

std::size_t files_below(const fs::path& dir) {
    std::size_t n = 0;
    std::error_code ec;
    for (fs::recursive_directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) n += it->is_regular_file(ec) ? 1 : 0;
    return n;
}

}  // namespace

TEST(catalogue_parsed) {
    const std::string text =
        "\xEF\xBB\xBF# a comment\n"
        "[catalogue]\nformat = 1\n\n"
        "[mod]\nid = one\nname = One\nauthor = Someone\nversion = 1.2\nkind = code\ngameplay = yes\nlicence = CC0-1.0\n"
        "page = https://github.com/someone/one\ndescription = Does one thing.\r\n"
        "windows = https://github.com/someone/one/releases/download/v1.2/one.zip\n"
        "windows_sha256 = 3839D9A35B3D74BF8F03D8E75966D2E97188AA61B34D0A478E0D77066DFE019F\n"
        "linux = https://evil.example.com/one.zip\nlinux_sha256 = 3839d9a35b3d74bf8f03d8e75966d2e97188aa61b34d0a478e0d77066dfe019f\n"
        "macos = https://github.com/someone/one/releases/download/v1.2/one-mac.zip\nmacos_sha256 = 1234\n"
        "colour = blue\n"
        "[mod]\nid = two\nversion = 2.0\nkind = lua\ngameplay = no\npage = http://example.com/two\n"
        "[mod]\nid = ../bad\nversion = 1\nkind = data\ngameplay = no\n"
        "[mod]\nid = nokind\nversion = 1\ngameplay = no\n"
        "[mod]\nid = nogameplay\nversion = 1\nkind = data\n"
        "[mod]\nid = spaced\nversion = 1 0\nkind = data\ngameplay = no\n"
        "[mod]\nid = oddversion\nversion = 1;2\nkind = data\ngameplay = no\n"
        "[mod]\nid = elsewhere\nversion = 1\nkind = data\ngameplay = no\npage = https://example.com/elsewhere\n"
        "[mod]\nid = one\nversion = 9\nkind = data\ngameplay = no\n"
        "[other]\nx = 1\n";
    gm::Catalogue c;
    std::string why;
    CHECK(gm::parse_catalogue(text, c, &why));
    CHECK(c.format == 1);
    CHECK(c.entries.size() == 3);
    if (c.entries.size() == 3) {
        CHECK(c.entries[2].id == "elsewhere" && c.entries[2].page.empty());   // a page off GitHub: left out (the entry stays)
        const gm::Entry& a = c.entries[0];
        CHECK(a.id == "one" && a.name == "One" && a.author == "Someone" && a.version == "1.2" && a.kind == gm::Kind::kCode && a.gameplay);
        CHECK(a.licence == "CC0-1.0" && a.page == "https://github.com/someone/one" && a.description == "Does one thing.");
        CHECK(a.for_system("windows") && a.for_system("windows")->sha256 == "3839d9a35b3d74bf8f03d8e75966d2e97188aa61b34d0a478e0d77066dfe019f");
        CHECK(!a.for_system("linux"));   // not on GitHub: that system left out
        CHECK(!a.for_system("macos"));   // no valid hash: left out
        const gm::Entry& b = c.entries[1];
        CHECK(b.id == "two" && b.name == "two" && b.kind == gm::Kind::kLua && !b.gameplay && b.page.empty());   // an http page dropped
        CHECK(!b.for_system("windows") && !b.for_system("linux") && !b.for_system("macos"));
    }
    auto noted = [&c](const std::string& part) {
        for (const std::string& n : c.notes)
            if (n.find(part) != std::string::npos) return true;
        return false;
    };
    CHECK(noted("unknown key colour") && noted("no valid id") && noted("kind must be") && noted("gameplay must be") &&
          noted("no version") && noted("listed twice") && noted("unknown section [other]") && noted("not on GitHub") &&
          noted("no valid macos_sha256") && noted("not an https address on github.com") && noted("oddversion (line"));
    // not a list at all, or one for a newer launcher
    CHECK(!gm::parse_catalogue("[mod]\nid = x\n", c, &why) && why.find("[catalogue]") != std::string::npos);
    CHECK(!gm::parse_catalogue("[catalogue]\nformat = 2\n", c, &why) && why.find("newer") != std::string::npos);
    CHECK(!gm::parse_catalogue("[catalogue]\n", c, &why));
    CHECK(gm::parse_catalogue("[catalogue]\nformat = 1\n", c, &why) && c.entries.empty());
    // text shown in the launcher: no control characters, capped
    CHECK(gm::parse_catalogue("[catalogue]\nformat=1\n[mod]\nid=x\nversion=1\nkind=data\ngameplay=no\nname=A\x01" "B\ndescription=" +
                                  std::string(3000, 'z') + "\n", c, &why));
    CHECK(c.entries.size() == 1 && c.entries[0].name == "AB" && c.entries[0].description.size() < 1100);
}

TEST(hosts) {
    CHECK(gm::host_of("https://GitHub.com/a/b") == "github.com");
    CHECK(gm::host_of("https://github.com:443/a") == "github.com");
    CHECK(gm::host_of("https://github.com:8443/a").empty());
    CHECK(gm::host_of("http://github.com/a").empty());
    CHECK(gm::host_of("https://github.com@evil.com/a").empty());
    CHECK(gm::host_of("https://github.com\\@evil.com/a").empty());
    CHECK(gm::host_of("https:///a").empty());
    CHECK(gm::host_of("https://github.com?x=1") == "github.com");
    CHECK(gm::allowed_host("https://github.com/x/y/releases/download/v1/a.zip"));
    CHECK(gm::allowed_host(kCdn));
    CHECK(gm::allowed_host("https://objects.githubusercontent.com/github-production-release-asset-2e65be/1"));
    CHECK(gm::allowed_host(gm::kCatalogueUrl));
    CHECK(!gm::allowed_host("http://github.com/x"));
    CHECK(!gm::allowed_host("https://github.com.evil.com/x"));
    CHECK(!gm::allowed_host("https://evil.com/github.com/x"));
    CHECK(!gm::allowed_host("https://gist.githubusercontent.com/x"));
    CHECK(!gm::allowed_host("ftp://github.com/x"));
    CHECK(gm::valid_sha256(std::string(64, 'a')) && gm::valid_sha256(std::string(64, 'F')));
    CHECK(!gm::valid_sha256(std::string(63, 'a')) && !gm::valid_sha256(std::string(64, 'g')));
    CHECK(gm::sha256_hex("abc", 3) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");   // FIPS 180-2's example
}

TEST(redirects_checked) {
    {   // GitHub's way: the release address, then its file server
        Server s;
        s.redirect(kAsset, kCdn);
        s.file(kCdn, "BYTES");
        const update::Response r = gm::get_checked(kAsset, 100, s.fetch());
        CHECK(r.ok && r.status == 200 && r.body == "BYTES" && s.asked.size() == 2);
    }
    {   // a redirect off GitHub: refused before it is asked
        Server s;
        s.redirect(kAsset, "https://evil.example.com/x.zip");
        s.file("https://evil.example.com/x.zip", "EVIL");
        const update::Response r = gm::get_checked(kAsset, 100, s.fetch());
        CHECK(!r.ok && r.error.find("evil.example.com") != std::string::npos && s.asked.size() == 1);
    }
    {   // to plain http: refused
        Server s;
        s.redirect(kAsset, "http://github.com/x.zip");
        const update::Response r = gm::get_checked(kAsset, 100, s.fetch());
        CHECK(!r.ok && s.asked.size() == 1);
    }
    {   // a relative target stays on the same host; 307 / 308 too
        Server s;
        s.redirect(kAsset, "/someone/elsewhere.zip", 307);
        s.redirect("https://github.com/someone/elsewhere.zip", kCdn, 308);
        s.file(kCdn, "OK");
        const update::Response r = gm::get_checked(kAsset, 100, s.fetch());
        CHECK(r.ok && r.body == "OK" && s.asked.size() == 3);
    }
    {   // a loop: stops
        Server s;
        s.redirect(kAsset, kCdn);
        s.redirect(kCdn, kAsset);
        const update::Response r = gm::get_checked(kAsset, 100, s.fetch());
        CHECK(!r.ok && r.error == "too many redirects" && s.asked.size() == std::size_t(gm::kMaxRedirects) + 1);
    }
    {   // no target
        Server s;
        s.redirect(kAsset, "");
        CHECK(!gm::get_checked(kAsset, 100, s.fetch()).ok);
    }
    {   // the first address itself
        Server s;
        CHECK(!gm::get_checked("https://example.com/a.zip", 100, s.fetch()).ok && s.asked.empty());
    }
}

TEST(hash_checked_before_anything_is_written) {
    fs::remove_all(kRoot);
    const std::string zip = make_zip(kRoot / "src" / "test-mod.zip", {{"test-mod/mod.ini", kModIni}, {"test-mod/data/DATA/X.TXT", "x"}});
    const fs::path mods = kRoot / "mods", work = kRoot / "work";
    Server s;
    s.redirect(kAsset, kCdn);
    s.file(kCdn, zip);
    {   // the list's hash: downloaded
        const gm::Fetched f = gm::download(entry("test-mod", "1.0", zip), "linux", s.fetch());
        CHECK(f.ok && f.bytes == zip);
    }
    {   // another hash: refused, nothing written
        gm::Entry e = entry("test-mod", "1.0", zip);
        e.linux_.sha256 = std::string(64, '0');
        const gm::Fetched f = gm::download(e, "linux", s.fetch());
        CHECK(!f.ok && f.bytes.empty() && f.why.find("SHA-256") != std::string::npos);
        CHECK(!fs::exists(mods) && !fs::exists(work));
    }
    {   // a changed file on the server: refused
        Server s2 = s;
        std::string changed = zip;
        changed[changed.size() / 2] ^= 1;
        s2.file(kCdn, changed);
        CHECK(!gm::download(entry("test-mod", "1.0", zip), "linux", s2.fetch()).ok);
    }
    {   // no download for this system; a 404
        gm::Entry e = entry("test-mod", "1.0", zip);
        e.macos = {};
        CHECK(!gm::download(e, "macos", s.fetch()).ok);
        Server none;
        const gm::Fetched f = gm::download(entry("test-mod", "1.0", zip), "linux", none.fetch());
        CHECK(!f.ok && f.why.find("404") != std::string::npos);
    }
}

TEST(install_end_to_end) {
    fs::remove_all(kRoot);
    const fs::path mods = kRoot / "mods", work = kRoot / "work";
    const std::string zip = make_zip(kRoot / "src" / "v1.zip", {{"test-mod/mod.ini", kModIni}, {"test-mod/data/DATA/X.TXT", "x"}});
    Server s;
    s.redirect(kAsset, kCdn);
    s.file(kCdn, zip);
    const gm::Entry e = entry("test-mod", "1.0", zip);
    CHECK(gm::status_of(e, b3mod::discover(mods), "linux") == gm::Status::kNotInstalled);
    const gm::Fetched f = gm::download(e, "linux", s.fetch());
    CHECK(f.ok);
    const b3mod::InstallResult r = gm::install_bytes(e, f.bytes, work, mods, false);
    CHECK(r.ok && r.id == "test-mod" && r.version == "1.0");
    CHECK(fs::exists(mods / "test-mod" / "mod.ini") && fs::exists(mods / "test-mod" / "data" / "DATA" / "X.TXT"));
    CHECK(!fs::exists(work / "test-mod.zip"));   // the download is not kept
    const std::vector<b3mod::Mod> found = b3mod::discover(mods);
    CHECK(gm::status_of(e, found, "linux") == gm::Status::kInstalled);
    // newly installed: off, as a mod added by hand
    const b3mod::Order o = b3mod::merged_order({}, found);
    CHECK(o.entries.size() == 1 && !o.entries[0].enabled);
    // the list names a newer version: Update; an update replaces it
    std::string ini2 = kModIni;
    ini2.replace(ini2.find("1.0"), 3, "1.10");
    const std::string zip2 = make_zip(kRoot / "src" / "v2.zip", {{"mod.ini", ini2}, {"data/DATA/Y.TXT", "y"}});
    const gm::Entry e2 = entry("test-mod", "1.10", zip2);
    CHECK(gm::status_of(e2, found, "linux") == gm::Status::kUpdate);   // 1.0 < 1.10 (numbers, not text)
    CHECK(gm::status_of(entry("test-mod", "1.0.0", zip), found, "linux") == gm::Status::kInstalled);   // 1.0 == 1.0.0
    CHECK(gm::status_of(entry("test-mod", "0.9", zip), found, "linux") == gm::Status::kInstalled);    // a newer one installed
    gm::Entry no_dl = entry("other", "1", zip);
    no_dl.linux_ = {};
    CHECK(gm::status_of(no_dl, found, "linux") == gm::Status::kNoDownload);
    gm::Entry newer_elsewhere = entry("test-mod", "2.0", zip);   // newer, but not for this system: no Update offered
    newer_elsewhere.linux_ = {};
    CHECK(gm::status_of(newer_elsewhere, found, "linux") == gm::Status::kInstalled);
    CHECK(gm::status_of(newer_elsewhere, found, "windows") == gm::Status::kUpdate);
    CHECK(!gm::install_bytes(e2, zip2, work, mods, false).ok);   // installed already: only as an update
    const b3mod::InstallResult r2 = gm::install_bytes(e2, zip2, work, mods, true);
    CHECK(r2.ok && r2.replaced);
    CHECK(fs::exists(mods / "test-mod" / "data" / "DATA" / "Y.TXT") && !fs::exists(mods / "test-mod" / "data" / "DATA" / "X.TXT"));
    CHECK(gm::status_of(e2, b3mod::discover(mods), "linux") == gm::Status::kInstalled);
}

TEST(manifest_checked_against_the_list) {
    fs::remove_all(kRoot);
    const fs::path mods = kRoot / "mods", work = kRoot / "work";
    auto refused = [&](const gm::Entry& e, const std::string& bytes, const std::string& part) {
        const b3mod::InstallResult r = gm::install_bytes(e, bytes, work, mods, false);
        bool said = false;
        for (const std::string& er : r.errors) said = said || er.find(part) != std::string::npos;
        if (!said)
            for (const std::string& er : r.errors) std::printf("    (%s)\n", er.c_str());
        return !r.ok && said && files_below(mods) == 0;
    };
    const std::string zip = make_zip(kRoot / "src" / "a.zip", {{"mod.ini", kModIni}});
    CHECK(refused(entry("other-mod", "1.0", zip), zip, "not other-mod"));        // another id
    CHECK(refused(entry("test-mod", "1.1", zip), zip, "version 1.1"));           // another version
    CHECK(refused(entry("test-mod", "1.0", zip, gm::Kind::kCode), zip, "data mod"));   // the list says code
    const std::string code_ini = "[mod]\nid = test-mod\nversion = 1.0\napi = 2\n[code]\nlinux = bin/x.so\nwindows = bin/x.dll\ngameplay = yes\n";
    const std::string czip = make_zip(kRoot / "src" / "c.zip", {{"mod.ini", code_ini}, {"bin/x.so", "ELF"}});
    CHECK(refused(entry("test-mod", "1.0", czip, gm::Kind::kData), czip, "code mod"));               // code the list did not say
    CHECK(refused(entry("test-mod", "1.0", czip, gm::Kind::kCode, false), czip, "changes gameplay"));   // gameplay it did not say
    CHECK(refused(entry("test-mod", "1.0", zip), "not a zip at all", ""));
    CHECK(gm::install_bytes(entry("test-mod", "1.0", czip, gm::Kind::kCode, true), czip, work, mods, false).ok);
    const std::string lua_ini = "[mod]\nid = lua-mod\nversion = 2\napi = 3\n[script]\nmain = scripts/main.lua\ngameplay = no\n";
    b3mod::Manifest m = b3mod::parse_manifest(lua_ini).m;
    CHECK(gm::kind_of(m) == gm::Kind::kLua && !gm::changes_gameplay(m));
    m.script.unsafe = true;
    CHECK(gm::kind_of(m) == gm::Kind::kCode);   // asked about as code: listed as code
}

TEST(safe_unpack) {
    fs::remove_all(kRoot);
    const fs::path mods = kRoot / "mods", work = kRoot / "work";
    auto try_zip = [&](const std::vector<RawEntry>& es) {
        const std::string z = raw_zip(es);
        const b3mod::InstallResult r = gm::install_bytes(entry("test-mod", "1.0", z), z, work, mods, false);
        return r;
    };
    const RawEntry ini{"mod.ini", kModIni};
    for (const char* evil : {"../evil.txt", "data/../../evil.txt", "/abs.txt", "\\abs.txt", "C:/evil.txt", "data/C:evil.txt", "data/CON",
                             "data/a\\..\\..\\evil.txt"}) {
        std::vector<RawEntry> es(1, ini);
        es.push_back(RawEntry{evil, "bad"});
        const b3mod::InstallResult r = try_zip(es);
        CHECK(!r.ok);
        if (r.ok) std::printf("    (installed with %s)\n", evil);
        CHECK(!fs::exists(kRoot / "evil.txt") && !fs::exists(mods / "evil.txt") && !fs::exists(mods / "test-mod"));
    }
    {   // a symbolic link (Unix attributes)
        RawEntry link{"data/link", "/etc/passwd"};
        link.made_by = 3 << 8 | 20;
        link.external = std::uint32_t(0120777) << 16;
        std::vector<RawEntry> es(1, ini);
        es.push_back(link);
        CHECK(!try_zip(es).ok && !fs::exists(mods / "test-mod"));
    }
    {   // two names that are one file on Windows and macOS
        std::vector<RawEntry> es(1, ini);
        es.push_back(RawEntry{"data/A.TXT", "1"});
        es.push_back(RawEntry{"data/a.txt", "2"});
        CHECK(!try_zip(es).ok && !fs::exists(mods / "test-mod"));
    }
    {   // no mod.ini: not the listed mod (a pack of game folders is not installed from the list either)
        const std::vector<RawEntry> es(1, RawEntry{"DATA/X.TXT", "x"});
        CHECK(!try_zip(es).ok && !fs::exists(mods));
    }
    {   // the same archive without the bad entry installs
        std::vector<RawEntry> es(1, ini);
        es.push_back(RawEntry{"data/ok.txt", "ok"});
        CHECK(try_zip(es).ok && fs::exists(mods / "test-mod" / "data" / "ok.txt"));
    }
    CHECK(files_below(kRoot / "work") == 0);   // no download left behind
}

TEST(signed_list) {   // review: the online list counts only with the release key's signature in the list's namespace
    namespace tl = gm::testlist;
    std::string why;
    CHECK(gm::verify_catalogue(tl::kList, tl::kSig, tl::kKey, &why));
    std::string changed = tl::kList;
    changed.replace(changed.find("1.0"), 3, "9.9");
    CHECK(!gm::verify_catalogue(changed, tl::kSig, tl::kKey, &why) && why.find("not valid") != std::string::npos);   // the text changed
    CHECK(!gm::verify_catalogue(tl::kList, tl::kSigUpdateNamespace, tl::kKey, &why) && why.find("not valid") != std::string::npos);   // the update's namespace
    CHECK(!gm::verify_catalogue(tl::kList, tl::kSig, update::kReleaseKey, &why));   // another key (the port's own)
    CHECK(!gm::verify_catalogue(tl::kList, "", tl::kKey, &why) && why == "it is not signed");
    CHECK(!gm::verify_catalogue(tl::kList, tl::kSig, "", &why) && why.find("no key") != std::string::npos);
    CHECK(!gm::verify_catalogue(tl::kList, "-----BEGIN SSH SIGNATURE-----\nnot base64!\n-----END SSH SIGNATURE-----\n", tl::kKey, &why));
    CHECK(std::string(gm::kSignatureNamespace) != update::kSignatureNamespace);
    // review (rollback): an older list, validly signed, is still older than the shipped one
    CHECK(gm::verify_catalogue(tl::kListOld, tl::kSigOld, tl::kKey, &why));
    gm::Catalogue now, old, shipped;
    CHECK(gm::parse_catalogue(tl::kList, now) && gm::parse_catalogue(tl::kListOld, old) && now.serial == 999999 && old.serial == 0);
    shipped.serial = 5;
    CHECK(gm::older_than_shipped(now, shipped).empty());
    CHECK(gm::older_than_shipped(old, shipped).find("older") != std::string::npos);
    shipped.serial = 0;
    CHECK(gm::older_than_shipped(old, shipped).empty());   // the same serial: not older
    CHECK(gm::parse_catalogue("[catalogue]\nformat = 1\nserial = -3\n", old) && old.serial == 0 && !old.notes.empty());
    CHECK(gm::parse_catalogue("[catalogue]\nformat = 1\n", old) && old.serial == 0);
    CHECK(std::string(gm::kCatalogueSigUrl) == std::string(gm::kCatalogueUrl) + ".sig");
}

TEST(the_repositorys_list) {   // mods/catalogue.ini: what the launcher shows, every entry read without a note
    const std::string text = read_file("mods/catalogue.ini");
    gm::Catalogue c;
    std::string why;
    CHECK(gm::parse_catalogue(text, c, &why));
    for (const std::string& n : c.notes) std::printf("    note: %s\n", n.c_str());
    CHECK(c.notes.empty());
    CHECK(c.entries.size() >= 4);
    CHECK(c.serial >= 1);   // review: raised at each change (tools/release/sign_mod_list.sh checks it)
    for (const gm::Entry& e : c.entries) {
        CHECK(!e.name.empty() && !e.author.empty() && !e.description.empty() && !e.licence.empty() && gm::host_of(e.page) == "github.com");
        CHECK(e.for_system("windows") || e.for_system("linux") || e.for_system("macos"));
        for (const char* sys : {"windows", "linux", "macos"})
            if (const gm::Download* d = e.for_system(sys)) CHECK(gm::host_of(d->url) == "github.com" && d->url.find("/releases/download/") != std::string::npos);
    }
    // its signature (tools/release/sign_mod_list.sh), once the maintainer has signed it: the list as it is now
    if (fs::exists("mods/catalogue.ini.sig")) {
        CHECK(gm::verify_catalogue(text, read_file("mods/catalogue.ini.sig"), update::kReleaseKey, &why));
        if (!why.empty()) std::printf("    mods/catalogue.ini.sig: %s (edited since it was signed? tools/release/sign_mod_list.sh)\n", why.c_str());
    } else {
        std::printf("    (mods/catalogue.ini.sig not there yet: the online list is used once it is signed)\n");
    }
}

TEST(scratch_removed) {
    fs::remove_all(kRoot);
    CHECK(!fs::exists(kRoot));
}

TEST_MAIN("test_launcher_getmods: the GET MODS page (src/b3launcher/getmods.h): the list, the hosts, the hash, the safe unpack")
