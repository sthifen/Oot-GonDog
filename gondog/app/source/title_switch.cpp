#include "language.hpp"
#ifdef __SWITCH__
// Instala el NSP con los servicios de la consola (ncm y ns). El registro en el HOME sale de Caldera (shortcut.c).
#include <switch.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "core.hpp"
#include "cover.hpp"

using core::File;

namespace {
struct Store {
    NcmStorageId id = NcmStorageId_SdCard;
    NcmContentStorage cs = {};
    NcmContentMetaDatabase db = {};
    bool open(NcmStorageId s) {
        close();
        id = s;
        return R_SUCCEEDED(ncmOpenContentStorage(&cs, s)) && R_SUCCEEDED(ncmOpenContentMetaDatabase(&db, s));
    }
    void close() {
        ncmContentMetaDatabaseClose(&db);
        ncmContentStorageClose(&cs);
        db = {};
        cs = {};
    }
    std::vector<NcmContentMetaKey> keys() {
        NcmContentMetaKey k[8];
        s32 total = 0, n = 0;
        if (R_FAILED(ncmContentMetaDatabaseList(&db, &total, &n, k, 8, NcmContentMetaType_Application, core::kTitleId,
                                                core::kTitleId, core::kTitleId, NcmContentInstallType_Full)))
            n = 0;
        return std::vector<NcmContentMetaKey>(k, k + n);
    }
    std::vector<NcmContentInfo> contents(const NcmContentMetaKey& k) {
        NcmContentInfo c[16];
        s32 n = 0;
        if (R_FAILED(ncmContentMetaDatabaseListContentInfo(&db, &n, c, 16, &k, 0))) n = 0;
        return std::vector<NcmContentInfo>(c, c + n);
    }
    ~Store() { close(); }
};

struct Ncm {
    bool ok = R_SUCCEEDED(ncmInitialize());
    ~Ncm() { if (ok) ncmExit(); }
};

// Abre el almacenamiento donde está el título (SD o memoria interna).
bool find(Store& s, NcmContentMetaKey& key) {
    for (NcmStorageId id : {NcmStorageId_SdCard, NcmStorageId_BuiltInUser})
        if (s.open(id)) {
            auto k = s.keys();
            if (!k.empty()) {
                key = *std::max_element(k.begin(), k.end(), [](auto& a, auto& b) { return a.version < b.version; });
                return true;
            }
        }
    return false;
}

std::string hex(const NcmContentId& id) {
    char s[33];
    for (int i = 0; i < 16; i++) snprintf(s + i * 2, 3, "%02x", id.c[i]);
    return s;
}
NcmContentId from_hex(const std::string& s) {
    NcmContentId id = {};
    for (int i = 0; i < 16; i++) id.c[i] = (u8)strtoul(s.substr(i * 2, 2).c_str(), nullptr, 16);
    return id;
}
bool same(const NcmContentId& a, const NcmContentId& b) { return !memcmp(&a, &b, sizeof(a)); }
bool is_cnmt(const File& f) { return f.name.size() > 9 && !f.name.compare(f.name.size() - 9, 9, ".cnmt.nca"); }

// Lee el .cnmt de adentro del .cnmt.nca ya registrado.
Result read_cnmt(NcmContentStorage* cs, const NcmContentId& id, std::vector<u8>& out) {
    char path[FS_MAX_PATH] = {0};
    Result rc = ncmContentStorageGetPath(cs, path, sizeof(path), &id);
    if (R_FAILED(rc)) return rc;
    FsFileSystem fs;
    rc = fsOpenFileSystemWithId(&fs, core::kTitleId, FsFileSystemType_ContentMeta, path, FsContentAttributes_All);
    if (R_FAILED(rc)) return rc;
    FsDir dir;
    FsDirectoryEntry e;
    s64 n = 0;
    rc = fsFsOpenDirectory(&fs, "/", FsDirOpenMode_ReadFiles, &dir);
    if (R_SUCCEEDED(rc)) {
        rc = fsDirRead(&dir, &n, 1, &e);
        fsDirClose(&dir);
    }
    if (R_SUCCEEDED(rc) && n == 1) {
        char p[FS_MAX_PATH];
        snprintf(p, sizeof(p), "/%.760s", e.name);
        FsFile f;
        rc = fsFsOpenFile(&fs, p, FsOpenMode_Read, &f);
        if (R_SUCCEEDED(rc)) {
            s64 size = 0;
            u64 got = 0;
            rc = fsFileGetSize(&f, &size);
            if (R_SUCCEEDED(rc) && size > 0 && size < 0x10000) {
                out.resize(size);
                rc = fsFileRead(&f, 0, out.data(), size, FsReadOption_None, &got);
                if (got != (u64)size) out.clear();
            }
            fsFileClose(&f);
        }
    }
    fsFsClose(&fs);
    return rc;
}

// El archivo de ícono que nombra el .cnmt. Con una portada puesta, el registro dice otro y este está guardado en la SD.
bool original_control(Store& s, const NcmContentMetaKey& k, NcmContentId& id) {
    NcmContentId meta;
    std::vector<u8> c;
    if (R_FAILED(ncmContentMetaDatabaseGetContentIdByType(&s.db, &meta, &k, NcmContentType_Meta)) || R_FAILED(read_cnmt(&s.cs, meta, c)) || c.size() < 0x20) return false;
    u16 ext, count;
    memcpy(&ext, &c[0xE], 2);
    memcpy(&count, &c[0x10], 2);
    for (u16 i = 0; i < count; i++) {
        NcmPackagedContentInfo p;
        const size_t at = 0x20 + ext + i * sizeof(p);
        if (at + sizeof(p) > c.size()) return false;
        memcpy(&p, &c[at], sizeof(p));
        if (p.info.content_type == NcmContentType_Control) { id = p.info.content_id; return true; }
    }
    return false;
}
std::string saved_control(const NcmContentId& id) { return std::string(core::kData) + "/portada/original/" + hex(id) + ".nca"; }
bool read_control(Store& s, const NcmContentId& id, core::Bytes& out) {
    s64 size = 0;
    if (R_FAILED(ncmContentStorageGetSizeFromContentId(&s.cs, &size, &id)) || size <= 0 || size > (4 << 20)) return false;
    out.resize(size);
    return R_SUCCEEDED(ncmContentStorageReadContentIdFile(&s.cs, out.data(), size, &id, 0)) && !core::sha_hex(out.data(), size).compare(0, 32, hex(id));
}
bool load_saved(const NcmContentId& id, core::Bytes& out) {
    return core::read_file(saved_control(id), out) && !core::sha_hex(out.data(), out.size()).compare(0, 32, hex(id));
}

// Del .cnmt (formato del paquete) al registro que guarda ncm.
bool make_record(const std::vector<u8>& c, const NcmContentId& meta_id, u64 meta_size,
                 const std::vector<NcmContentId>& have, NcmContentMetaKey& key, std::vector<u8>& out) {
    if (c.size() < 0x20) return false;
    u16 ext, count, metas;
    key = {};
    memcpy(&key.id, &c[0], 8);
    memcpy(&key.version, &c[8], 4);
    key.type = c[0xC];
    memcpy(&ext, &c[0xE], 2);
    memcpy(&count, &c[0x10], 2);
    memcpy(&metas, &c[0x12], 2);
    if (key.id != core::kTitleId || key.type != NcmContentMetaType_Application || metas || count > 15 ||
        c.size() < 0x20u + ext + count * sizeof(NcmPackagedContentInfo))
        return false;
    std::vector<NcmContentInfo> infos(1);
    infos[0].content_id = meta_id;
    ncmU64ToContentInfoSize(meta_size, &infos[0]);
    infos[0].content_type = NcmContentType_Meta;
    for (u16 i = 0; i < count; i++) {
        NcmPackagedContentInfo p;
        memcpy(&p, &c[0x20 + ext + i * sizeof(p)], sizeof(p));
        if (p.info.content_type == NcmContentType_DeltaFragment) continue;
        if (std::none_of(have.begin(), have.end(), [&](auto& h) { return same(h, p.info.content_id); })) return false;
        infos.push_back(p.info);
    }
    NcmContentMetaHeader h = {};
    h.extended_header_size = ext;
    h.content_count = (u16)infos.size();
    out.resize(sizeof(h) + ext + infos.size() * sizeof(NcmContentInfo));
    memcpy(&out[0], &h, sizeof(h));
    memcpy(&out[sizeof(h)], &c[0x20], ext);
    memcpy(&out[sizeof(h) + ext], infos.data(), infos.size() * sizeof(NcmContentInfo));
    return true;
}

Result push_home(const NcmContentMetaKey& key, NcmStorageId storage, bool replace) {
    Result rc = nsInitialize();
    if (R_FAILED(rc)) return rc;
    Service man;
    rc = nsGetApplicationManagerInterface(&man);
    if (R_SUCCEEDED(rc)) {
        u64 id = key.id;
        if (replace) serviceDispatchIn(&man, 27, id); // DeleteApplicationRecord; las partidas no se tocan
        struct { NcmContentMetaKey key; u8 storage; u8 pad[7]; } rec = {key, (u8)storage, {0}};
        struct { u8 event; u8 pad[7]; u64 id; } in = {3, {0}, id};
        rc = serviceDispatchIn(&man, 16, in, .buffer_attrs = {SfBufferAttr_HipcMapAlias | SfBufferAttr_In},
                               .buffers = {{&rec, sizeof(rec)}});
        serviceClose(&man);
    }
    nsExit();
    return rc;
}
} // namespace

namespace title {
void sha256(const void* p, size_t n, uint8_t out[32]) { sha256CalculateHash(out, p, n); }

std::string installed_cnmt() {
    Ncm ncm;
    Store s;
    NcmContentMetaKey k;
    NcmContentId id;
    if (!ncm.ok || !find(s, k) || R_FAILED(ncmContentMetaDatabaseGetContentIdByType(&s.db, &id, &k, NcmContentType_Meta)))
        return "";
    return hex(id);
}

bool has_data(int which) {
    Ncm ncm;
    Store s;
    NcmContentMetaKey k;
    for (NcmStorageId id : {NcmStorageId_SdCard, NcmStorageId_BuiltInUser})
        if (ncm.ok && s.open(id) && R_SUCCEEDED(ncmContentMetaDatabaseGetLatestContentMetaKey(&s.db, &k, core::kTitleId + 0x1000 + which)))
            return true;
    return false;
}

// Un contenido adicional del NSP único, montado para leerlo.
static bool mount(u64 id, const char* dev) {
    Result rc = 0;
    for (NcmStorageId s : {NcmStorageId_None, NcmStorageId_SdCard, NcmStorageId_BuiltInUser}) // como lo abre el juego (bundle.c)
        if (R_SUCCEEDED(rc = romfsMountFromDataArchive(id, s, dev))) return true;
    // Si así no se deja, por su contenido registrado, como se lee el ícono.
    Ncm ncm;
    Store st;
    NcmContentMetaKey k;
    NcmContentId c;
    char path[FS_MAX_PATH] = {0};
    FsFileSystem fs;
    for (NcmStorageId s : {NcmStorageId_SdCard, NcmStorageId_BuiltInUser})
        if (ncm.ok && st.open(s) && R_SUCCEEDED(ncmContentMetaDatabaseGetLatestContentMetaKey(&st.db, &k, id)) &&
            R_SUCCEEDED(ncmContentMetaDatabaseGetContentIdByType(&st.db, &c, &k, NcmContentType_Data)) && R_SUCCEEDED(ncmContentStorageGetPath(&st.cs, path, sizeof(path), &c)) &&
            R_SUCCEEDED(fsOpenFileSystemWithId(&fs, id, FsFileSystemType_ContentData, path, FsContentAttributes_All)) && fsdevMountDevice(dev, fs) >= 0) return true;
    char t[64];
    snprintf(t, sizeof(t), "%s: no se abre, %08X", dev, rc);
    core::trace(t);
    return false;
}
std::string data_root() {
    static bool on = false;
    return (on = on || mount(core::kTitleId + 0x1001, "zelda")) ? "zelda:" : "";
}
std::string extra_root() {
    static bool on = false;
    return (on = on || mount(core::kTitleId + 0x1002, "zeldax")) ? "zeldax:" : "";
}

Running running() {
    u64 pid = 0, id = 0, me = 0;
    bool yes = false;
    svcGetProcessId(&me, CUR_PROCESS_HANDLE);
    if (R_SUCCEEDED(pmdmntInitialize())) {
        if (R_SUCCEEDED(pmdmntGetApplicationProcessId(&pid)) && R_SUCCEEDED(pminfoInitialize())) {
            yes = R_SUCCEEDED(pminfoGetProgramId(&id, pid)) && id == core::kTitleId;
            pminfoExit();
        }
        pmdmntExit();
    }
    Running r = !yes ? No : pid == me ? Self : Game;
    // Para saber desde dónde se abrió si alguien reporta un problema.
    char t[160];
    snprintf(t, sizeof(t), tr_ui("applet %d, aplicacion %lu (%016lx), esta app %lu, resultado %d\n", "applet %d, application %lu (%016lx), this app %lu, result %d\n"), (int)appletGetAppletType(),
             (unsigned long)pid, (unsigned long)id, (unsigned long)me, (int)r);
    core::make_dirs(core::kData);
    core::write_file(std::string(core::kData) + "/registro.txt", core::Bytes(t, t + strlen(t)));
    return r;
}

bool read(std::vector<File>& out, std::string& err) {
    out.clear();
    err = tr_ui("No se pudo leer la versión instalada.", "Could not identify the installed version.");
    Ncm ncm;
    Store s;
    NcmContentMetaKey k;
    if (!ncm.ok || !find(s, k)) return false;
    for (auto& c : s.contents(k)) {
        s64 size = 0;
        NcmContentId own;
        if (c.content_type == NcmContentType_Control && original_control(s, k, own) && !same(own, c.content_id)) {
            File f{hex(own) + ".nca", {}}; // hay una portada puesta: se guarda el ícono con que vino la versión
            if (!load_saved(own, f.data)) return false;
            out.push_back(std::move(f));
            continue;
        }
        if (R_FAILED(ncmContentStorageGetSizeFromContentId(&s.cs, &size, &c.content_id)) || size <= 0) return false;
        if (size > (64 << 20)) {
            err = tr_ui("El Zelda instalado trae el juego adentro (Ounce2NX 0.1.7 o posterior). No lo reemplazo para no borrártelo.", "This installation contains your game data. GonDog stopped the update to avoid deleting it.");
            return false;
        }
        File f{hex(c.content_id) + (c.content_type == NcmContentType_Meta ? ".cnmt.nca" : ".nca"), core::Bytes(size)};
        for (s64 o = 0; o < size; o += 0x100000)
            if (R_FAILED(ncmContentStorageReadContentIdFile(&s.cs, &f.data[o], std::min<s64>(0x100000, size - o),
                                                            &c.content_id, o)))
                return false;
        if (core::sha_hex(f.data.data(), size).compare(0, 32, f.name, 0, 32)) return false;
        out.push_back(std::move(f));
    }
    if (out.empty()) return false;
    err.clear();
    return true;
}

bool install(const std::vector<File>& files, std::string& err) {
    Result rc = 0;
    const char* stage = "ncm";
    Ncm ncm;
    Store s;
    NcmContentMetaKey old = {}, key = {};
    std::vector<NcmContentId> added, ids;
    NcmContentId meta = {};
    u64 meta_size = 0;
    std::vector<u8> cnmt, rec, old_rec;
    std::vector<NcmContentInfo> old_contents;
    bool had = false, ok = false;
    auto step = [&](const char* n, Result r) { stage = n; rc = r; return R_SUCCEEDED(r); };
    do {
        if (!ncm.ok) break;
        had = find(s, old);
        if (!had && !s.open(NcmStorageId_SdCard)) break;
        if (had) {
            old_contents = s.contents(old);
            u64 n = 0;
            if (!step("base", ncmContentMetaDatabaseGetSize(&s.db, &n, &old))) break;
            old_rec.resize(n);
            if (!step("base", ncmContentMetaDatabaseGet(&s.db, &old, &n, old_rec.data(), n))) break;
        }
        bool good = true;
        for (auto& f : files) {
            NcmContentId id = from_hex(f.name);
            ids.push_back(id);
            if (is_cnmt(f)) { meta = id; meta_size = f.data.size(); }
            bool has = false;
            if (!(good = step(tr_ui("contenido", "content"), ncmContentStorageHas(&s.cs, &has, &id)))) break;
            if (has) continue;
            NcmPlaceHolderId ph;
            if (!(good = step(tr_ui("contenido", "content"), ncmContentStorageGeneratePlaceHolderId(&s.cs, &ph)))) break;
            if (!(good = step(tr_ui("espacio", "storage"), ncmContentStorageCreatePlaceHolder(&s.cs, &id, &ph, f.data.size())))) break;
            for (size_t o = 0; good && o < f.data.size(); o += 0x100000)
                good = step(tr_ui("escritura", "write"), ncmContentStorageWritePlaceHolder(&s.cs, &ph, o, &f.data[o],
                                                                         std::min<size_t>(0x100000, f.data.size() - o)));
            if (good) good = step(tr_ui("registro", "registration"), ncmContentStorageRegister(&s.cs, &id, &ph));
            if (!good) { ncmContentStorageDeletePlaceHolder(&s.cs, &ph); break; }
            added.push_back(id);
        }
        if (!good || !step("cnmt", read_cnmt(&s.cs, meta, cnmt))) break;
        stage = tr_ui("datos", "data");
        if (!make_record(cnmt, meta, meta_size, ids, key, rec)) break;
        bool same_key = had && !memcmp(&old, &key, sizeof(key));
        // Con la app corriendo como Zelda se puede cambiar el contenido, pero no su registro en el HOME.
        if (!same_key && running() == Self) { stage = tr_ui("HOME: abre la app desde otro juego", "launch GonDog through a different game"); break; }
        if (!step("base", ncmContentMetaDatabaseSet(&s.db, &key, rec.data(), rec.size()))) break;
        // Lo nuevo entra y lo viejo sale en el mismo guardado.
        bool set = !had || same_key || step("base", ncmContentMetaDatabaseRemove(&s.db, &old));
        if (set) set = step("base", ncmContentMetaDatabaseCommit(&s.db));
        if (set && !same_key) set = step("HOME", push_home(key, s.id, had));
        if (!set) {
            if (!same_key) ncmContentMetaDatabaseRemove(&s.db, &key);
            if (had) ncmContentMetaDatabaseSet(&s.db, &old, old_rec.data(), old_rec.size());
            Result keep = rc;
            if (R_FAILED(ncmContentMetaDatabaseCommit(&s.db))) added.clear(); // sin saber cuál quedó: no borrar nada
            if (had && !same_key) push_home(old, s.id, true);
            rc = keep;
            break;
        }
        ok = true;
    } while (false);

    if (ok) {
        for (auto& c : old_contents)
            if (std::none_of(ids.begin(), ids.end(), [&](auto& i) { return same(i, c.content_id); }))
                ncmContentStorageDelete(&s.cs, &c.content_id);
        return true;
    }
    for (auto& id : added) ncmContentStorageDelete(&s.cs, &id);
    char b[120];
    snprintf(b, sizeof(b), tr_ui("No se pudo instalar (%s, %08X).", "Installation failed (%s, error %08X)."), stage, rc);
    err = b;
    return false;
}

bool header_crypt(uint8_t* h, bool encrypt) {
    // Las mismas fuentes públicas que usa Caldera para sus accesos; la clave sale de la consola y no se guarda.
    static const u8 src[16] = {0x1f, 0x12, 0x91, 0x3a, 0x4a, 0xcb, 0xf0, 0x0d, 0x4c, 0xde, 0x3a, 0xf6, 0xd5, 0x23, 0x88, 0x2a};
    static const u8 wrapped[32] = {0x5a, 0x3e, 0xd8, 0x4f, 0xde, 0xc0, 0xd8, 0x26, 0x31, 0xf7, 0xe2, 0x5d, 0x19, 0x7b, 0xf5, 0xd0,
                                   0x1c, 0x9b, 0x7b, 0xfa, 0xf6, 0x28, 0x18, 0x3d, 0x71, 0xf6, 0x4d, 0x73, 0xf1, 0x50, 0xb9, 0xd2};
    u8 kek[16] = {0}, key[32] = {0};
    if (R_FAILED(splCryptoInitialize())) return false;
    Result rc = splCryptoGenerateAesKek(src, 0, 0, kek);
    if (R_SUCCEEDED(rc)) rc = splCryptoGenerateAesKey(kek, wrapped, key);
    if (R_SUCCEEDED(rc)) rc = splCryptoGenerateAesKey(kek, wrapped + 16, key + 16);
    splCryptoExit();
    if (R_FAILED(rc)) return false;
    Aes128XtsContext ctx;
    aes128XtsContextCreate(&ctx, key, key + 16, encrypt);
    for (u32 i = 0; i < 6; i++) {
        aes128XtsContextResetSector(&ctx, i, true);
        if (encrypt) aes128XtsEncrypt(&ctx, h + 0x200 * i, h + 0x200 * i, 0x200);
        else aes128XtsDecrypt(&ctx, h + 0x200 * i, h + 0x200 * i, 0x200);
    }
    return true;
}

bool control_get(core::Bytes& original, core::Bytes& nacp, bool& changed, std::string& err) {
    err = tr_ui("Primero instala el juego desde Versiones.", "Install the game from Versions first.");
    Ncm ncm;
    Store s;
    NcmContentMetaKey k;
    NcmContentId now, own;
    if (!ncm.ok || !find(s, k)) return false;
    err = tr_ui("No se pudo leer el ícono instalado.", "The installed icon could not be read.");
    if (R_FAILED(ncmContentMetaDatabaseGetContentIdByType(&s.db, &now, &k, NcmContentType_Control)) || !original_control(s, k, own)) return false;
    changed = !same(now, own);
    if (changed) {
        if (!load_saved(own, original)) {
            err = tr_ui("Falta el ícono original, que estaba guardado en switch/gondog/portada. Instala otra vez la versión y se arregla.", "The original icon saved in switch/gondog/portada is missing. Install the version again to fix it.");
            return false;
        }
    } else {
        if (!read_control(s, own, original)) return false;
        core::Bytes b;
        if (!load_saved(own, b) && !core::write_file(saved_control(own), original)) { err = tr_ui("No se pudo escribir en la SD.", "Could not write to the SD card."); return false; }
    }
    char path[FS_MAX_PATH] = {0};
    FsFileSystem fs;
    if (R_FAILED(ncmContentStorageGetPath(&s.cs, path, sizeof(path), &now)) ||
        R_FAILED(fsOpenFileSystemWithId(&fs, core::kTitleId, FsFileSystemType_ContentControl, path, FsContentAttributes_All)))
        return false;
    FsFile f;
    u64 got = 0;
    nacp.assign(0x4000, 0);
    char name[FS_MAX_PATH] = "/control.nacp";
    if (R_SUCCEEDED(fsFsOpenFile(&fs, name, FsOpenMode_Read, &f))) {
        if (R_FAILED(fsFileRead(&f, 0, nacp.data(), nacp.size(), FsReadOption_None, &got))) got = 0;
        fsFileClose(&f);
    }
    fsFsClose(&fs);
    if (got != nacp.size()) return false;
    err.clear();
    return true;
}

bool control_put(const core::Bytes& nca, std::string& err) {
    Result rc = 0;
    const char* stage = "ncm";
    auto step = [&](const char* n, Result r) { stage = n; rc = r; return R_SUCCEEDED(r); };
    Ncm ncm;
    Store s;
    NcmContentMetaKey k;
    NcmContentId now;
    const NcmContentId id = from_hex(core::sha_hex(nca.data(), nca.size()));
    bool ok = false, has = false, added = false;
    do {
        if (!ncm.ok || !find(s, k)) break;
        if (!step("base", ncmContentMetaDatabaseGetContentIdByType(&s.db, &now, &k, NcmContentType_Control))) break;
        if (same(now, id)) return true;
        u64 n = 0;
        if (!step("base", ncmContentMetaDatabaseGetSize(&s.db, &n, &k))) break;
        std::vector<u8> old(n);
        if (!step("base", ncmContentMetaDatabaseGet(&s.db, &k, &n, old.data(), n))) break;
        std::vector<u8> rec = old;
        NcmContentMetaHeader h;
        if (rec.size() < sizeof(h)) break;
        memcpy(&h, &rec[0], sizeof(h));
        bool found = false;
        for (u16 i = 0; i < h.content_count; i++) {
            const size_t at = sizeof(h) + h.extended_header_size + i * sizeof(NcmContentInfo);
            NcmContentInfo c;
            if (at + sizeof(c) > rec.size()) break;
            memcpy(&c, &rec[at], sizeof(c));
            if (c.content_type != NcmContentType_Control) continue;
            c.content_id = id;
            ncmU64ToContentInfoSize(nca.size(), &c);
            memcpy(&rec[at], &c, sizeof(c));
            found = true;
        }
        stage = tr_ui("datos", "data");
        if (!found) break;
        if (!step(tr_ui("contenido", "content"), ncmContentStorageHas(&s.cs, &has, &id))) break;
        if (!has) {
            NcmPlaceHolderId ph;
            if (!step(tr_ui("contenido", "content"), ncmContentStorageGeneratePlaceHolderId(&s.cs, &ph))) break;
            if (!step(tr_ui("espacio", "storage"), ncmContentStorageCreatePlaceHolder(&s.cs, &id, &ph, nca.size()))) break;
            if (!step(tr_ui("escritura", "write"), ncmContentStorageWritePlaceHolder(&s.cs, &ph, 0, nca.data(), nca.size())) ||
                !step(tr_ui("registro", "registration"), ncmContentStorageRegister(&s.cs, &id, &ph))) {
                ncmContentStorageDeletePlaceHolder(&s.cs, &ph);
                break;
            }
            added = true;
        }
        if (!step("base", ncmContentMetaDatabaseSet(&s.db, &k, rec.data(), rec.size()))) break;
        if (!step("base", ncmContentMetaDatabaseCommit(&s.db))) {
            const Result keep = rc;
            ncmContentMetaDatabaseSet(&s.db, &k, old.data(), old.size());
            if (R_FAILED(ncmContentMetaDatabaseCommit(&s.db))) added = false; // sin saber cuál quedó: no borrar nada
            rc = keep;
            break;
        }
        ok = true;
        ncmContentStorageDelete(&s.cs, &now); // el original está guardado en la SD; el otro era una portada
    } while (false);
    if (!ok) {
        if (added) ncmContentStorageDelete(&s.cs, &id);
        char b[120];
        snprintf(b, sizeof(b), tr_ui("No se pudo poner (%s, %08X). Quedó como estaba.", "Could not set it (%s, %08X). Nothing changed."), stage, rc);
        err = b;
        return false;
    }
    // El HOME guarda los íconos aparte: que lo lea otra vez.
    if (R_SUCCEEDED(nsInitialize())) {
        Service man;
        if (R_SUCCEEDED(nsGetApplicationManagerInterface(&man))) {
            u64 title = core::kTitleId;
            rc = serviceDispatchIn(&man, 404, title); // InvalidateApplicationControlCache
            char t[64];
            snprintf(t, sizeof(t), "portada puesta, HOME %08X", rc);
            core::trace(t);
            serviceClose(&man);
        }
        nsExit();
    }
    if (running() != Self) push_home(k, s.id, false);
    return true;
}

void begin_work() {
    appletLockExit();
    appletSetAutoSleepDisabled(true);
}
void end_work() {
    appletSetAutoSleepDisabled(false);
    appletUnlockExit();
}
} // namespace title
#endif
