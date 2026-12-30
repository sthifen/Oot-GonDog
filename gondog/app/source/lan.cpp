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
            else reply(s, tr_ui("No encontrado", "Not found"), "text/plain", "404 Not Found");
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
    const rest=need.filter(x=>x.s!=2)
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
    const rest=need.filter(x=>x.s!=2)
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
                j += (i ? "," : "") + ("{\"i\":" + std::to_string(i)) + ",\"s\":" + std::to_string(p[i].state) + ",\"p\":\"switch/ounce2nx/games/" + dir.substr(dir.rfind('/', dir.size() - 2) + 1) + p[i].path + "\"}";
            reply(s, j + "]", "application/json");
        } else if (!head.compare(0, 5, "POST ") && !url.compare(0, path.size() + 5, path + "/put?")) {
            std::string r = put(url, s, rest, number(low, "\r\ncontent-length:"));
            if (!r.empty()) reply(s, r);
        } else reply(s, tr_ui("No encontrado", "Not found"), "text/plain", "404 Not Found");
    }
};
} // namespace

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
