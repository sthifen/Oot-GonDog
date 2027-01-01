// La Switch en DBI («Run MTP responder»), desde Windows: se habla con ella como con un celular (WPD).
#ifdef _WIN32
#include <initguid.h>
#include <windows.h>
#include <objidl.h>
#include <propsys.h>
#include <portabledevice.h>
#include <portabledeviceapi.h>
#include <portabledevicetypes.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <map>

#include "remoto.hpp"

namespace remoto {
namespace {
template <class T> struct P { // un objeto de Windows que se suelta solo
    T* p = nullptr;
    P() {}
    P(const P& o) : p(o.p) { if (p) p->AddRef(); }
    P& operator=(const P& o) { if (o.p) o.p->AddRef(); suelta(); p = o.p; return *this; }
    ~P() { suelta(); }
    void suelta() { if (p) p->Release(); p = nullptr; }
    T** out() { suelta(); return &p; }
    void** vout() { suelta(); return (void**)&p; }
    T* operator->() const { return p; }
    explicit operator bool() const { return p; }
};
struct Hilo { Hilo() { CoInitializeEx(nullptr, COINIT_MULTITHREADED); } }; // no se cierra: el hilo ya se acaba solo
void com() { static thread_local Hilo h; (void)h; }
std::wstring w(const std::string& s) {
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring o(n, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), o.data(), n);
    return o;
}
std::string u(const wchar_t* s) {
    if (!s) return "";
    const int n = WideCharToMultiByte(CP_UTF8, 0, s, -1, nullptr, 0, nullptr, nullptr);
    std::string o(std::max(0, n - 1), 0);
    if (n > 1) WideCharToMultiByte(CP_UTF8, 0, s, -1, o.data(), n, nullptr, nullptr);
    return o;
}
std::string bajo(std::string s) { for (auto& c : s) c = tolower((unsigned char)c); return s; }
bool acaba(const std::string& n, const char* q) { const size_t k = strlen(q); return n.size() >= k && !n.compare(n.size() - k, k, q); }

struct Ob { std::wstring id; uint64_t size = 0; bool dir = false; std::string name; };
struct Dbi : Consola {
    P<IPortableDevice> d;
    P<IPortableDeviceContent> c;
    P<IPortableDeviceProperties> pr;
    P<IPortableDeviceResources> rs;
    P<IPortableDeviceKeyCollection> ks;
    std::wstring sd, sdi, ins; // los almacenes
    std::map<std::string, std::vector<Ob>> vista; // lo que hay en cada carpeta, por su id
    // Un archivo abierto para leer.
    P<IStream> ab;
    std::wstring ab_id;
    uint64_t ab_en = 0;
    bool salta = true; // deja moverse dentro del archivo

    ~Dbi() override { com(); ab.suelta(); if (d) d->Close(); }
    bool abre(const wchar_t* pnp) {
        com();
        id = u(pnp);
        P<IPortableDeviceValues> v;
        if (FAILED(CoCreateInstance(CLSID_PortableDeviceValues, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(v.out())))) return false;
        v->SetStringValue(WPD_CLIENT_NAME, L"GonDog");
        v->SetUnsignedIntegerValue(WPD_CLIENT_MAJOR_VERSION, 1);
        v->SetUnsignedIntegerValue(WPD_CLIENT_MINOR_VERSION, 0);
        v->SetUnsignedIntegerValue(WPD_CLIENT_REVISION, 0);
        v->SetUnsignedIntegerValue(WPD_CLIENT_SECURITY_QUALITY_OF_SERVICE, SECURITY_IMPERSONATION);
        if (FAILED(CoCreateInstance(CLSID_PortableDeviceFTM, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(d.out())))) return false;
        if (FAILED(d->Open(pnp, v.p))) { d.suelta(); return false; }
        if (FAILED(d->Content(c.out())) || FAILED(c->Properties(pr.out())) || FAILED(c->Transfer(rs.out()))) return false;
        if (FAILED(CoCreateInstance(CLSID_PortableDeviceKeyCollection, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(ks.out())))) return false;
        ks->Add(WPD_OBJECT_NAME);
        ks->Add(WPD_OBJECT_ORIGINAL_FILE_NAME);
        ks->Add(WPD_OBJECT_SIZE);
        ks->Add(WPD_OBJECT_CONTENT_TYPE);
        std::vector<Ob> v0;
        if (!hijos(WPD_DEVICE_OBJECT_ID, v0)) return false;
        for (auto& o : v0) {
            if (acaba(o.name, "SD Card install")) sdi = o.id;
            else if (acaba(o.name, "Installed games")) ins = o.id;
            else if (acaba(o.name, "SD Card")) sd = o.id;
        }
        return !sd.empty();
    }
    bool mira(const std::wstring& i, Ob& o) {
        P<IPortableDeviceValues> v;
        if (FAILED(pr->GetValues(i.c_str(), ks.p, v.out())) || !v) return false;
        o.id = i;
        LPWSTR s = nullptr;
        if (SUCCEEDED(v->GetStringValue(WPD_OBJECT_ORIGINAL_FILE_NAME, &s)) && s) { o.name = u(s); CoTaskMemFree(s); }
        s = nullptr;
        if (o.name.empty() && SUCCEEDED(v->GetStringValue(WPD_OBJECT_NAME, &s)) && s) { o.name = u(s); CoTaskMemFree(s); }
        ULONGLONG n = 0;
        if (SUCCEEDED(v->GetUnsignedLargeIntegerValue(WPD_OBJECT_SIZE, &n))) o.size = n;
        GUID t;
        o.dir = SUCCEEDED(v->GetGuidValue(WPD_OBJECT_CONTENT_TYPE, &t)) && (IsEqualGUID(t, WPD_CONTENT_TYPE_FOLDER) || IsEqualGUID(t, WPD_CONTENT_TYPE_FUNCTIONAL_OBJECT));
        if (o.dir) o.size = 0;
        return !o.name.empty();
    }
    bool hijos(const std::wstring& de, std::vector<Ob>& v) {
        com();
        P<IEnumPortableDeviceObjectIDs> e;
        if (FAILED(c->EnumObjects(0, de.c_str(), nullptr, e.out()))) return false;
        for (HRESULT h = S_OK; h == S_OK;) {
            LPWSTR i[32] = {};
            DWORD n = 0;
            h = e->Next(32, i, &n);
            if (FAILED(h)) return false;
            for (DWORD k = 0; k < n; k++) {
                Ob o;
                if (mira(i[k], o)) v.push_back(o);
                CoTaskMemFree(i[k]);
            }
        }
        return true;
    }
    bool dentro(const std::wstring& de, std::vector<Ob>*& v, bool otra = false) {
        const std::string k = u(de.c_str());
        auto i = vista.find(k);
        if (i == vista.end() || otra) {
            std::vector<Ob> x;
            if (!hijos(de, x)) { vista.erase(k); return false; }
            i = vista.insert_or_assign(k, std::move(x)).first;
        }
        v = &i->second;
        return true;
    }
    // De ruta a objeto. Con «otra» se vuelve a preguntar a la consola por la última carpeta.
    bool halla(const std::string& p, Ob& o, bool otra = false) {
        o = {sd, 0, true, ""};
        for (size_t a = 0; a < p.size();) {
            const size_t z = std::min(p.find('/', a), p.size());
            const std::string n = bajo(p.substr(a, z - a));
            a = z + 1;
            if (n.empty()) continue;
            std::vector<Ob>* v;
            if (!dentro(o.id, v, otra && a > p.size())) return false;
            auto i = std::find_if(v->begin(), v->end(), [&](const Ob& x) { return bajo(x.name) == n; });
            if (i == v->end()) return false;
            o = *i;
        }
        return true;
    }
    static std::string madre(const std::string& p) { const size_t k = p.rfind('/'); return k == std::string::npos ? "" : p.substr(0, k); }
    static std::string nombre(const std::string& p) { return p.substr(p.rfind('/') + 1); }
    void olvida(const std::wstring& carpeta) { vista.erase(u(carpeta.c_str())); }
    void cierra() { ab.suelta(); ab_id.clear(); }

    bool viva() override {
        com();
        P<IPortableDeviceValues> v;
        return d && SUCCEEDED(pr->GetValues(sd.c_str(), ks.p, v.out()));
    }
    bool lista(const std::string& dir, std::vector<Ent>& v) override {
        Ob o;
        std::vector<Ob>* x;
        if (!halla(dir, o) || !dentro(o.id, x, true)) return false;
        for (auto& e : *x) v.push_back({e.name, e.size, e.dir});
        return true;
    }
    bool abre_lee(const std::wstring& i) {
        cierra();
        DWORD mejor = 0;
        if (FAILED(rs->GetStream(i.c_str(), WPD_RESOURCE_DEFAULT, STGM_READ, &mejor, ab.out()))) return false;
        ab_id = i;
        ab_en = 0;
        return true;
    }
    bool sigue(void* b, size_t n) {
        for (size_t t = 0; t < n;) {
            ULONG k = 0;
            const HRESULT h = ab->Read((char*)b + t, (ULONG)std::min<size_t>(n - t, 1u << 20), &k);
            if (FAILED(h) || !k) return false;
            t += k;
            ab_en += k;
        }
        return true;
    }
    bool lee_de(const std::wstring& i, uint64_t off, void* b, size_t n) {
        com();
        for (int vez = 0; vez < 2; vez++) {
            if ((!ab || ab_id != i) && !abre_lee(i)) return false;
            if (ab_en != off && salta) {
                LARGE_INTEGER a;
                ULARGE_INTEGER z = {};
                a.QuadPart = off;
                if (SUCCEEDED(ab->Seek(a, STREAM_SEEK_SET, &z)) && z.QuadPart == off) ab_en = off;
                else salta = false;
            }
            if (ab_en != off) { // no deja saltar: se vuelve al principio y se tira lo de en medio
                if (off < ab_en && !abre_lee(i)) return false;
                std::vector<char> t(1u << 20);
                bool ok = true;
                while (ok && ab_en < off) ok = sigue(t.data(), (size_t)std::min<uint64_t>(t.size(), off - ab_en));
                if (!ok) { cierra(); continue; }
            }
            if (sigue(b, n)) return true;
            cierra();
        }
        return false;
    }
    bool lee(const std::string& p, uint64_t off, void* b, size_t n) override { Ob o; return halla(p, o) && lee_de(o.id, off, b, n); }
    bool baja(const std::wstring& i, const std::string& l, uint64_t size, const Va& va) {
        com();
        if (!abre_lee(i)) return false;
        FILE* f = fopen(l.c_str(), "wb");
        if (!f) return false;
        std::vector<char> b(1u << 20);
        uint64_t van = 0;
        bool ok = true;
        while (ok && van < size) {
            const size_t n = (size_t)std::min<uint64_t>(b.size(), size - van);
            ok = sigue(b.data(), n) && fwrite(b.data(), 1, n, f) == n;
            van += n;
            ok = ok && (!va || va(van));
        }
        ok = !fclose(f) && ok;
        cierra();
        return ok;
    }
    bool trae(const std::string& p, const std::string& l, uint64_t size, const Va& va) override { Ob o; return halla(p, o) && o.size == size && baja(o.id, l, size, va); }
    bool sube(const std::string& l, const std::wstring& en, const std::string& nom, const Va& va) {
        com();
        cierra();
        FILE* f = fopen(l.c_str(), "rb");
        if (!f) return false;
        _fseeki64(f, 0, SEEK_END);
        const uint64_t size = _ftelli64(f);
        rewind(f);
        P<IPortableDeviceValues> v;
        P<IStream> s;
        DWORD mejor = 0;
        bool ok = SUCCEEDED(CoCreateInstance(CLSID_PortableDeviceValues, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(v.out())));
        if (ok) {
            const std::wstring n = w(nom);
            v->SetStringValue(WPD_OBJECT_PARENT_ID, en.c_str());
            v->SetUnsignedLargeIntegerValue(WPD_OBJECT_SIZE, size);
            v->SetStringValue(WPD_OBJECT_ORIGINAL_FILE_NAME, n.c_str());
            v->SetStringValue(WPD_OBJECT_NAME, n.c_str());
            v->SetGuidValue(WPD_OBJECT_CONTENT_TYPE, WPD_CONTENT_TYPE_GENERIC_FILE);
            v->SetGuidValue(WPD_OBJECT_FORMAT, WPD_OBJECT_FORMAT_UNSPECIFIED);
            ok = SUCCEEDED(c->CreateObjectWithPropertiesAndData(v.p, s.out(), &mejor, nullptr)) && s;
        }
        if (ok) {
            std::vector<char> b(std::max<size_t>(mejor ? mejor : 1u << 18, 1u << 18));
            uint64_t van = 0;
            for (size_t n; ok && (n = fread(b.data(), 1, b.size(), f)) > 0;) {
                for (size_t t = 0; ok && t < n;) { ULONG k = 0; ok = SUCCEEDED(s->Write(b.data() + t, (ULONG)(n - t), &k)) && k; t += k; }
                van += n;
                ok = ok && (!va || va(van));
            }
            ok = ok && van == size;
            if (ok) ok = SUCCEEDED(s->Commit(STGC_DEFAULT));
            else s->Revert();
        }
        fclose(f);
        olvida(en);
        return ok;
    }
    bool pone(const std::string& l, const std::string& p, uint64_t size, const Va& va) override {
        Ob m, o;
        if (!halla(madre(p), m)) return false;
        if (halla(p, o, true) && !borra_id(o.id, m.id)) return false;
        if (!sube(l, m.id, nombre(p), va)) return false;
        for (int i = 0; i < 10; i++) { // que esté, pese lo mismo y empiece igual
            if (halla(p, o, true) && o.size == size) {
                const size_t n = (size_t)std::min<uint64_t>(size, 256u << 10);
                std::vector<char> a(n), b(n);
                FILE* f = fopen(l.c_str(), "rb");
                const bool ok = f && fread(a.data(), 1, n, f) == n && (!n || lee_de(o.id, 0, b.data(), n)) && a == b;
                if (f) fclose(f);
                cierra();
                return ok;
            }
            Sleep(200);
        }
        return false;
    }
    bool borra_id(const std::wstring& i, const std::wstring& m) {
        com();
        cierra();
        P<IPortableDevicePropVariantCollection> v, r;
        if (FAILED(CoCreateInstance(CLSID_PortableDevicePropVariantCollection, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(v.out())))) return false;
        PROPVARIANT x;
        PropVariantInit(&x);
        x.vt = VT_LPWSTR;
        x.pwszVal = (LPWSTR)CoTaskMemAlloc((i.size() + 1) * sizeof(wchar_t));
        if (!x.pwszVal) return false;
        memcpy(x.pwszVal, i.c_str(), (i.size() + 1) * sizeof(wchar_t));
        v->Add(&x);
        PropVariantClear(&x);
        const HRESULT h = c->Delete(PORTABLE_DEVICE_DELETE_NO_RECURSION, v.p, r.out());
        olvida(m);
        return h == S_OK;
    }
    bool borra(const std::string& p) override {
        Ob m, o;
        if (!halla(madre(p), m)) return viva();
        if (!halla(p, o, true)) return viva(); // ya no estaba
        return borra_id(o.id, m.id) || (viva() && !halla(p, o, true));
    }
    bool carpeta(const std::string& p) override {
        Ob m, o;
        if (halla(p, o)) return o.dir;
        if (!halla(madre(p), m)) return false;
        com();
        P<IPortableDeviceValues> v;
        if (FAILED(CoCreateInstance(CLSID_PortableDeviceValues, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(v.out())))) return false;
        const std::wstring n = w(nombre(p));
        v->SetStringValue(WPD_OBJECT_PARENT_ID, m.id.c_str());
        v->SetStringValue(WPD_OBJECT_NAME, n.c_str());
        v->SetStringValue(WPD_OBJECT_ORIGINAL_FILE_NAME, n.c_str());
        v->SetGuidValue(WPD_OBJECT_CONTENT_TYPE, WPD_CONTENT_TYPE_FOLDER);
        v->SetGuidValue(WPD_OBJECT_FORMAT, WPD_OBJECT_FORMAT_PROPERTIES_ONLY);
        LPWSTR nuevo = nullptr;
        c->CreateObjectWithPropertiesOnly(v.p, &nuevo);
        if (nuevo) CoTaskMemFree(nuevo);
        olvida(m.id);
        return halla(p, o, true) && o.dir;
    }
    uint64_t libre() override {
        com();
        P<IPortableDeviceKeyCollection> k;
        P<IPortableDeviceValues> v;
        ULONGLONG n = 0;
        if (FAILED(CoCreateInstance(CLSID_PortableDeviceKeyCollection, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(k.out())))) return UINT64_MAX;
        k->Add(WPD_STORAGE_FREE_SPACE_IN_BYTES);
        if (FAILED(pr->GetValues(sd.c_str(), k.p, v.out())) || FAILED(v->GetUnsignedLargeIntegerValue(WPD_STORAGE_FREE_SPACE_IN_BYTES, &n)) || !n) return UINT64_MAX;
        return n;
    }
    std::wstring inst_id;
    bool instalado(std::string& p, uint64_t& size) override {
        p.clear();
        size = 0;
        std::vector<Ob> g;
        if (ins.empty() || !hijos(ins, g)) return false;
        auto z = [](const Ob& e) { return e.name.find("Zelda") != std::string::npos || e.name.find("Ocarina") != std::string::npos; };
        std::stable_sort(g.begin(), g.end(), [&](const Ob& a, const Ob& b) { return z(a) > z(b); });
        for (auto& e : g) {
            std::vector<Ob> h;
            if (!e.dir || !hijos(e.id, h)) continue;
            for (auto& x : h) {
                std::string t = x.name;
                for (auto& ch : t) ch = toupper((unsigned char)ch);
                if (x.dir || t.find("[01003B3F305EA000]") == std::string::npos) continue;
                p = u(x.id.c_str());
                size = x.size;
                return true;
            }
        }
        return true;
    }
    std::vector<char> ins_b; // DBI lo arma al vuelo: lo chico se lee entero de una vez
    std::string ins_p;
    bool lee_inst(const std::string& p, uint64_t off, void* b, size_t n, uint64_t size) override {
        if (size > (64u << 20)) return lee_de(w(p), off, b, n);
        if (ins_p != p || ins_b.size() != size) {
            ins_b.assign((size_t)size, 0);
            ins_p.clear();
            cierra();
            if (!lee_de(w(p), 0, ins_b.data(), ins_b.size())) return false;
            cierra();
            ins_p = p;
        }
        if (off + n > size) return false;
        memcpy(b, &ins_b[off], n);
        return true;
    }
    bool instala(const std::string& nsp, const Va& va) override {
        ins_p.clear();
        return !sdi.empty() && sube(nsp, sdi, nombre(nsp), va);
    }
};
} // namespace

std::unique_ptr<Consola> busca() {
    com();
    P<IPortableDeviceManager> m;
    if (FAILED(CoCreateInstance(CLSID_PortableDeviceManager, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(m.out())))) return nullptr;
    m->RefreshDeviceList();
    DWORD n = 0;
    if (FAILED(m->GetDevices(nullptr, &n)) || !n) return nullptr;
    std::vector<LPWSTR> v(n, nullptr);
    if (FAILED(m->GetDevices(v.data(), &n))) return nullptr;
    std::unique_ptr<Consola> r;
    for (DWORD i = 0; i < n && i < v.size(); i++) {
        if (!v[i]) continue;
        std::string t = bajo(u(v[i]));
        for (auto f : {&IPortableDeviceManager::GetDeviceFriendlyName, &IPortableDeviceManager::GetDeviceDescription, &IPortableDeviceManager::GetDeviceManufacturer}) {
            DWORD k = 0;
            if (FAILED((m.p->*f)(v[i], nullptr, &k)) || !k) continue;
            std::vector<wchar_t> b(k + 1, 0);
            if (SUCCEEDED((m.p->*f)(v[i], b.data(), &k))) t += " " + bajo(u(b.data()));
        }
        if (!r && (t.find("dbi") != std::string::npos || t.find("nintendo") != std::string::npos || t.find("switch") != std::string::npos || t.find("vid_057e") != std::string::npos)) {
            auto c = std::make_unique<Dbi>();
            if (c->abre(v[i])) r = std::move(c);
        }
        CoTaskMemFree(v[i]);
    }
    return r;
}
} // namespace remoto
#endif
