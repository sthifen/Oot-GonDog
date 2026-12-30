#include "language.hpp"
#include "lan.hpp"

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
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

struct Lan : Source {
    std::shared_ptr<diet::Opened> sd; // la imagen de la SD
    std::vector<bool> need;
    std::string page;
    O2nDietIo own = {this, 0, rd, nullptr, nullptr};
    const std::atomic<bool>& stop;
    std::string path;
    int listener = -1;
    std::atomic<bool> run{true};
    std::thread th;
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
        if (th.joinable()) th.join();
        if (listener >= 0) close(listener);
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
    static uint64_t number(const std::string& q, const char* key) {
        size_t p = q.find(key);
        return p == std::string::npos ? 0 : strtoull(q.c_str() + p + strlen(key), nullptr, 10);
    }
    void handle(int s) {
        std::string q;
        char t[4096];
        size_t e;
        while ((e = q.find("\r\n\r\n")) == std::string::npos) {
            ssize_t r = q.size() < 16384 ? recv(s, t, sizeof(t), 0) : 0;
            if (r <= 0) return;
            q.append(t, r);
        }
        std::string head = q.substr(0, e), rest = q.substr(e + 4), low = head, url = head.substr(0, head.find("\r\n"));
        for (char& c : low) c = tolower((unsigned char)c);
        size_t a = url.find(' ');
        if (a == std::string::npos) return;
        url = url.substr(a + 1, url.find(' ', a + 1) - a - 1);
        if (!head.compare(0, 4, "GET ")) {
            if (url == path || url == path + "/") reply(s, page, "text/html; charset=utf-8");
            else reply(s, tr_ui("No encontrado", "Not found"), "text/plain", "404 Not Found");
            return;
        }
        if (head.compare(0, 5, "POST ") || url.compare(0, path.size() + 4, path + "/io?")) { reply(s, "No", "text/plain", "404 Not Found"); return; }
        const uint64_t from = number(url, "id="), body = number(low, "\r\ncontent-length:"), total = number(url, "size=");
        core::Bytes b;
        bool mine;
        {
            std::lock_guard<std::mutex> l(mu);
            mine = to && from == id && body == len;
        }
        if (mine) {
            b.resize(body);
            size_t n = std::min(rest.size(), b.size());
            memcpy(b.data(), rest.data(), n);
            while (n < b.size() && run) {
                ssize_t r = recv(s, b.data() + n, std::min(b.size() - n, (size_t)262144), 0);
                if (r <= 0) return; // se cortó: la página vuelve a preguntar
                n += r;
            }
        } else if (body) return;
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
};
} // namespace

std::shared_ptr<Source> open(const std::string& game, const std::atomic<bool>& stop, std::string& url, std::string& err) {
    std::string ip = local_ip();
    if (ip.empty()) { err = tr_ui("Conecta la Switch al Wi-Fi y prueba otra vez.", "Connect your Switch to Wi-Fi and try again."); return nullptr; }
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
    uint32_t key;
#ifdef __SWITCH__
    randomGet(&key, sizeof(key));
#else
    key = std::random_device()();
    if (const char* e = getenv("GONDOG_CLAVE")) key = atoi(e);
#endif
    s->path = "/" + std::to_string(1000 + key % 9000); // corta: se escribe a mano
    s->listener = socket(AF_INET, SOCK_STREAM, 0);
    int one = 1;
    sockaddr_in a = {};
    a.sin_family = AF_INET;
    a.sin_port = htons(kPort);
    a.sin_addr.s_addr = INADDR_ANY;
    if (s->listener >= 0) setsockopt(s->listener, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
    if (s->listener < 0 || bind(s->listener, (sockaddr*)&a, sizeof(a)) || listen(s->listener, 4)) { err = tr_ui("No se pudo abrir la página en la red.", "GonDog couldn’t start the local web server."); return nullptr; }
    fcntl(s->listener, F_SETFL, fcntl(s->listener, F_GETFL, 0) | O_NONBLOCK);
    s->th = std::thread([p = s.get()] { p->loop(); });
    url = ip + ":" + std::to_string(kPort) + s->path;
    return s;
}
} // namespace lan
