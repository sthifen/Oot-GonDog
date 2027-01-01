#include "language.hpp"
#include "net.hpp"

#include "platform.hpp"

#ifdef GD_PC
#include <curl/curl.h>
#include "../pc/pc.hpp"
#define GD_CURL 1
#elif defined(__SWITCH__)
#include <arpa/inet.h>
#include <curl/curl.h>
#include <switch.h>
#define GD_CURL 1
#else
#include <cstdio>
#endif

#include <algorithm>
#include <memory>
#include <cstdlib>
#include <thread>
#include <cctype>
#include <cstring>

namespace {
// Una descarga en marcha. beat sube mientras curl sigue vivo; got es lo que va.
struct Live {
    std::atomic<bool> cancel{false};
    std::atomic<unsigned> beat{0};
    std::atomic<uint64_t> got{0};
    std::vector<uint8_t> body;
};
} // namespace

#ifdef GD_CURL
static const char* kUserAgent = "GonDog/1.0";

#ifdef GD_PC
void net_init() { curl_global_init(CURL_GLOBAL_DEFAULT); }
void net_exit() { curl_global_cleanup(); }
std::string local_ip() { return ""; }
#else
void net_init() {
    socketInitializeDefault();
    nifmInitialize(NifmServiceType_User);
    curl_global_init(CURL_GLOBAL_DEFAULT);
}

void net_exit() {
    curl_global_cleanup();
    nifmExit();
    socketExit();
}

std::string local_ip() {
    u32 ip = 0;
    if (R_FAILED(nifmGetCurrentIpAddress(&ip)) || ip == 0) return "";
    struct in_addr a;
    a.s_addr = ip;
    return inet_ntoa(a);
}
#endif

static size_t write_body(char* p, size_t s, size_t n, void* ud) {
    auto* l = (Live*)ud;
    l->body.insert(l->body.end(), (uint8_t*)p, (uint8_t*)p + s * n);
    l->got = l->body.size();
    if (l->body.size() > 48u * 1024 * 1024) return 0; // límite de seguridad
    return s * n;
}

static int progress_cb(void* ud, curl_off_t, curl_off_t, curl_off_t, curl_off_t) {
    auto* l = (Live*)ud;
    l->beat++;
    return l->cancel ? 1 : 0;
}

static HttpResult http_req(const std::string& real, const std::string* post, Live& live, long timeout_s, long first) {
    std::string url = real;
    long proto = CURLPROTO_HTTPS;
#ifdef GD_PC
    if (const char* e = getenv("GONDOG_GITHUB")) { // para probar una versión antes de publicarla, con un servidor de esta PC
        if (!url.compare(0, 19, "https://github.com/")) url = e + url.substr(19);
        if (!url.compare(0, 17, "http://127.0.0.1:")) proto = CURLPROTO_HTTP;
    }
#endif
    HttpResult r;
    CURL* c = curl_easy_init();
    if (!c) { r.error = tr_ui("No se pudo iniciar la conexión.", "Could not connect to the server."); return r; }
    curl_easy_setopt(c, CURLOPT_URL, url.c_str());
    struct curl_slist* hdr = nullptr;
    if (post) {
        hdr = curl_slist_append(hdr, "Content-Type: application/json");
        curl_easy_setopt(c, CURLOPT_HTTPHEADER, hdr);
        curl_easy_setopt(c, CURLOPT_POSTFIELDS, post->c_str());
        curl_easy_setopt(c, CURLOPT_POSTFIELDSIZE, (long)post->size());
    }
    curl_easy_setopt(c, CURLOPT_PROTOCOLS, proto);
    curl_easy_setopt(c, CURLOPT_REDIR_PROTOCOLS, proto);
    curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(c, CURLOPT_MAXREDIRS, 8L);
    curl_easy_setopt(c, CURLOPT_USERAGENT, kUserAgent);
#ifdef GD_PC
    static std::vector<uint8_t> ca = gdpc::recurso("cacert.pem");
    curl_blob cb = {ca.data(), ca.size(), CURL_BLOB_NOCOPY};
#ifdef _WIN32
    curl_easy_setopt(c, CURLOPT_SSL_OPTIONS, (long)CURLSSLOPT_REVOKE_BEST_EFFORT); // con los certificados de Windows
#else
    curl_easy_setopt(c, CURLOPT_CAINFO_BLOB, &cb);
#endif
#else
    curl_easy_setopt(c, CURLOPT_CAINFO, "romfs:/cacert.pem");
#endif
    curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, 10L);
    curl_easy_setopt(c, CURLOPT_TIMEOUT, timeout_s);
    curl_easy_setopt(c, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(c, CURLOPT_LOW_SPEED_LIMIT, 1L); // conectado pero sin recibir nada
    curl_easy_setopt(c, CURLOPT_LOW_SPEED_TIME, 15L);
    const std::string range = "0-" + std::to_string(first - 1);
    if (first) curl_easy_setopt(c, CURLOPT_RANGE, range.c_str());
    else curl_easy_setopt(c, CURLOPT_ACCEPT_ENCODING, "");
    curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, write_body);
    curl_easy_setopt(c, CURLOPT_WRITEDATA, &live);
    curl_easy_setopt(c, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(c, CURLOPT_XFERINFOFUNCTION, progress_cb);
    curl_easy_setopt(c, CURLOPT_XFERINFODATA, &live);
    CURLcode rc = curl_easy_perform(c);
#if defined(GD_PC) && defined(_WIN32)
    if (rc == CURLE_PEER_FAILED_VERIFICATION) { // un Windows con los suyos viejos: con los nuestros
        curl_easy_setopt(c, CURLOPT_CAINFO_BLOB, &cb);
        live.body.clear();
        rc = curl_easy_perform(c);
    }
#endif
    r.body = std::move(live.body);
    curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &r.status);
    char* ct = nullptr;
    curl_easy_getinfo(c, CURLINFO_CONTENT_TYPE, &ct);
    if (ct) r.content_type = ct;
    char* eu = nullptr;
    curl_easy_getinfo(c, CURLINFO_EFFECTIVE_URL, &eu);
    if (eu) r.final_url = eu;
    curl_easy_cleanup(c);
    if (hdr) curl_slist_free_all(hdr);
    if (rc == CURLE_ABORTED_BY_CALLBACK) { r.error = tr_ui("Cancelado.", "Canceled."); return r; }
    if (rc != CURLE_OK) {
        r.error = std::string(tr_ui("Error de conexión: ", "Connection failed. ")) + curl_easy_strerror(rc);
        return r;
    }
    if (r.status >= 400) {
        r.error = tr_ui("El servidor respondió con el error ", "The server returned error ") + std::to_string(r.status) + ".";
        return r;
    }
    r.ok = true;
    return r;
}

#else
// PC: se usa el programa curl del sistema (solo para pruebas).
void net_init() {}
void net_exit() {}
std::string local_ip() { const char* e = getenv("GONDOG_IP"); return e ? e : "192.168.1.50"; }
static HttpResult http_req(const std::string& real, const std::string* post, Live& live, long timeout_s, long first) {
    std::string url = real; // para probar una versión antes de publicarla: otro servidor en lugar de github.com
    if (const char* e = getenv("GONDOG_GITHUB")) if (!url.compare(0, 19, "https://github.com/")) url = e + url.substr(19);
    HttpResult r;
    std::string extra;
    if (post) {
        FILE* t = fopen("/tmp/gondog_post.json", "wb");
        if (t) { fwrite(post->data(), 1, post->size(), t); fclose(t); }
        extra = " -X POST -H 'Content-Type: application/json' --data-binary @/tmp/gondog_post.json";
    }
    if (first) extra += " -r 0-" + std::to_string(first - 1);
    std::string cmd = "curl -sL --max-time " + std::to_string(timeout_s) + extra + " -o - -w '\\n%{http_code} %{content_type}' '" + url + "'";
    FILE* f = popen(cmd.c_str(), "r");
    if (!f) { r.error = tr_ui("sin curl", "curl is unavailable"); return r; }
    char b[65536];
    size_t n;
    while ((n = fread(b, 1, sizeof(b), f)) > 0) r.body.insert(r.body.end(), b, b + n), live.beat++, live.got = r.body.size();
    pclose(f);
    // Última línea: código y tipo
    auto it = std::find(r.body.rbegin(), r.body.rend(), (uint8_t)'\n');
    if (it == r.body.rend()) { r.error = tr_ui("respuesta vacía", "The server returned an empty response."); return r; }
    size_t pos = r.body.rend() - it - 1;
    std::string tail(r.body.begin() + pos + 1, r.body.end());
    r.body.resize(pos);
    r.status = atol(tail.c_str());
    size_t sp = tail.find(' ');
    if (sp != std::string::npos) r.content_type = tail.substr(sp + 1);
    r.final_url = url;
    if (r.status >= 400 || r.status == 0) { r.error = "Error " + std::to_string(r.status); return r; }
    r.ok = true;
    return r;
}
#endif


// curl puede quedarse dentro de la consola (al buscar el servidor) sin atender ni su límite ni la cancelación.
// Por eso corre en otro hilo: si deja de dar señales, se abandona y la app sigue.
static std::atomic<int> g_abandoned{0};
bool net_stuck() { return g_abandoned > 0; }

HttpResult http_get(const std::string& url, const std::atomic<bool>* cancel, long timeout_s, long first, const std::function<void(uint64_t)>& got) {
    struct Job {
        std::string url;
        Live live;
        std::atomic<int> state{0}; // 0 en marcha, 1 lista, 2 abandonada
        HttpResult r;
    };
    auto j = std::make_shared<Job>();
    j->url = url;
    std::thread th([j, timeout_s, first] {
        HttpResult r = http_req(j->url, nullptr, j->live, timeout_s, first);
        int running = 0;
        j->r = std::move(r);
        if (!j->state.compare_exchange_strong(running, 1)) g_abandoned--; // ya nadie la espera
    });
    HttpResult out;
    const unsigned start = j->live.beat;
    unsigned beat = start;
    int quiet = 0, after_cancel = 0; // en pasos de 20 ms
    while (j->state == 0) {
        plat::sleep_ms(20);
        if (got) got(j->live.got);
        unsigned b = j->live.beat;
        quiet = b == beat ? quiet + 1 : 0;
        beat = b;
        if (cancel && *cancel) j->live.cancel = true, after_cancel++;
        bool give_up = after_cancel > 50;
        // Sin ninguna señal todavía: sigue buscando el servidor, y eso tarda un segundo o no llega nunca.
        if (!give_up && quiet < (b == start ? 8 : 15) * 50) continue;
        int running = 0;
        g_abandoned++;
        if (!j->state.compare_exchange_strong(running, 2)) { g_abandoned--; break; } // terminó justo ahora
        new std::thread(std::move(th)); // en la Switch no existe detach(): lanza una excepción y la app se cierra sola
        out.error = give_up ? tr_ui("Cancelado.", "Canceled.") : tr_ui("La red de la consola no responde. Revisa el Wi-Fi.", "Your Switch is offline. Check the Wi-Fi connection and try again.");
        return out;
    }
    th.join();
    return std::move(j->r);
}
