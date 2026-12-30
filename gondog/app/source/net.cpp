#include "language.hpp"
#include "net.hpp"

#include "platform.hpp"

#include <arpa/inet.h>
#ifdef __SWITCH__
#include <curl/curl.h>
#include <switch.h>
#else
#include <cstdio>
#endif

#include <algorithm>
#include <memory>
#include <thread>
#include <cctype>
#include <cstring>



#ifdef __SWITCH__
static const char* kUserAgent = "GonDog/1.0";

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

static std::atomic<unsigned> g_beat{0}; // sube mientras curl sigue vivo

static size_t write_body(char* p, size_t s, size_t n, void* ud) {
    auto* v = (std::vector<uint8_t>*)ud;
    v->insert(v->end(), (uint8_t*)p, (uint8_t*)p + s * n);
    if (v->size() > 48u * 1024 * 1024) return 0; // límite de seguridad
    return s * n;
}

static int progress_cb(void* ud, curl_off_t, curl_off_t, curl_off_t, curl_off_t) {
    g_beat++;
    auto* c = (const std::atomic<bool>*)ud;
    return (c && c->load()) ? 1 : 0;
}

static HttpResult http_req(const std::string& url, const std::string* post, const std::atomic<bool>* cancel,
                           long timeout_s, long first = 0) {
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
    curl_easy_setopt(c, CURLOPT_PROTOCOLS, (long)CURLPROTO_HTTPS);
    curl_easy_setopt(c, CURLOPT_REDIR_PROTOCOLS, (long)CURLPROTO_HTTPS);
    curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(c, CURLOPT_MAXREDIRS, 8L);
    curl_easy_setopt(c, CURLOPT_USERAGENT, kUserAgent);
    curl_easy_setopt(c, CURLOPT_CAINFO, "romfs:/cacert.pem");
    curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, 10L);
    curl_easy_setopt(c, CURLOPT_TIMEOUT, timeout_s);
    curl_easy_setopt(c, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(c, CURLOPT_LOW_SPEED_LIMIT, 1L); // conectado pero sin recibir nada
    curl_easy_setopt(c, CURLOPT_LOW_SPEED_TIME, 15L);
    const std::string range = "0-" + std::to_string(first - 1);
    if (first) curl_easy_setopt(c, CURLOPT_RANGE, range.c_str());
    else curl_easy_setopt(c, CURLOPT_ACCEPT_ENCODING, "");
    curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, write_body);
    curl_easy_setopt(c, CURLOPT_WRITEDATA, &r.body);
    curl_easy_setopt(c, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(c, CURLOPT_XFERINFOFUNCTION, progress_cb);
    curl_easy_setopt(c, CURLOPT_XFERINFODATA, (void*)cancel);
    CURLcode rc = curl_easy_perform(c);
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
static std::atomic<unsigned> g_beat{0};
// PC: se usa el programa curl del sistema (solo para pruebas).
void net_init() {}
void net_exit() {}
std::string local_ip() { const char* e = getenv("GONDOG_IP"); return e ? e : "192.168.1.50"; }
static HttpResult http_req(const std::string& url, const std::string* post, long timeout_s, long first) {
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
    while ((n = fread(b, 1, sizeof(b), f)) > 0) r.body.insert(r.body.end(), b, b + n), g_beat++;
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
static HttpResult http_req(const std::string& url, const std::string* post, const std::atomic<bool>*, long timeout_s, long first = 0) {
    return http_req(url, post, timeout_s, first);
}
#endif


// curl puede quedarse dentro de la consola (al buscar el servidor) sin atender ni su límite ni la cancelación.
// Por eso corre en otro hilo: si deja de dar señales, se abandona y la app sigue.
static std::atomic<int> g_abandoned{0};
bool net_stuck() { return g_abandoned > 0; }

HttpResult http_get(const std::string& url, const std::atomic<bool>* cancel, long timeout_s, long first) {
    struct Job {
        std::string url;
        std::atomic<bool> cancel{false};
        std::atomic<int> state{0}; // 0 en marcha, 1 lista, 2 abandonada
        HttpResult r;
    };
    auto j = std::make_shared<Job>();
    j->url = url;
    std::thread th([j, timeout_s, first] {
        HttpResult r = http_req(j->url, nullptr, &j->cancel, timeout_s, first);
        int running = 0;
        j->r = std::move(r);
        if (!j->state.compare_exchange_strong(running, 1)) g_abandoned--; // ya nadie la espera
    });
    HttpResult out;
    unsigned beat = g_beat;
    int quiet = 0, after_cancel = 0; // en pasos de 20 ms
    while (j->state == 0) {
        plat::sleep_ms(20);
        unsigned b = g_beat;
        quiet = b == beat ? quiet + 1 : 0;
        beat = b;
        if (cancel && *cancel) j->cancel = true, after_cancel++;
        bool give_up = after_cancel > 50;
        if (!give_up && quiet < 15 * 50) continue;
        int running = 0;
        g_abandoned++;
        if (!j->state.compare_exchange_strong(running, 2)) { g_abandoned--; break; } // terminó justo ahora
        th.detach();
        out.error = give_up ? tr_ui("Cancelado.", "Canceled.") : tr_ui("La red de la consola no responde. Revisa el Wi-Fi.", "Your Switch is offline. Check the Wi-Fi connection and try again.");
        return out;
    }
    th.join();
    return std::move(j->r);
}
