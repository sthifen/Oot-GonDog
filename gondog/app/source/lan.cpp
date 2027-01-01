#include "language.hpp"
#include "lan.hpp"

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/statvfs.h>
#include <unistd.h>
#ifdef __SWITCH__
#include <switch.h>
#else
#include <random>
#endif

#include <chrono>
#include <condition_variable>
#include <cstring>
#include <mutex>
#include <thread>

#include "cover.hpp"
#include "net.hpp"

namespace lan {
namespace {
using namespace std::chrono_literals;
constexpr int kPort = 8098;
const char* const kPage = R"HTML(<!doctype html><html lang="es"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>GonDog</title><style>
:root{color-scheme:light}
body{font:18px/1.45 system-ui,-apple-system,"Segoe UI",sans-serif;margin:0 auto;max-width:620px;padding:36px 20px;background:#2c1d11;color:#f3e2bb}
h1{font:700 32px "Palatino Linotype",Palatino,Georgia,serif;margin:0 0 18px;color:#f7cd60}p{margin:14px 0;color:#d3b987}
#z{border:3px double #62401f;border-radius:8px;padding:60px 20px;text-align:center;font-weight:600;font-size:21px;background:#dfc48f;color:#3a2110}
#z.on{background:#f7dc8c}label{display:inline-block;margin-top:18px;padding:12px 24px;border-radius:9px;border:2px solid #86541a;background:linear-gradient(#fbdc86,#f3c550);color:#3a2110;font-size:17px;cursor:pointer}
input{display:none}#m{font-size:21px;font-weight:600;color:#f3e2bb}
</style></head><body><h1>Texturas altas y suelo nítido</h1>
<div id="z"><span id="q"></span><br><label>O búscalos<input type="file" id="f" multiple></label></div>
<p id="m"></p><p>Están en tu PC, dentro de la carpeta <b>romfs.o2n-image</b> que copiaste a la SD cuando pusiste el juego. No sirven los de la SD: ya están comprimidos. <b>No los copies a la SD</b>: suéltalos solo aquí. No se cambia nada en tu PC.</p>
<script>
const at=location.pathname.replace(/\/$/,'')
const say=t=>{document.getElementById('m').textContent=t}
const sleep=t=>new Promise(r=>setTimeout(r,t))
const SIZES=[/*SIZES*/],NEED=[/*NEED*/],got={}
const list=v=>v.length<2?v.join(''):v.slice(0,-1).join(', ')+' y '+v[v.length-1]
const ask=v=>(v.length<2?'el archivo ':'los archivos ')+list(v)
async function serve(){
  const size=SIZES.reduce((a,b)=>a+b,0)
  // la Switch solo pide de los que hacen falta, y nunca a caballo entre dos
  const cut=(o,n)=>{let i=0;while(o>=SIZES[i])o-=SIZES[i++];return got[i].slice(o,o+n)}
  let id=0,body='',miss=0
  say('Enviando a la Switch… No cierres esta página.')
  for(;;){
    let t
    try{const r=await fetch(at+'/io?size='+size+'&id='+id,{method:'POST',body});if(!r.ok)throw 0;t=await r.text();miss=0}
    catch(e){id=0;body='';if(++miss>20)return say('Se perdió la conexión con la Switch.');await sleep(500);continue}
    if(t.startsWith('end '))return say(t.slice(4))
    if(t=='wait'){id=0;body='';continue}
    const[a,o,n]=t.split(' ').map(Number);id=a;body=cut(o,n)
  }
}
let busy=false
// files: File[]. Se pueden soltar juntos, de uno en uno, o la carpeta entera.
async function go(files){
  if(busy)return
  let odd=''
  for(const f of files){
    if(!/^\d+$/.test(f.name)||!NEED.includes(+f.name))continue
    if(f.size==SIZES[+f.name])got[+f.name]=f;else if(!got[+f.name])odd=f.name
  }
  const left=NEED.filter(n=>!got[n])
  if(left.length)return say(odd?'El '+odd+' no es el de tu juego: pesa distinto.':left.length<NEED.length?'Bien. Ahora suelta '+ask(left)+'.':'Esos no son. Hacen falta '+ask(left)+'.')
  busy=true;await serve();busy=false
}
async function walk(e,out,depth){
  if(e.isFile){if(/^\d+$/.test(e.name))out.push(await new Promise((a,b)=>e.file(a,b)));return}
  if(depth>7)return
  const r=e.createReader();for(;;){const l=await new Promise((a,b)=>r.readEntries(a,b));if(!l.length)break;for(const c of l)await walk(c,out,depth+1)}
}
if(typeof document!='undefined'){
  const z=document.getElementById('z')
  document.getElementById('q').innerHTML='Suelta aquí '+ask(NEED).replace(/\d+/g,'<b>$&</b>')
  addEventListener('dragover',e=>{e.preventDefault();z.className='on'});addEventListener('dragleave',()=>{z.className=''})
  addEventListener('drop',async e=>{e.preventDefault();z.className='';say('Buscando…');const l=[...e.dataTransfer.items].map(i=>i.webkitGetAsEntry()).filter(Boolean),out=[]
    try{for(const x of l)await walk(x,out,0)}catch(x){}
    go(out)})
  document.getElementById('f').onchange=e=>{const l=[...e.target.files];e.target.value='';go(l)}
}
</script></body></html>)HTML";
const char* const kPageEn = R"HTML(<!doctype html><html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>GonDog</title><style>
:root{color-scheme:light}
body{font:18px/1.45 system-ui,-apple-system,"Segoe UI",sans-serif;margin:0 auto;max-width:620px;padding:36px 20px;background:#2c1d11;color:#f3e2bb}
h1{font:700 32px "Palatino Linotype",Palatino,Georgia,serif;margin:0 0 18px;color:#f7cd60}p{margin:14px 0;color:#d3b987}
#z{border:3px double #62401f;border-radius:8px;padding:60px 20px;text-align:center;font-weight:600;font-size:21px;background:#dfc48f;color:#3a2110}
#z.on{background:#f7dc8c}label{display:inline-block;margin-top:18px;padding:12px 24px;border-radius:9px;border:2px solid #86541a;background:linear-gradient(#fbdc86,#f3c550);color:#3a2110;font-size:17px;cursor:pointer}
input{display:none}#m{font-size:21px;font-weight:600;color:#f3e2bb}
</style></head><body><h1>Restore missing extras</h1>
<div id="z"><span id="q"></span><br><label>Browse files<input type="file" id="f" multiple></label></div>
<p id="m"></p><p>Choose the original files from the <b>romfs.o2n-image</b> folder on your computer. You can add them one at a time or together. This page only reads the files. <b>Do not copy them to your SD card.</b> Mixing original and compressed files will prevent Zelda from starting.</p>
<script>
const at=location.pathname.replace(/\/$/,'')
const say=t=>{document.getElementById('m').textContent=t}
const sleep=t=>new Promise(r=>setTimeout(r,t))
const SIZES=[/*SIZES*/],NEED=[/*NEED*/],got={}
const list=v=>v.length<2?v.join(''):v.slice(0,-1).join(', ')+' and '+v[v.length-1]
const ask=v=>(v.length<2?'file ':'files ')+list(v)
async function serve(){
  const size=SIZES.reduce((a,b)=>a+b,0)
  // la Switch solo pide de los que hacen falta, y nunca a caballo entre dos
  const cut=(o,n)=>{let i=0;while(o>=SIZES[i])o-=SIZES[i++];return got[i].slice(o,o+n)}
  let id=0,body='',miss=0
  say('Sending files to your Switch… Keep this page open.')
  for(;;){
    let t
    try{const r=await fetch(at+'/io?size='+size+'&id='+id,{method:'POST',body});if(!r.ok)throw 0;t=await r.text();miss=0}
    catch(e){id=0;body='';if(++miss>20)return say('Connection lost. Open the address on your Switch again.');await sleep(500);continue}
    if(t.startsWith('end '))return say(t.slice(4))
    if(t=='wait'){id=0;body='';continue}
    const[a,o,n]=t.split(' ').map(Number);id=a;body=cut(o,n)
  }
}
let busy=false
// files: File[]. Se pueden soltar juntos, de uno en uno, o la carpeta entera.
async function go(files){
  if(busy)return
  let odd=''
  for(const f of files){
    if(!/^\d+$/.test(f.name)||!NEED.includes(+f.name))continue
    if(f.size==SIZES[+f.name])got[+f.name]=f;else if(!got[+f.name])odd=f.name
  }
  const left=NEED.filter(n=>!got[n])
  if(left.length)return say(odd?'File '+odd+' doesn’t match your copy of Zelda. Check the file size.':left.length<NEED.length?'Next, add '+ask(left)+'.':'Select '+ask(left)+'.')
  busy=true;await serve();busy=false
}
async function walk(e,out,depth){
  if(e.isFile){if(/^\d+$/.test(e.name))out.push(await new Promise((a,b)=>e.file(a,b)));return}
  if(depth>7)return
  const r=e.createReader();for(;;){const l=await new Promise((a,b)=>r.readEntries(a,b));if(!l.length)break;for(const c of l)await walk(c,out,depth+1)}
}
if(typeof document!='undefined'){
  const z=document.getElementById('z')
  document.getElementById('q').innerHTML='Drop '+ask(NEED).replace(/\d+/g,'<b>$&</b>')+' here'
  addEventListener('dragover',e=>{e.preventDefault();z.className='on'});addEventListener('dragleave',()=>{z.className=''})
  addEventListener('drop',async e=>{e.preventDefault();z.className='';say('Checking files…');const l=[...e.dataTransfer.items].map(i=>i.webkitGetAsEntry()).filter(Boolean),out=[]
    try{for(const x of l)await walk(x,out,0)}catch(x){}
    go(out)})
  document.getElementById('f').onchange=e=>{const l=[...e.target.files];e.target.value='';go(l)}
}
</script></body></html>)HTML";

std::string fill_in(std::string page, const char* mark, const std::string& s) {
    size_t p = page.find(mark);
    return p == std::string::npos ? page : page.replace(p, strlen(mark), s);
}

// Los trozos con texturas de Tex/ y el que guarda la tabla de archivos: lo que comprimir cambia y aquí se usa.
std::vector<bool> needed(const diet::Opened& sd) {
    std::vector<bool> v(sd.parts.size());
    auto mark = [&](uint64_t o, uint64_t n) {
        for (size_t i = 0; i < v.size() && n; o -= std::min(o, sd.parts[i]), i++)
            if (o < sd.parts[i]) {
                v[i] = true;
                uint64_t m = std::min(n, sd.parts[i] - o);
                n -= m;
                o += m;
            }
    };
    auto u32 = [](const core::Bytes& b, size_t o) { uint32_t x; memcpy(&x, &b[o], 4); return x; };
    auto u64 = [](const core::Bytes& b, size_t o) { uint64_t x; memcpy(&x, &b[o], 8); return x; };
    auto get = [&](uint64_t o, uint64_t n) {
        core::Bytes b;
        if (!n || n > (64u << 20) || o > sd.io->size || n > sd.io->size - o) return b;
        b.resize(n);
        if (sd.io->read(sd.io->ctx, o, b.data(), n)) b.clear();
        return b;
    };
    core::Bytes h = get(0, 0x50);
    if (h.empty() || u64(h, 0) != 0x50) return {};
    core::Bytes dt = get(u64(h, 0x18), u64(h, 0x20)), ft = get(u64(h, 0x38), u64(h, 0x40));
    uint64_t tex = 0;
    for (uint64_t e = 0; e + 0x18 <= dt.size();) {
        uint32_t n = u32(dt, e + 0x14);
        if (n > dt.size() - e - 0x18) return {};
        if (e && !u32(dt, e) && n == 3 && !memcmp(&dt[e + 0x18], "Tex", 3)) tex = e;
        e += 0x18 + ((n + 3ull) & ~3ull);
    }
    if (!tex) return {};
    mark(u64(h, 0x38), u64(h, 0x40));
    for (uint64_t e = 0; e + 0x20 <= ft.size();) {
        if (u32(ft, e) == tex) mark(u64(h, 0x48) + u64(ft, e + 8), u64(ft, e + 0x10));
        e += 0x20 + ((u32(ft, e + 0x1C) + 3ull) & ~3ull);
    }
    return v;
}

// El estilo de las páginas: el mismo pergamino de la app.
#define GD_STYLE R"HTML(<meta name="viewport" content="width=device-width,initial-scale=1"><title>GonDog</title><style>
:root{color-scheme:light}*{box-sizing:border-box}
body{font:18px/1.45 system-ui,-apple-system,"Segoe UI",sans-serif;margin:0 auto;max-width:560px;padding:26px 18px;background:#2c1d11;color:#f3e2bb}
h1{font:700 30px "Palatino Linotype",Palatino,Georgia,serif;margin:0 0 14px;color:#f7cd60}p{margin:12px 0;color:#d3b987}
#z{border:3px double #62401f;border-radius:8px;padding:34px 18px;text-align:center;font-weight:600;font-size:20px;background:#dfc48f;color:#3a2110}#z.on{background:#f7dc8c}
label.b,button{display:inline-block;margin-top:14px;padding:13px 26px;border-radius:9px;border:2px solid #86541a;background:linear-gradient(#fbdc86,#f3c550);color:#3a2110;font:600 18px system-ui,sans-serif;cursor:pointer}
button:disabled{opacity:.5}input[type=file]{display:none}#m{font-size:20px;font-weight:600;color:#f3e2bb;min-height:29px}[hidden]{display:none!important}
input[type=text]{width:100%;padding:12px 14px;border-radius:8px;border:2px solid #86541a;background:#f6e6c2;color:#3a2110;font-size:19px}
</style></head><body>)HTML"
// Lo que se ve al abrir la dirección sin el número, o con uno que ya no es.
const char* const kDoor = R"HTML(<!doctype html><html lang="es"><head><meta charset="utf-8">)HTML" GD_STYLE R"HTML(<h1>GonDog</h1><p id="m">/*MSG*/</p>
<input type="text" id="n" inputmode="numeric" autocomplete="off" maxlength="4" autofocus style="font-size:44px;text-align:center;letter-spacing:14px">
<script>const n=document.getElementById('n');n.oninput=()=>{if(/^\d{4}$/.test(n.value))location.replace('/'+n.value)}</script></body></html>)HTML";

// Una página en la red de la casa, con una dirección corta.
struct Web {
    std::string path;
    int listener = -1;
    std::atomic<bool> run{true};
    std::thread th;
    virtual ~Web() {}
    virtual void handle(int s) = 0;
    void close_web() {
        run = false;
        if (th.joinable()) th.join();
        if (listener >= 0) close(listener);
        listener = -1;
    }
    bool send_all(int s, const char* p, size_t n) {
#ifdef MSG_NOSIGNAL
        const int flags = MSG_NOSIGNAL;
#else
        const int flags = 0;
#endif
        while (n && run) {
            ssize_t w = send(s, p, std::min(n, (size_t)65536), flags);
            if (w <= 0) return false;
            p += w;
            n -= w;
        }
        return !n;
    }
    void reply(int s, const std::string& body, const char* type = "text/plain; charset=utf-8", const char* code = "200 OK") {
        std::string h = std::string("HTTP/1.1 ") + code + "\r\nContent-Type: " + type + "\r\nContent-Length: " + std::to_string(body.size()) +
                        "\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n" + body;
        send_all(s, h.data(), h.size());
    }
    // Pide el número que sale en la Switch. Con uno equivocado espera, para que no se puedan ir probando.
    void door(int s, const std::string& url) {
        const bool tried = url.size() > 1 && url.find_first_not_of("0123456789", 1) == std::string::npos;
        if (url != "/" && !tried) { reply(s, tr_ui("No encontrado", "Not found"), "text/plain; charset=utf-8", "404 Not Found"); return; }
        if (tried) std::this_thread::sleep_for(700ms);
        std::string page = kDoor;
        const char* t = tried ? tr_ui("Ese no es el número de ahora. Escribe el que sale en la Switch.", "That isn’t the current number. Type the one shown on your Switch.")
                              : tr_ui("Escribe el número que sale en la Switch.", "Type the number shown on your Switch.");
        reply(s, page.replace(page.find("/*MSG*/"), 7, t), "text/html; charset=utf-8");
    }
    static uint64_t number(const std::string& q, const char* key) {
        size_t p = q.find(key);
        return p == std::string::npos ? 0 : strtoull(q.c_str() + p + strlen(key), nullptr, 10);
    }
    void loop() {
        while (run) {
            pollfd p = {listener, POLLIN, 0};
            if (poll(&p, 1, 200) <= 0) continue;
            int c = accept(listener, nullptr, nullptr);
            if (c < 0) { usleep(20000); continue; }
            fcntl(c, F_SETFL, fcntl(c, F_GETFL, 0) & ~O_NONBLOCK);
            timeval tv = {3, 0};
            setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
            setsockopt(c, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
            handle(c);
            shutdown(c, SHUT_WR);
            close(c);
        }
    }
    bool open_web(std::string& url, std::string& err) {
        std::string ip = local_ip();
        if (ip.empty()) { err = tr_ui("Conecta la Switch al Wi-Fi y prueba otra vez.", "Connect your Switch to Wi-Fi and try again."); return false; }
        uint32_t key;
#ifdef __SWITCH__
        randomGet(&key, sizeof(key));
#else
        key = std::random_device()();
        if (const char* e = getenv("GONDOG_CLAVE")) key = atoi(e);
#endif
        path = "/" + std::to_string(1000 + key % 9000); // corta: se escribe a mano
        listener = socket(AF_INET, SOCK_STREAM, 0);
        int one = 1;
        sockaddr_in a = {};
        a.sin_family = AF_INET;
        a.sin_port = htons(kPort);
        a.sin_addr.s_addr = INADDR_ANY;
        if (listener >= 0) setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
        if (listener < 0 || bind(listener, (sockaddr*)&a, sizeof(a)) || listen(listener, 4)) { err = tr_ui("No se pudo abrir la página en la red.", "GonDog couldn’t start the local web server."); return false; }
        fcntl(listener, F_SETFL, fcntl(listener, F_GETFL, 0) | O_NONBLOCK);
        th = std::thread([this] { loop(); });
        url = ip + ":" + std::to_string(kPort) + path;
        return true;
    }
    // Lee la cabecera. url: lo pedido; low: la cabecera en minúsculas; rest: lo que ya llegó del cuerpo.
    static bool request(int s, std::string& head, std::string& low, std::string& url, std::string& rest) {
        std::string q;
        char t[4096];
        size_t e;
        while ((e = q.find("\r\n\r\n")) == std::string::npos) {
            ssize_t r = q.size() < 16384 ? recv(s, t, sizeof(t), 0) : 0;
            if (r <= 0) return false;
            q.append(t, r);
        }
        low = head = q.substr(0, e);
        rest = q.substr(e + 4);
        url = head.substr(0, head.find("\r\n"));
        for (char& c : low) c = tolower((unsigned char)c);
        size_t a = url.find(' ');
        if (a == std::string::npos) return false;
        url = url.substr(a + 1, url.find(' ', a + 1) - a - 1);
        return true;
    }
    bool body(int s, const std::string& rest, core::Bytes& b, size_t len) {
        b.resize(len);
        size_t n = std::min(rest.size(), len);
        memcpy(b.data(), rest.data(), n);
        while (n < len && run) {
            ssize_t r = recv(s, b.data() + n, std::min(len - n, (size_t)262144), 0);
            if (r <= 0) return false; // se cortó: la página vuelve a preguntar
            n += r;
        }
        return n == len;
    }
};

struct Lan : Source, Web {
    std::shared_ptr<diet::Opened> sd; // la imagen de la SD
    std::vector<bool> need;
    std::string page;
    O2nDietIo own = {this, 0, rd, nullptr, nullptr};
    const std::atomic<bool>& stop;
    std::mutex mu;
    std::condition_variable cv;
    // Lo que se está pidiendo. Uno a la vez.
    uint64_t id = 0, off = 0, len = 0, size = 0;
    uint8_t* to = nullptr;
    bool bad = false;
    std::string end;

    explicit Lan(const std::atomic<bool>& s) : stop(s) { io = &own; }
    ~Lan() override {
        run = false;
        cv.notify_all();
        close_web();
    }
    bool ready() override {
        std::lock_guard<std::mutex> l(mu);
        return size != 0;
    }
    void finish(const std::string& msg) override {
        {
            std::lock_guard<std::mutex> l(mu);
            end = msg;
        }
        cv.notify_all();
        std::this_thread::sleep_for(2500ms); // que la página alcance a leerlo
    }
    // Cada trozo, de donde toque.
    static int rd(void* c, uint64_t o, void* b, size_t n) {
        Lan& s = *(Lan*)c;
        uint64_t base = 0;
        for (size_t i = 0; i < s.need.size() && n; base += s.sd->parts[i++]) {
            const uint64_t end = base + s.sd->parts[i];
            if (o >= end) continue;
            const size_t m = std::min<uint64_t>(n, end - o);
            if (s.need[i] ? s.remote(o, b, m) : s.sd->io->read(s.sd->io->ctx, o, b, m)) return 1;
            o += m;
            b = (uint8_t*)b + m;
            n -= m;
        }
        return n != 0;
    }
    int remote(uint64_t o, void* b, size_t n) {
        Lan& s = *this;
        std::unique_lock<std::mutex> l(s.mu);
        s.id++;
        s.off = o;
        s.len = n;
        s.to = (uint8_t*)b;
        s.bad = false;
        s.cv.notify_all();
        auto until = std::chrono::steady_clock::now() + 45s;
        while (s.to && !s.bad && !s.stop && std::chrono::steady_clock::now() < until) s.cv.wait_for(l, 200ms);
        bool ok = !s.to && !s.bad;
        s.to = nullptr;
        return !ok;
    }

    void handle(int s) override {
        std::string head, low, url, rest;
        if (!request(s, head, low, url, rest)) return;
        if (!head.compare(0, 4, "GET ")) {
            if (url == path || url == path + "/") reply(s, page, "text/html; charset=utf-8");
            else door(s, url);
            return;
        }
        if (head.compare(0, 5, "POST ") || url.compare(0, path.size() + 4, path + "/io?")) { reply(s, "No", "text/plain", "404 Not Found"); return; }
        const uint64_t from = number(url, "id="), size_in = number(low, "\r\ncontent-length:"), total = number(url, "size=");
        core::Bytes b;
        bool mine;
        {
            std::lock_guard<std::mutex> l(mu);
            mine = to && from == id && size_in == len;
        }
        if (mine ? !body(s, rest, b, size_in) : size_in != 0) return;
        std::unique_lock<std::mutex> l(mu);
        if (mine && to && from == id) {
            memcpy(to, b.data(), b.size());
            to = nullptr;
            cv.notify_all();
        }
        if (total != own.size) { l.unlock(); reply(s, tr_ui("end Esta página es de antes. Ábrela otra vez.", "end This link has expired. Open the address shown on your Switch.")); return; }
        size = total;
        const uint64_t last = to ? 0 : id;
        cv.wait_for(l, 1000ms, [&] { return !run || !end.empty() || (to && id != last); });
        std::string r = !end.empty() ? "end " + end : to ? std::to_string(id) + " " + std::to_string(off) + " " + std::to_string(len) : "wait";
        l.unlock();
        reply(s, r);
    }
};
const char* const kInbox = R"HTML(<!doctype html><html lang="es"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>GonDog</title><style>
:root{color-scheme:light}
body{font:18px/1.45 system-ui,-apple-system,"Segoe UI",sans-serif;margin:0 auto;max-width:760px;padding:30px 20px;background:#2c1d11;color:#f3e2bb}
h1{font:700 32px "Palatino Linotype",Palatino,Georgia,serif;margin:0 0 14px;color:#f7cd60}p{margin:12px 0;color:#d3b987}
#z{border:3px double #62401f;border-radius:8px;padding:40px 20px;text-align:center;font-weight:600;font-size:21px;background:#dfc48f;color:#3a2110}
#z.on{background:#f7dc8c}label{display:inline-block;margin-top:14px;padding:12px 24px;border-radius:9px;border:2px solid #86541a;background:linear-gradient(#fbdc86,#f3c550);font-size:17px;cursor:pointer}
input{display:none}#m{font-size:21px;font-weight:600;color:#f3e2bb;min-height:30px}
#b{height:14px;border-radius:7px;background:#523319;overflow:hidden}#b i{display:block;height:100%;width:0;background:#f3c550}
.t{background:#dfc48f;color:#3a2110;border-radius:8px;padding:16px 20px;margin-top:20px}.d{font-weight:600;margin-top:10px}.d:before{content:"\1F4C1  "}
.f{display:inline-block;margin:6px 8px 0 0;padding:5px 12px;border-radius:5px;border:2px dashed #8c1d12;color:#8c1d12;background:#f6e6c2;font-weight:600}
.f.ok{border:2px solid #3f6b22;color:#3f6b22}.f.ok:after{content:" \2713"}
</style></head><body><h1>Archivos de tu juego</h1>
<div id="z">Suelta aquí la carpeta de tu juego, o los archivos que faltan<br><label>O búscalos<input type="file" id="f" multiple></label></div>
<p id="m"></p><div id="b"><i></i></div><div class="t" id="t"></div>
<p>Cada archivo va solo a su carpeta de la Switch. Son los de tu propia copia del juego: aquí no se descarga ninguno. Si se corta, vuelve a soltarlos y sigue donde quedó.</p>
<script>
const at=location.pathname.replace(/\/$/,''),$=i=>document.getElementById(i)
const say=t=>{$('m').textContent=t},sleep=t=>new Promise(r=>setTimeout(r,t))
let need=[],busy=false
const base=p=>p.slice(p.lastIndexOf('/')+1),dir=p=>p.slice(0,p.lastIndexOf('/'))
function show(){const g={};need.forEach(x=>(g[dir(x.p)]=g[dir(x.p)]||[]).push(x));$('t').replaceChildren(...Object.keys(g).flatMap(k=>{
  const d=document.createElement('div');d.className='d';d.textContent=k
  return[d,...g[k].map(x=>{const s=document.createElement('span');s.className='f'+(x.s==2?' ok':'');s.textContent=base(x.p);return s})]}))}
async function state(){need=await(await fetch(at+'/st')).json();show();return need.filter(x=>x.s!=2)}
async function send(x,f,tell){
  const k=f.size+'-'+f.lastModified;let o=-1,miss=0
  for(;;){
    const body=o<0?'':f.slice(o,o+4194304);let t
    try{const r=await fetch(at+'/put?i='+x.i+'&o='+(o<0?0:o)+'&t='+f.size+'&k='+k+(o<0?'&ask=1':''),{method:'POST',body});if(!r.ok)throw 0;t=await r.text();miss=0}
    catch(e){if(++miss>40)throw'Se perdió la conexión con la Switch. Vuelve a soltar los archivos y sigue donde quedó.';o=-1;await sleep(500);continue}
    if(t=='done')return
    if(t.startsWith('no '))throw t.slice(3)
    o=+t.slice(3);tell(o)
  }
}
async function go(files){
  if(busy)return;busy=true
  try{
    const left=await state(),got=[]
    for(const x of left){const f=files.filter(f=>f.name==base(x.p)).sort((a,b)=>b.size-a.size)[0];if(f)got.push([x,f])}
    if(!got.length)return say(left.length?'Ahí no está ninguno de los que faltan. Mira abajo los marcados en rojo.':'Ya están todos.')
    const all=got.reduce((a,[,f])=>a+f.size,0),t0=Date.now();let base0=0,first=-1
    for(const[x,f]of got){
      await send(x,f,o=>{const v=base0+o;if(first<0)first=v;$('b').firstChild.style.width=100*v/all+'%'
        const s=(Date.now()-t0)/1000,q=v-first,m=q>3e7?Math.ceil((all-v)*s/q/60):0
        say('Enviando '+base(x.p)+'… '+Math.floor(100*v/all)+' %'+(m?', faltan unos '+m+' min':'')+'. No cierres esta página.')})
      base0+=f.size;await state()
    }
    const rest=need.filter(x=>x.s==1||(x.s==0&&!x.e))
    say(rest.length?'Bien. Ahora faltan los marcados en rojo.':'Listo, están todos. Mira la Switch.')
  }catch(e){say(typeof e=='string'?e:'Algo falló. Prueba otra vez.')}finally{busy=false}
}
async function walk(e,out,n){
  if(e.isFile){if(/^(\d+|main|main\.npdm|rtld|sdk|subsdk\d|shaders\.pack)$/.test(e.name))out.push(await new Promise((a,b)=>e.file(a,b)));return}
  if(n>8||e.name=='romfs')return
  const r=e.createReader();for(;;){const l=await new Promise((a,b)=>r.readEntries(a,b));if(!l.length)break;for(const c of l)await walk(c,out,n+1)}
}
if(typeof document!='undefined'){
  addEventListener('dragover',e=>{e.preventDefault();$('z').className='on'});addEventListener('dragleave',()=>{$('z').className=''})
  addEventListener('drop',async e=>{e.preventDefault();$('z').className='';say('Buscando…');const l=[...e.dataTransfer.items].map(i=>i.webkitGetAsEntry()).filter(Boolean),out=[]
    try{for(const x of l)await walk(x,out,0)}catch(x){}
    go(out)})
  $('f').onchange=e=>{const l=[...e.target.files];e.target.value='';go(l)}
  state().catch(()=>{})
}
</script></body></html>)HTML";
const char* const kInboxEn = R"HTML(<!doctype html><html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>GonDog</title><style>
:root{color-scheme:light}
body{font:18px/1.45 system-ui,-apple-system,"Segoe UI",sans-serif;margin:0 auto;max-width:760px;padding:30px 20px;background:#2c1d11;color:#f3e2bb}
h1{font:700 32px "Palatino Linotype",Palatino,Georgia,serif;margin:0 0 14px;color:#f7cd60}p{margin:12px 0;color:#d3b987}
#z{border:3px double #62401f;border-radius:8px;padding:40px 20px;text-align:center;font-weight:600;font-size:21px;background:#dfc48f;color:#3a2110}
#z.on{background:#f7dc8c}label{display:inline-block;margin-top:14px;padding:12px 24px;border-radius:9px;border:2px solid #86541a;background:linear-gradient(#fbdc86,#f3c550);font-size:17px;cursor:pointer}
input{display:none}#m{font-size:21px;font-weight:600;color:#f3e2bb;min-height:30px}
#b{height:14px;border-radius:7px;background:#523319;overflow:hidden}#b i{display:block;height:100%;width:0;background:#f3c550}
.t{background:#dfc48f;color:#3a2110;border-radius:8px;padding:16px 20px;margin-top:20px}.d{font-weight:600;margin-top:10px}.d:before{content:"\1F4C1  "}
.f{display:inline-block;margin:6px 8px 0 0;padding:5px 12px;border-radius:5px;border:2px dashed #8c1d12;color:#8c1d12;background:#f6e6c2;font-weight:600}
.f.ok{border:2px solid #3f6b22;color:#3f6b22}.f.ok:after{content:" \2713"}
</style></head><body><h1>Your game files</h1>
<div id="z">Drop your game folder here, or the missing files<br><label>Or choose them<input type="file" id="f" multiple></label></div>
<p id="m"></p><div id="b"><i></i></div><div class="t" id="t"></div>
<p>Each file goes to the right folder on the Switch. They come from your own copy of the game: nothing is downloaded here. If it stops, drop them again and it continues where it left off.</p>
<script>
const at=location.pathname.replace(/\/$/,''),$=i=>document.getElementById(i)
const say=t=>{$('m').textContent=t},sleep=t=>new Promise(r=>setTimeout(r,t))
let need=[],busy=false
const base=p=>p.slice(p.lastIndexOf('/')+1),dir=p=>p.slice(0,p.lastIndexOf('/'))
function show(){const g={};need.forEach(x=>(g[dir(x.p)]=g[dir(x.p)]||[]).push(x));$('t').replaceChildren(...Object.keys(g).flatMap(k=>{
  const d=document.createElement('div');d.className='d';d.textContent=k
  return[d,...g[k].map(x=>{const s=document.createElement('span');s.className='f'+(x.s==2?' ok':'');s.textContent=base(x.p);return s})]}))}
async function state(){need=await(await fetch(at+'/st')).json();show();return need.filter(x=>x.s!=2)}
async function send(x,f,tell){
  const k=f.size+'-'+f.lastModified;let o=-1,miss=0
  for(;;){
    const body=o<0?'':f.slice(o,o+4194304);let t
    try{const r=await fetch(at+'/put?i='+x.i+'&o='+(o<0?0:o)+'&t='+f.size+'&k='+k+(o<0?'&ask=1':''),{method:'POST',body});if(!r.ok)throw 0;t=await r.text();miss=0}
    catch(e){if(++miss>40)throw'The connection to the Switch was lost. Drop the files again and it continues where it left off.';o=-1;await sleep(500);continue}
    if(t=='done')return
    if(t.startsWith('no '))throw t.slice(3)
    o=+t.slice(3);tell(o)
  }
}
async function go(files){
  if(busy)return;busy=true
  try{
    const left=await state(),got=[]
    for(const x of left){const f=files.filter(f=>f.name==base(x.p)).sort((a,b)=>b.size-a.size)[0];if(f)got.push([x,f])}
    if(!got.length)return say(left.length?'None of the missing files are there. See the ones marked in red below.':'All files are already there.')
    const all=got.reduce((a,[,f])=>a+f.size,0),t0=Date.now();let base0=0,first=-1
    for(const[x,f]of got){
      await send(x,f,o=>{const v=base0+o;if(first<0)first=v;$('b').firstChild.style.width=100*v/all+'%'
        const s=(Date.now()-t0)/1000,q=v-first,m=q>3e7?Math.ceil((all-v)*s/q/60):0
        say('Sending '+base(x.p)+'… '+Math.floor(100*v/all)+' %'+(m?', about '+m+' min left':'')+'. Keep this page open.')})
      base0+=f.size;await state()
    }
    const rest=need.filter(x=>x.s==1||(x.s==0&&!x.e))
    say(rest.length?'Good. The files marked in red are still missing.':'Done, that’s everything. Look at your Switch.')
  }catch(e){say(typeof e=='string'?e:'Something went wrong. Try again.')}finally{busy=false}
}
async function walk(e,out,n){
  if(e.isFile){if(/^(\d+|main|main\.npdm|rtld|sdk|subsdk\d|shaders\.pack)$/.test(e.name))out.push(await new Promise((a,b)=>e.file(a,b)));return}
  if(n>8||e.name=='romfs')return
  const r=e.createReader();for(;;){const l=await new Promise((a,b)=>r.readEntries(a,b));if(!l.length)break;for(const c of l)await walk(c,out,n+1)}
}
if(typeof document!='undefined'){
  addEventListener('dragover',e=>{e.preventDefault();$('z').className='on'});addEventListener('dragleave',()=>{$('z').className=''})
  addEventListener('drop',async e=>{e.preventDefault();$('z').className='';say('Searching…');const l=[...e.dataTransfer.items].map(i=>i.webkitGetAsEntry()).filter(Boolean),out=[]
    try{for(const x of l)await walk(x,out,0)}catch(x){}
    go(out)})
  $('f').onchange=e=>{const l=[...e.target.files];e.target.value='';go(l)}
  state().catch(()=>{})
}
</script></body></html>)HTML";

struct Box : Inbox, Web {
    const std::string dir, tmp = std::string(core::kData) + "/recibido/";
    std::mutex mu;
    std::vector<files::Piece> v;
    FILE* f = nullptr; // el que está llegando
    std::string open_name;
    uint64_t have = 0;

    explicit Box(const std::string& game) : dir(files::home(game) + "/") { v = files::check(game); game_ = game; }
    ~Box() override {
        close_web();
        if (f) fclose(f);
    }
    std::string game_;
    std::string now() override { std::lock_guard<std::mutex> l(mu); return name; }
    std::string name;
    std::vector<files::Piece> pieces() override { std::lock_guard<std::mutex> l(mu); return v; }
    static std::string word(const std::string& q, const char* key) {
        size_t p = q.find(key);
        if (p == std::string::npos) return "";
        p += strlen(key);
        return q.substr(p, q.find('&', p) - p);
    }
    void drop() { if (f) fclose(f); f = nullptr; open_name.clear(); }
    std::string put(const std::string& url, int s, const std::string& rest, uint64_t len) {
        const size_t i = number(url, "i=");
        const uint64_t o = number(url, "&o="), t = number(url, "&t=");
        const std::string id = word(url, "&k=");
        core::Bytes b;
        if (len > (8u << 20) || !body(s, rest, b, len)) return "";
        files::Piece p;
        { std::lock_guard<std::mutex> l(mu); if (i >= v.size()) return tr_ui("no Vuelve a abrir la página.", "no Open the page again."); p = v[i]; }
        if (p.state == files::Ok) return "done";
        std::string part = p.path;
        for (char& c : part) if (c == '/') c = '_';
        part = tmp + part;
        if (open_name != part) { // empezar, o seguir uno que quedó a medias si es el mismo archivo
            drop();
            core::make_dirs(tmp.substr(0, tmp.size() - 1));
            core::Bytes was;
            const bool same = core::read_file(part + ".id", was) && std::string(was.begin(), was.end()) == id;
            f = fopen(part.c_str(), same ? "ab" : "wb");
            if (!f || (!same && !core::write_file(part + ".id", core::Bytes(id.begin(), id.end())))) { drop(); return tr_ui("no No se pudo escribir en la SD.", "no Could not write to the SD card."); }
            setvbuf(f, nullptr, _IONBF, 0);
            fseek(f, 0, SEEK_END);
            have = ftell(f);
            open_name = part;
            if (have > t) { drop(); unlink((part + ".id").c_str()); return "at 0"; }
            struct statvfs sv;
            if (!statvfs(core::kData, &sv) && (uint64_t)sv.f_bavail * sv.f_frsize < t - have + (64u << 20)) {
                drop();
                return tr_ui("no No cabe en la SD: el archivo ", "no Not enough space on the SD card: file ") + p.name() + tr_ui(" pesa ", " is ") + std::to_string(t >> 20) + tr_ui(" MB y quedan ", " MB and the free space in MB is ") + std::to_string((uint64_t)sv.f_bavail * sv.f_frsize >> 20) + ".";
            }
        }
        { std::lock_guard<std::mutex> l(mu); name = p.name(); }
        if (url.find("&ask=1") != std::string::npos || o != have) { if (have < t || !t) return "at " + std::to_string(have); }
        else {
            if (b.empty() || have + b.size() > t) return tr_ui("no Ese archivo cambió mientras se enviaba.", "no That file changed while it was being sent.");
            if (!have) {
                std::string no = files::refuse(p.path, b.data(), b.size());
                if (!no.empty()) { drop(); unlink((part + ".id").c_str()); return "no " + no; }
            }
            if (fwrite(b.data(), 1, b.size(), f) != b.size()) { drop(); unlink((part + ".id").c_str()); return tr_ui("no No se pudo escribir en la SD.", "no Could not write to the SD card."); }
            have += b.size();
            got += b.size();
            if (have < t) return "at " + std::to_string(have);
        }
        const bool ok = !fclose(f);
        f = nullptr;
        open_name.clear();
        const std::string to = dir + p.path;
        core::make_dirs(to.substr(0, to.rfind('/')));
        unlink(to.c_str());
        unlink((part + ".id").c_str());
        if (!ok || rename(part.c_str(), to.c_str())) return tr_ui("no No se pudo guardar ", "no Could not save ") + p.name() + tr_ui(" en la SD.", " to the SD card.");
        auto now = files::check(game_);
        std::string bad;
        for (auto& x : now) if (x.path == p.path && x.state == files::Bad) bad = x.why;
        { std::lock_guard<std::mutex> l(mu); v = now; }
        return bad.empty() ? "done" : "no " + bad;
    }
    void handle(int s) override {
        std::string head, low, url, rest;
        if (!request(s, head, low, url, rest)) return;
        if (!head.compare(0, 4, "GET ") && (url == path || url == path + "/")) reply(s, gd_en ? kInboxEn : kInbox, "text/html; charset=utf-8");
        else if (!head.compare(0, 4, "GET ") && url == path + "/st") {
            std::string j = "[";
            auto p = pieces();
            for (size_t i = 0; i < p.size(); i++)
                j += (i ? "," : "") + ("{\"i\":" + std::to_string(i)) + ",\"e\":" + (p[i].extra ? "1" : "0") + ",\"s\":" + std::to_string(p[i].state) + ",\"p\":\"switch/ounce2nx/games/" + dir.substr(dir.rfind('/', dir.size() - 2) + 1) + p[i].path + "\"}";
            reply(s, j + "]", "application/json");
        } else if (!head.compare(0, 5, "POST ") && !url.compare(0, path.size() + 5, path + "/put?")) {
            std::string r = put(url, s, rest, number(low, "\r\ncontent-length:"));
            if (!r.empty()) reply(s, r);
        } else if (!head.compare(0, 4, "GET ")) door(s, url);
        else reply(s, tr_ui("No encontrado", "Not found"), "text/plain", "404 Not Found");
    }
};

// ── Portada: la foto se recorta en el navegador y llega ya cuadrada ──
const char* const kPhoto = R"HTML(<!doctype html><html lang="es"><head><meta charset="utf-8">)HTML" GD_STYLE R"HTML(<style>
#c{width:100%;max-width:420px;display:block;margin:0 auto;border-radius:10px;border:3px double #62401f;touch-action:none;cursor:grab;background:#000}
#s{width:100%;margin:16px 0;accent-color:#f3c550}</style><h1>/*Tu portada para Zelda|Your Zelda cover*/</h1>
<div id="z">/*Elige una imagen|Choose a picture*/<br><label class="b">/*Buscar imagen|Browse*/<input type="file" id="f" accept="image/jpeg,image/png,image/webp"></label></div>
<div id="e" hidden><canvas id="c" width="512" height="512"></canvas><input type="range" id="s" min="0" max="100" value="0" aria-label="zoom">
<input type="text" id="n" maxlength="24" placeholder="/*Nombre|Name*/"><div style="text-align:center"><button id="b">/*Enviar a la Switch|Send to Switch*/</button></div></div>
<p id="m"></p><p>/*Mueve la imagen con el dedo o el ratón y acércala con la barra. Solo se guarda en tu Switch.|Drag the picture to move it and use the slider to zoom. It is only saved on your Switch.*/</p>
<script>
const $=i=>document.getElementById(i),at=location.pathname.replace(/\/$/,''),c=$('c'),g=c.getContext('2d'),say=t=>{$('m').textContent=t}
let im=null,x=0,y=0,k=1
const fit=()=>512/Math.min(im.naturalWidth,im.naturalHeight)
function draw(){const w=im.naturalWidth*k,h=im.naturalHeight*k;x=Math.min(0,Math.max(512-w,x));y=Math.min(0,Math.max(512-h,y))
  g.fillStyle='#000';g.fillRect(0,0,512,512);g.imageSmoothingQuality='high';g.drawImage(im,x,y,w,h)}
function zoom(n){const o=k;k=fit()*(1+n/25);x=256-(256-x)*k/o;y=256-(256-y)*k/o;draw()}
function open(f){if(!f)return;const i=new Image;i.onload=()=>{im=i;k=fit();x=(512-i.naturalWidth*k)/2;y=(512-i.naturalHeight*k)/2;$('s').value=0;$('e').hidden=false
  $('n').value=(f.name||'').replace(/\.[^.]*$/,'').slice(0,24);say('');draw()};i.onerror=()=>say('/*Esa imagen no se pudo abrir. Prueba con un JPG o PNG.|That picture could not be opened. Try a JPG or PNG.*/');i.src=URL.createObjectURL(f)}
$('f').onchange=e=>{open(e.target.files[0]);e.target.value=''}
addEventListener('dragover',e=>{e.preventDefault();$('z').className='on'});addEventListener('dragleave',()=>{$('z').className=''})
addEventListener('drop',e=>{e.preventDefault();$('z').className='';open(e.dataTransfer.files[0])})
addEventListener('paste',e=>{const f=[...e.clipboardData.files][0];if(f)open(f)})
$('s').oninput=e=>zoom(+e.target.value)
c.onwheel=e=>{e.preventDefault();$('s').value=+$('s').value-Math.sign(e.deltaY)*4;zoom(+$('s').value)}
let d=null
c.onpointerdown=e=>{d=[e.clientX,e.clientY];c.setPointerCapture(e.pointerId)};c.onpointerup=c.onpointercancel=()=>{d=null}
c.onpointermove=e=>{if(!d||!im)return;const q=512/c.clientWidth;x+=(e.clientX-d[0])*q;y+=(e.clientY-d[1])*q;d=[e.clientX,e.clientY];draw()}
$('b').onclick=()=>{if(!im)return;$('b').disabled=true;say('/*Enviando…|Sending…*/')
  c.toBlob(async b=>{let t='';for(let i=0;i<4&&!t;i++)try{const r=await fetch(at+'/pic?n='+encodeURIComponent($('n').value),{method:'POST',body:b});t=await r.text()}catch(e){await new Promise(r=>setTimeout(r,600))}
    $('b').disabled=false;say(t=='ok'?'/*Listo. Ahora mírala en la Switch.|Done. Now look at your Switch.*/':t||'/*No llegó a la Switch. Mira que esté en el mismo Wi-Fi y con esta pantalla abierta.|It did not reach the Switch. Check that it is on the same Wi-Fi with this screen open.*/')},'image/jpeg',.95)}
</script></body></html>)HTML";
// Lo que manda un archivo por trozos: lo usan las páginas de mods y de árboles.
#define GD_SEND R"HTML(let busy=false
async function go(f){
  if(busy||!f)return
  busy=true;const k=f.size+'-'+f.lastModified;let o=-1,miss=0
  for(;;){let t
    try{const r=await fetch(at+'/up?o='+(o<0?0:o)+'&t='+f.size+'&k='+k+(o<0?'&ask=1':'')+'&n='+encodeURIComponent(f.name),{method:'POST',body:o<0?'':f.slice(o,o+4194304)});if(!r.ok)throw 0;t=await r.text();miss=0}
    catch(e){if(++miss>30){busy=false;return say('/*Se perdió la conexión con la Switch. Elígelo otra vez y sigue donde quedó.|The connection to the Switch was lost. Choose it again to continue.*/')}o=-1;await sleep(600);continue}
    if(t.startsWith('no ')){busy=false;return say(t.slice(3))}
    if(t=='done'){$('b').firstChild.style.width='100%';say('/*Ya llegó. Lo demás se hace en la Switch.|It arrived. The Switch does the rest.*/');busy=false;return}
    o=+t.slice(3);$('b').firstChild.style.width=100*o/f.size+'%';say('/*Enviando…|Sending…*/ '+Math.floor(100*o/f.size)+' %')
  }
}
)HTML"
// ── Mods: el archivo entero, por trozos; si se corta sigue donde quedó ──
const char* const kMod = R"HTML(<!doctype html><html lang="es"><head><meta charset="utf-8">)HTML" GD_STYLE R"HTML(<style>#b{height:14px;border-radius:7px;background:#523319;overflow:hidden}#b i{display:block;height:100%;width:0;background:#f3c550}</style>
<h1>/*Un mod para Zelda|A mod for Zelda*/</h1>
<div id="z">/*Elige el archivo del mod, como lo descargaste|Choose the mod file, just as you downloaded it*/<br><label class="b">/*Buscar archivo|Browse*/<input type="file" id="f"></label></div>
<p id="m"></p><div id="b"><i></i></div>
<p>/*Sirve en .zip, .rar o .7z, sin descomprimirlo. Van bien los que cambian personajes, ropa, espadas o escudos. Los que cambian cómo se juega no sirven aquí.|Use the .zip, .rar or .7z without extracting it. Mods that change characters, clothes, swords or shields work. Mods that change how the game plays do not work here.*/</p>
<script>
const $=i=>document.getElementById(i),at=location.pathname.replace(/\/$/,''),say=t=>{$('m').textContent=t},sleep=t=>new Promise(r=>setTimeout(r,t))
)HTML" GD_SEND R"HTML(const mod=f=>{if(f&&!/\.(zip|rar|7z)$/i.test(f.name))say('/*Tiene que ser un .zip, .rar o .7z.|It has to be a .zip, .rar or .7z.*/');else go(f)}
$('f').onchange=e=>{const f=e.target.files[0];e.target.value='';mod(f)}
addEventListener('dragover',e=>{e.preventDefault();$('z').className='on'});addEventListener('dragleave',()=>{$('z').className=''})
addEventListener('drop',e=>{e.preventDefault();$('z').className='';mod(e.dataTransfer.files[0])})
</script></body></html>)HTML";

// ── Árboles: de la carpeta del juego se toman solo esos, y van juntos en un .zip sin comprimir hecho aquí mismo ──
const char* const kTreePage = R"HTML(<!doctype html><html lang="es"><head><meta charset="utf-8">)HTML" GD_STYLE R"HTML(<style>#b{height:14px;border-radius:7px;background:#523319;overflow:hidden}#b i{display:block;height:100%;width:0;background:#f3c550}</style>
<h1>/*Árboles y setos completos|Full trees and hedges*/</h1>
<div id="z">/*Suelta aquí la carpeta <b>romfs</b> de tu copia del juego|Drop the <b>romfs</b> folder from your copy of the game here*/<br><label class="b">/*O búscalos uno a uno|Or browse for the files*/<input type="file" id="f" multiple></label></div>
<p id="m"></p><div id="b"><i></i></div>
<p>/*Es la carpeta que sacaste de tu juego antes de prepararlo: dentro están Model, Tex y Shader. Solo se leen 38 archivos pequeños (1,3 MB). No se cambia nada en tu PC.|It is the folder you extracted from your game before preparing it: it has Model, Tex and Shader inside. Only 38 small files (1.3 MB) are read. Nothing changes on your computer.*/</p>
<script>
const $=i=>document.getElementById(i),at=location.pathname.replace(/\/$/,''),say=t=>{$('m').textContent=t},sleep=t=>new Promise(r=>setTimeout(r,t))
const NEED=[@TREES@]
)HTML" GD_SEND R"HTML(
const T=new Uint32Array(256);for(let n=0;n<256;n++){let c=n;for(let k=0;k<8;k++)c=c&1?c>>>1^0xEDB88320:c>>>1;T[n]=c}
const crc=d=>{let c=~0;for(const b of d)c=T[(c^b)&255]^c>>>8;return~c>>>0}
async function zip(list){
  const out=[],end=[],te=new TextEncoder;let at=0,cd=0
  for(const f of list){
    const d=new Uint8Array(await f.arrayBuffer()),n=te.encode('romfs/Model/'+f.name),c=crc(d),h=new DataView(new ArrayBuffer(30)),e=new DataView(new ArrayBuffer(46))
    h.setUint32(0,0x04034b50,true);h.setUint16(4,20,true);h.setUint32(14,c,true);h.setUint32(18,d.length,true);h.setUint32(22,d.length,true);h.setUint16(26,n.length,true)
    e.setUint32(0,0x02014b50,true);e.setUint16(4,20,true);e.setUint16(6,20,true);e.setUint32(16,c,true);e.setUint32(20,d.length,true);e.setUint32(24,d.length,true);e.setUint16(28,n.length,true);e.setUint32(42,at,true)
    out.push(h,n,d);end.push(e,n);at+=30+n.length+d.length;cd+=46+n.length
  }
  const t=new DataView(new ArrayBuffer(22));t.setUint32(0,0x06054b50,true);t.setUint16(8,list.length,true);t.setUint16(10,list.length,true);t.setUint32(12,cd,true);t.setUint32(16,at,true)
  return new File([...out,...end,t],'arboles.zip',{lastModified:0})
}
const kept={}
async function take(files){
  if(busy)return
  let odd=''
  for(const f of files){const w=NEED.find(x=>x[0]==f.name);if(w)if(f.size==w[1])kept[f.name]=f;else odd=f.name}
  const left=NEED.filter(x=>!kept[x[0]])
  if(left.length)return say(odd?'/*Esos ya están recortados: hace falta la carpeta romfs de antes de preparar el juego.|Those are already trimmed: the romfs folder from before preparing the game is needed.*/':left.length<NEED.length?'/*Faltan |Still missing: */'+left.length+'/*. Suéltalos también.|. Drop those too.*/':'/*Ahí no están. Suelta la carpeta romfs, la que tiene Model dentro.|They are not there. Drop the romfs folder, the one with Model inside.*/')
  go(await zip(Object.values(kept)))
}
const file=(d,p)=>new Promise(r=>{try{d.getFile(p,{},e=>e.file(r,()=>r(null)),()=>r(null))}catch(e){r(null)}})
async function dirs(d){const r=d.createReader(),v=[];for(let n=0;n<40;n++){const l=await new Promise((a,b)=>r.readEntries(a,b));if(!l.length)break;v.push(...l.filter(e=>e.isDirectory))}return v}
// La carpeta con Model dentro, o Model misma. Se pregunta por nombre: el juego tiene 186 mil archivos.
async function find(d,deep){
  for(const p of['Model/',''])if(await file(d,p+NEED[0][0]))return Promise.all(NEED.map(x=>file(d,p+x[0])))
  if(deep<5)for(const c of await dirs(d)){const r=await find(c,deep+1);if(r)return r}
  return null
}
$('f').onchange=e=>{const l=[...e.target.files];e.target.value='';take(l)}
addEventListener('dragover',e=>{e.preventDefault();$('z').className='on'});addEventListener('dragleave',()=>{$('z').className=''})
addEventListener('drop',async e=>{e.preventDefault();$('z').className='';say('/*Buscando…|Searching…*/')
  const l=[...e.dataTransfer.items].map(i=>i.webkitGetAsEntry()).filter(Boolean),v=[...e.dataTransfer.files];let got=v.filter(f=>f.size)
  for(const d of l)if(d.isDirectory){const r=await find(d,0).catch(()=>null);if(r)got.push(...r.filter(Boolean))}
  take(got)})
</script></body></html>)HTML";

// «/*español|inglés*/» en las páginas de arriba. Ojo: un «image/*» suelto también abriría una marca.
std::string words(const char* page) {
    std::string s = page, o;
    for (size_t p = 0;;) {
        const size_t a = s.find("/*", p), m = a == std::string::npos ? a : s.find('|', a), b = m == std::string::npos ? m : s.find("*/", m);
        if (b == std::string::npos) return o + s.substr(p);
        o += s.substr(p, a - p) + (gd_en ? s.substr(m + 1, b - m - 1) : s.substr(a + 2, m - a - 2));
        p = b + 2;
    }
}
std::string url_text(const std::string& s) {
    std::string o;
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == '%' && i + 2 < s.size() && isxdigit((unsigned char)s[i + 1]) && isxdigit((unsigned char)s[i + 2])) { o += (char)strtol(s.substr(i + 1, 2).c_str(), nullptr, 16); i += 2; }
        else o += s[i];
    }
    return o;
}
// Un nombre que la SD acepte y la pantalla pueda mostrar.
std::string clean(std::string s, size_t most) {
    std::string o;
    for (unsigned char c : s) o += c < 32 || c == 127 || strchr("/\\:*?\"<>|", c) ? ' ' : (char)c;
    while (!o.empty() && (o[0] == ' ' || o[0] == '.')) o.erase(0, 1);
    if (o.size() > most) { o.resize(most + 1); while (!o.empty() && ((unsigned char)o.back() & 0xC0) == 0x80) o.pop_back(); o.pop_back(); }
    while (!o.empty() && (o.back() == ' ' || o.back() == '.')) o.pop_back();
    return o;
}

struct Post : Mail, Web {
    const Kind kind;
    const std::string page, dir = std::string(core::kData) + "/recibido", part = dir + "/mod.parte";
    std::mutex mu;
    std::string file_, name_, id;
    uint64_t have = 0;
    FILE* f = nullptr;
    static std::string make(Kind k) {
        if (k != Trees) return words(k == Photo ? kPhoto : kMod);
        std::string s = words(kTreePage), v;
        for (size_t i = 0; i < mods::kTreesCount; i++) v += std::string(i ? "," : "") + "['" + mods::kTrees[i].file + "'," + std::to_string(mods::kTrees[i].size) + "]";
        return fill_in(s, "@TREES@", v);
    }
    explicit Post(Kind k) : kind(k), page(make(k)) {}
    ~Post() override {
        close_web();
        if (f) fclose(f);
    }
    std::string file() override { std::lock_guard<std::mutex> l(mu); return file_; }
    std::string name() override { std::lock_guard<std::mutex> l(mu); return name_; }
    void arrived(const std::string& path, const std::string& n) {
        { std::lock_guard<std::mutex> l(mu); file_ = path; name_ = n; }
        ready = true;
    }
    static std::string word(const std::string& q, const char* key) {
        size_t p = q.find(key);
        if (p == std::string::npos) return "";
        p += strlen(key);
        return q.substr(p, q.find('&', p) - p);
    }
    void photo(int s, const std::string& url, const std::string& rest, uint64_t len) {
        core::Bytes b, jpg;
        if (len < 64 || len > (12u << 20)) { reply(s, tr_ui("Esa imagen pesa demasiado.", "That picture is too large.")); return; }
        if (!body(s, rest, b, len)) return;
        if (!cover::to_icon(b, jpg)) { reply(s, tr_ui("Esa imagen no se puede leer. Usa un JPG o PNG.", "That picture can’t be read. Use a JPG or PNG.")); return; }
        const std::string folder = std::string(core::kData) + "/portadas";
        std::string n = clean(url_text(word(url, "?n=")), 48), to = n.empty() ? n = tr_ui("Mi portada", "My cover") : n;
        core::make_dirs(folder);
        for (int i = 2; core::exists(folder + "/" + to + ".jpg"); i++) to = n + " " + std::to_string(i);
        if (!core::write_file(folder + "/" + to + ".jpg", b)) { reply(s, tr_ui("No se pudo escribir en la SD.", "Could not write to the SD card.")); return; }
        reply(s, "ok");
        arrived(to + ".jpg", to);
    }
    std::string chunk(int s, const std::string& url, const std::string& rest, uint64_t len) {
        const uint64_t o = number(url, "?o="), t = number(url, "&t=");
        const std::string key = word(url, "&k=");
        const char* no_sd = tr_ui("no No se pudo escribir en la SD.", "no Could not write to the SD card.");
        core::Bytes b;
        if (len > (8u << 20) || !body(s, rest, b, len)) return "";
        if (ready) return "done";
        if (!t || t > (1500ull << 20)) return tr_ui("no Ese archivo pesa demasiado para ser un mod de estos.", "no That file is too large for this kind of mod.");
        if (!f || id != key) {
            if (f) fclose(f);
            core::make_dirs(dir);
            core::Bytes was;
            const bool same = core::read_file(part + ".id", was) && std::string(was.begin(), was.end()) == key;
            f = fopen(part.c_str(), same ? "ab" : "wb");
            if (!f || (!same && !core::write_file(part + ".id", core::Bytes(key.begin(), key.end())))) return no_sd;
            setvbuf(f, nullptr, _IONBF, 0);
            fseek(f, 0, SEEK_END);
            have = ftell(f);
            id = key;
            struct statvfs sv;
            if (have > t) { fclose(f); f = nullptr; unlink((part + ".id").c_str()); return "at 0"; }
            if (!statvfs(core::kData, &sv) && (uint64_t)sv.f_bavail * sv.f_frsize < t - have + (200ull << 20)) return tr_ui("no No cabe en la SD. Libera espacio y prueba otra vez.", "no There is not enough space on the SD card.");
        }
        got = have;
        size = t;
        if (url.find("&ask=1") == std::string::npos && o == have) {
            if (b.empty() || have + b.size() > t) return tr_ui("no Ese archivo cambió mientras se enviaba.", "no That file changed while it was being sent.");
            if (fwrite(b.data(), 1, b.size(), f) != b.size()) { fclose(f); f = nullptr; unlink((part + ".id").c_str()); return no_sd; }
            got = have += b.size();
        }
        if (have < t) return "at " + std::to_string(have);
        const bool ok = !fclose(f);
        f = nullptr;
        unlink((part + ".id").c_str());
        return ok ? "done" : no_sd;
    }
    void handle(int s) override {
        std::string head, low, url, rest;
        if (!request(s, head, low, url, rest)) return;
        const uint64_t len = number(low, "\r\ncontent-length:");
        const bool post = !head.compare(0, 5, "POST ");
        if (!post && !head.compare(0, 4, "GET ") && (url == path || url == path + "/")) reply(s, page, "text/html; charset=utf-8");
        else if (post && kind == Photo && !url.compare(0, path.size() + 5, path + "/pic?")) photo(s, url, rest, len);
        else if (post && kind != Photo && !url.compare(0, path.size() + 4, path + "/up?")) {
            const std::string r = chunk(s, url, rest, len);
            if (!r.empty()) reply(s, r);
            if (r == "done" && !ready) {
                std::string n = url_text(word(url, "&n="));
                arrived(part, clean(n.substr(0, n.rfind('.')), 60));
            }
        } else if (!post) door(s, url);
        else reply(s, tr_ui("No encontrado", "Not found"), "text/plain", "404 Not Found");
    }
};
} // namespace

std::shared_ptr<Mail> mail(Kind kind, std::string& url, std::string& err) {
    auto b = std::make_shared<Post>(kind);
    return b->open_web(url, err) ? b : nullptr;
}

std::shared_ptr<Inbox> receive(const std::string& game, std::string& url, std::string& err) {
    auto b = std::make_shared<Box>(game);
    return b->open_web(url, err) ? b : nullptr;
}

std::shared_ptr<Source> open(const std::string& game, const std::atomic<bool>& stop, std::string& url, std::string& err) {
    auto s = std::make_shared<Lan>(stop);
    s->sd = diet::open_image(game);
    if (s->sd) s->need = needed(*s->sd);
    if (s->need.empty()) { err = tr_ui("No se pudo leer el juego de la SD.", "Could not read the game from the SD card."); return nullptr; }
    s->own.size = s->sd->io->size;
    std::string sizes, need;
    std::vector<std::string> v;
    for (size_t i = 0; i < s->need.size(); i++) {
        sizes += (i ? "," : "") + std::to_string(s->sd->parts[i]);
        if (s->need[i]) v.push_back(std::to_string(i));
    }
    for (size_t i = 0; i < v.size(); i++) {
        need += (i ? "," : "") + v[i];
        s->names += (!i ? "" : i + 1 < v.size() ? ", " : tr_ui(" y ", " and ")) + v[i];
    }
    s->page = fill_in(fill_in(gd_en ? kPageEn : kPage, "/*SIZES*/", sizes), "/*NEED*/", need);
    if (!s->open_web(url, err)) return nullptr;
    return s;
}
} // namespace lan
