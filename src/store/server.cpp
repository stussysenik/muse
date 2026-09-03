// Muse store server — a self-contained HTTP/1.1 server on POSIX sockets.
// Zero external dependencies. Aviation law: every malformed request gets a 4xx
// refusal, never a crash. Bounded buffers, no unbounded reads.
//
//   GET  /                -> landing page (marketing, IR-emitted)
//   GET  /store           -> storefront gallery (HTML)
//   GET  /build           -> builder entrance (IR-emitted gateway)
//   GET  /build/:id       -> visual editor (/:id = app to edit, or "new")
//   GET  /app/:id         -> standalone meditation page (emitted HTML)
//   DELETE /app/:id       -> remove app
//   GET  /api/apps        -> JSON catalog
//   POST /api/apps        -> create app {name,theme,duration} -> {id}
//   GET  /api/app/:id     -> scene JSON (editor preload)
//   POST /api/builder/publish -> ingest a Snapshot, store the scene -> {id}
//   POST /api/render      -> render a Snapshot to standalone HTML (preview)
#include "store.h"
#include "muse/protocol.h"
#include "../layout/registry.h"
#include "../pages/landing.h"
#include "../pages/builder_entrance.h"
#include "../pages/builder_editor.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
#include <cstring>
#include <iostream>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

using namespace muse;

static const int BUF_SZ = 65536;
static const int MAX_BODY = 1 << 20; // 1MB body cap — refuse larger

struct Response {
    int code = 200;
    std::string ctype = "text/html; charset=utf-8";
    std::string body;
    std::string status_txt(int c) const {
        switch (c) {
            case 200: return "200 OK";
            case 201: return "201 Created";
            case 400: return "400 Bad Request";
            case 404: return "404 Not Found";
            case 405: return "405 Method Not Allowed";
            case 413: return "413 Payload Too Large";
            case 500: return "500 Internal Server Error";
        }
        return "500 Internal Server Error";
    }
    std::string serialize() const {
        std::ostringstream o;
        o << "HTTP/1.1 " << status_txt(code) << "\r\n"
          << "Content-Type: " << ctype << "\r\n"
          << "Content-Length: " << body.size() << "\r\n"
          << "Connection: close\r\n"
          << "X-Muse-Kernel: cpp-ir-1\r\n"
          << "\r\n";
        o << body;
        return o.str();
    }
};

// Minimal JSON form parser: {"a":1,"b":"x"} from a flat string body.
static JObj parse_form(const std::string& s) {
    auto [v, r] = json_decode(s);
    if (r.ok() && v.is_obj()) return std::get<JObj>(v);
    return {};
}

static std::string json_resp(int code, const std::string& json) {
    Response r; r.code = code; r.ctype = "application/json"; r.body = json;
    return r.serialize();
}

// The storefront gallery — v0-style grid of meditation cards.
static std::string storefront() {
    return R"muse(<!doctype html><html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Muse — Meditation App Store</title>
<style>
*{box-sizing:border-box;margin:0;padding:0;}
body{font-family:-apple-system,BlinkMacSystemFont,'Segoe UI',Inter,Helvetica,Arial,sans-serif;
background:#05070f;color:#e8ecff;min-height:100vh;}
header{padding:28px 24px 8px;max-width:1100px;margin:auto;display:flex;align-items:baseline;gap:14px;}
header h1{font-size:22px;font-weight:600;letter-spacing:-0.01em;}
header .tag{opacity:.5;font-size:13px;}
main{max-width:1100px;margin:auto;padding:16px 24px 60px;}
.grid{display:grid;grid-template-columns:repeat(auto-fill,minmax(240px,1fr));gap:18px;}
.card{background:linear-gradient(180deg,rgba(255,255,255,.04),rgba(255,255,255,.01));
border:1px solid rgba(255,255,255,.08);border-radius:18px;overflow:hidden;
transition:transform .15s, border-color .2s;cursor:pointer; position:relative;}
.card:hover{transform:translateY(-3px);border-color:rgba(255,255,255,.18);}
.preview{height:168px;display:flex;align-items:center;justify-content:center;
position:relative;overflow:hidden;}
.orbit{width:84px;height:84px;border-radius:50%;animation:breathe 6s ease-in-out infinite;}
@keyframes breathe{0%,100%{transform:scale(.6);}50%{transform:scale(1);}}
.info{padding:14px 16px 18px;}
.info h2{font-size:16px;font-weight:600;margin-bottom:4px;}
.info p{font-size:13px;opacity:.6;line-height:1.4;}
.info .meta{display:flex;gap:10px;margin-top:12px;font-size:11px;opacity:.45;
text-transform:uppercase;letter-spacing:.06em;}
.del{position:absolute;top:10px;right:10px;background:rgba(0,0,0,.4);
border:1px solid rgba(255,255,255,.12);color:#fff;font-size:11px;padding:4px 8px;
border-radius:8px;opacity:0;transition:opacity .15s;}
.card:hover .del{opacity:1;}
.del:hover{background:rgba(200,40,40,.6);}
.create{grid-column:1/-1;border:1px dashed rgba(255,255,255,.18);border-radius:18px;
padding:22px;display:grid;grid-template-columns:1fr 1fr 1fr auto;gap:12px;align-items:end;
background:rgba(255,255,255,.02);}
.create label{display:block;font-size:11px;opacity:.5;margin-bottom:6px;text-transform:uppercase;letter-spacing:.06em;}
.create input,.create select{width:100%;background:rgba(255,255,255,.06);
border:1px solid rgba(255,255,255,.12);color:#e8ecff;padding:10px 12px;border-radius:10px;font-size:14px;}
.create button{background:#5b8cff;color:#fff;border:none;padding:10px 20px;border-radius:10px;
font-size:14px;font-weight:600;cursor:pointer;height:42px;}
.create button:hover{background:#6f99ff;}
.empty{opacity:.5;font-size:14px;padding:40px;text-align:center;grid-column:1/-1;}
</style></head><body>
<header><h1>Muse</h1><span class="tag">a store for meditation apps · C++ IR kernel</span></header>
<main>
<form class="create" id="create">
  <div><label>Name</label><input name="name" placeholder="Evening Wind" required></div>
  <div><label>Theme</label><select name="theme">
    <option>calm</option><option>focus</option><option>sleep</option><option>reset</option>
  </select></div>
  <div><label>Seconds</label><input name="duration" type="number" value="240" min="30" max="3600"></div>
  <button type="submit">Generate</button>
</form>
<div class="grid" id="grid"><div class="empty">loading…</div></div>
</main>
<script>
const THEME_COLOR={calm:'#5a9be0',focus:'#50c8b4',sleep:'#7864c8',reset:'#5b8cff'};
const THEME_BG={calm:'#0a1428',focus:'#0a1410',sleep:'#0a0c1c',reset:'#0b1020'};
function card(a){
  const del=`<button class="del" data-id="${a.id}" onclick="event.stopPropagation();del('${a.id}')">delete</button>`;
  return `<div class="card" onclick="location='/app/${a.id}'">
    <div class="preview" style="background:${THEME_BG[a.theme]||'#0b1020'}">
      <div class="orbit" style="background:${THEME_COLOR[a.theme]||'#5b8cff'}"></div>
      ${del}</div>
    <div class="info"><h2>${a.name}</h2><p>${a.tagline}</p>
      <div class="meta"><span>${a.theme}</span><span>${Math.round(a.duration/60)}m</span></div>
    </div></div>`;
}
async function load(){
  const r=await fetch('/api/apps');const apps=await r.json();
  document.getElementById('grid').innerHTML=apps.length?apps.map(card).join(''):'<div class="empty">no apps yet — generate one</div>';
}
async function del(id){if(!confirm('Delete this app?'))return;await fetch('/app/'+id,{method:'DELETE'});load();}
document.getElementById('create').onsubmit=async function(e){
  e.preventDefault();const f=e.target;
  const body=JSON.stringify({name:f.name.value,theme:f.theme.value,parseInt:parseInt(f.duration.value,10)});
  const r=await fetch('/api/apps',{method:'POST',headers:{'Content-Type':'application/json'},body});
  if(!r.ok){alert('create failed');return;}
  f.reset();load();
};
load();
</script></body></html>)muse";
}

// Render a Flow-layout IR page through the emitter, resolving any Component
// nodes against its registry. Used by the landing + builder-entrance pages.
static std::string render_flow_page(const Scene& s, const Registry& reg) {
    auto resolve = reg.resolver();
    EmitOptions opt;
    opt.title = s.name;
    opt.resolve = &resolve;
    return emit_html(s, opt);
}

// The pure router: (method, path, body, store) -> serialized HTTP response.
// No IO, no socket — so it is directly unit-testable (see tests/test_server.cpp)
// and the only place routing lives. handle() below is just the socket wrapper.
std::string dispatch(const std::string& method, const std::string& path,
                     const std::string& body, Store& store) {
    Response resp;

    // --- Router. Exhaustive over the store's surface. ---
    if (path == "/" && method == "GET") {
        resp.body = render_flow_page(build_landing(), landing_registry());
    } else if (path == "/store" && method == "GET") {
        resp.body = storefront();
    } else if (path == "/build" && method == "GET") {
        resp.body = render_flow_page(build_builder_entrance(), builder_registry());
    } else if (path.rfind("/build/", 0) == 0 && method == "GET") {
        std::string id = path.substr(7);
        std::string preload;
        if (id != "new") preload = store.scene_json(id); // "" => 404 below
        std::string html = build_editor(preload, "Untitled", "calm", 240);
        if (id != "new" && preload.empty()) {
            resp.code = 404; resp.body = "<h1>404 — app not found</h1>";
        } else {
            resp.body = html;
        }
    } else if (path == "/api/apps" && method == "GET") {
        resp.ctype = "application/json";
        resp.body = store.catalog_json();
    } else if (path == "/api/apps" && method == "POST") {
        auto f = parse_form(body);
        std::string name = f.count("name") ? std::string(f.at("name").as_str()) : "";
        std::string theme = f.count("theme") ? std::string(f.at("theme").as_str()) : "calm";
        int dur = f.count("duration") ? (int)f.at("duration").as_num() : 240;
        auto [id, ref] = store.create(name, theme, dur);
        if (!ref.ok()) {
            resp.code = 400; resp.ctype = "application/json";
            resp.body = json_encode(JObj{{"error", ref.what}});
        } else {
            store.save();
            resp.code = 201; resp.ctype = "application/json";
            resp.body = json_encode(JObj{{"id", id}});
        }
    } else if (path.rfind("/api/app/", 0) == 0 && method == "GET") {
        // Scene JSON for the editor to preload an existing app.
        std::string id = path.substr(9);
        std::string json = store.scene_json(id);
        if (json.empty()) {
            resp.code = 404; resp.body = "<h1>404 — app not found</h1>";
        } else {
            resp.ctype = "application/json"; resp.body = json;
        }
    } else if (path == "/api/builder/publish" && method == "POST") {
        // Ingest a Snapshot NDJSON line, store the scene, mint an id.
        auto f = parse_form(body);
        std::string snap = f.count("snapshot") ? std::string(f.at("snapshot").as_str()) : "";
        auto [msg, ref] = decode_message(snap);
        if (!ref.ok() || msg.kind != MsgKind::Snapshot) {
            resp.code = 400; resp.ctype = "application/json";
            resp.body = json_encode(JObj{{"error", "expected a snapshot"}});
        } else {
            // The snapshot carries name/duration/theme alongside the nodes.
            std::string name = msg.scene.name;
            int dur = 240; std::string theme = "calm";
            auto [v, r2] = json_decode(snap);
            if (r2.ok()) {
                if (v.has("duration")) dur = (int)v["duration"].as_num();
                if (v.has("theme")) theme = std::string(v["theme"].as_str());
            }
            auto [id, ref2] = store.add_scene(name, theme, dur, std::move(msg.scene));
            if (!ref2.ok()) {
                resp.code = 400; resp.ctype = "application/json";
                resp.body = json_encode(JObj{{"error", ref2.what}});
            } else {
                store.save();
                resp.code = 201; resp.ctype = "application/json";
                resp.body = json_encode(JObj{{"id", id}});
            }
        }
    } else if (path == "/api/render" && method == "POST") {
        // Render a Snapshot to standalone HTML (preview) without storing.
        auto f = parse_form(body);
        std::string snap = f.count("snapshot") ? std::string(f.at("snapshot").as_str()) : "";
        auto [msg, ref] = decode_message(snap);
        if (!ref.ok() || msg.kind != MsgKind::Snapshot) {
            resp.code = 400; resp.ctype = "application/json";
            resp.body = json_encode(JObj{{"error", "expected a snapshot"}});
        } else {
            EmitOptions opt; opt.title = msg.scene.name;
            resp.body = emit_html(msg.scene, opt);
        }
    } else if (path.rfind("/app/", 0) == 0 && method == "GET") {
        std::string id = path.substr(5);
        std::string html = store.render(id);
        if (html.empty()) {
            resp.code = 404; resp.body = "<h1>404 — app not found</h1>";
        } else {
            resp.body = html;
        }
    } else if (path.rfind("/app/", 0) == 0 && method == "DELETE") {
        std::string id = path.substr(5);
        auto ref = store.remove(id);
        resp.ctype = "application/json";
        resp.body = json_encode(JObj{{"ok", ref.ok()}, {"error", ref.what}});
        if (!ref.ok()) resp.code = 404;
    } else {
        resp.code = 405; resp.body = "<h1>405 — method not allowed</h1>";
    }
    return resp.serialize();
}

static void handle(int fd, Store& store) {
    std::vector<char> buf(BUF_SZ);
    int n = recv(fd, buf.data(), BUF_SZ - 1, 0);
    if (n <= 0) { close(fd); return; }
    buf[n] = '\0';
    std::string raw(buf.data(), n);

    // Read the full header block until the blank line. A single recv() may
    // return only a partial header set (curl splits the write); loop, bounded
    // by BUF_SZ, until we see \r\n\r\n. Aviation: bounded read, no infinite loop.
    std::string hdr_block;
    hdr_block.append(raw);
    while (hdr_block.find("\r\n\r\n") == std::string::npos) {
        int got = recv(fd, buf.data(), BUF_SZ - 1, 0);
        if (got <= 0) break;
        buf[got] = '\0';
        hdr_block.append(buf.data(), got);
        if (hdr_block.size() > (size_t)BUF_SZ) {
            auto r = Response{400, "text/plain", "headers too large"};
            auto s = r.serialize(); send(fd, s.data(), s.size(), 0); close(fd); return;
        }
    }

    // Request line.
    auto nl = hdr_block.find("\r\n");
    if (nl == std::string::npos) {
        auto r = Response{400, "text/plain", "bad request"};
        auto s = r.serialize(); send(fd, s.data(), s.size(), 0); close(fd); return;
    }
    std::string reqline = hdr_block.substr(0, nl);
    std::istringstream rl(reqline);
    std::string method, path, ver;
    rl >> method >> path >> ver;

    // Headers -> find Content-Length.
    size_t hdr_end = hdr_block.find("\r\n\r\n");
    int content_len = 0;
    if (hdr_end != std::string::npos) {
        std::string hdr = hdr_block.substr(nl + 2, hdr_end - (nl + 2));
        for (size_t i = 0; i < hdr.size(); ) {
            auto e = hdr.find("\r\n", i);
            // The last header line is terminated by the \r\n\r\n body separator,
            // not its own \r\n — handle a final line with no trailing CRLF.
            if (e == std::string::npos) e = hdr.size();
            auto line = hdr.substr(i, e - i);
            auto c = line.find(':');
            if (c != std::string::npos) {
                std::string k = line.substr(0, c);
                for (auto& ch : k) ch = std::tolower(ch);
                if (k == "content-length") content_len = std::atoi(line.c_str() + c + 1);
            }
            if (e == hdr.size()) break;
            i = e + 2;
        }
    }

    std::string body;
    if (content_len > 0) {
        if (content_len > MAX_BODY) {
            auto r = Response{413, "text/plain", "payload too large"};
            auto s = r.serialize(); send(fd, s.data(), s.size(), 0); close(fd); return;
        }
        // Some body bytes may already be in hdr_block right after the blank line.
        size_t body_start = hdr_end + 4;
        if (hdr_block.size() > body_start) {
            body = hdr_block.substr(body_start, content_len);
        }
        // Body may arrive in subsequent segments — loop until we have it all.
        // Aviation law: bounded read (content_len bytes max), no infinite loop.
        while ((int)body.size() < content_len) {
            int got = recv(fd, buf.data(), BUF_SZ - 1, 0);
            if (got <= 0) break;
            buf[got] = '\0';
            body.append(buf.data(), got);
        }
        if ((int)body.size() > content_len) body.resize(content_len);
    }
    // Read the request line + headers + body above, then hand the parsed
    // (method, path, body) to the pure router. dispatch() does all routing and
    // returns the serialized response; this wrapper just writes it to the socket.
    std::string s = dispatch(method, path, body, store);
    send(fd, s.data(), s.size(), 0);
    close(fd);
}

// Bind a listening socket. Tries `preferred` first; if that port is taken
// (EADDRINUSE) the OS assigns a free one (port 0). Writes the port actually
// bound to *out. Returns the fd, or -1 on a hard failure.
static int bind_any(int preferred, int* out) {
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) { perror("socket"); return -1; }
    int yes = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(preferred);
    if (bind(fd, (sockaddr*)&addr, sizeof(addr)) < 0) {
        if (errno != EADDRINUSE) { perror("bind"); close(fd); return -1; }
        // Preferred port taken — fall back to any available port.
        addr.sin_port = htons(0);
        if (bind(fd, (sockaddr*)&addr, sizeof(addr)) < 0) {
            perror("bind"); close(fd); return -1;
        }
    }
    if (listen(fd, 64) < 0) { perror("listen"); close(fd); return -1; }
    // Recover the port the OS bound (resolves 0 -> assigned).
    sockaddr_in got{};
    socklen_t glen = sizeof(got);
    getsockname(fd, (sockaddr*)&got, &glen);
    *out = ntohs(got.sin_port);
    return fd;
}

#ifndef MUSE_TEST // excluded when compiled into the test harness (it has its own main)
int main(int argc, char** argv) {
    int preferred = 8080;
    if (argc > 1) preferred = std::atoi(argv[1]);

    Store store;
    store.persist_path = "store.json";
    store.seed();

    int port = 0;
    int sfd = bind_any(preferred, &port);
    if (sfd < 0) return 1;

    std::cout << "Muse on http://localhost:" << port << "\n";
    std::cout << "  GET /                landing page\n";
    std::cout << "  GET /store           storefront gallery\n";
    std::cout << "  GET /build           builder entrance\n";
    std::cout << "  GET /build/:id       visual editor (:id = app or \"new\")\n";
    std::cout << "  GET /app/:id         standalone meditation page\n";
    std::cout << "  DELETE /app/:id      remove app\n";
    std::cout << "  GET /api/apps        JSON catalog\n";
    std::cout << "  POST /api/apps       create {name,theme,duration}\n";
    std::cout << "  GET /api/app/:id     scene JSON (editor preload)\n";
    std::cout << "  POST /api/builder/publish  ingest snapshot -> {id}\n";
    std::cout << "  POST /api/render     render snapshot -> HTML preview\n";

    while (true) {
        sockaddr_in cli{};
        socklen_t len = sizeof(cli);
        int cfd = accept(sfd, (sockaddr*)&cli, &len);
        if (cfd < 0) continue;
        // One thread per connection — simple, bounded, no crash isolation lost.
        std::thread([cfd, &store]() { handle(cfd, store); }).detach();
    }
    return 0;
}
#endif // MUSE_TEST
