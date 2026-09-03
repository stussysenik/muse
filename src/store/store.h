// Muse store — a catalog of generated meditation apps.
//
// Each app is IR data (a Scene) plus metadata. The store is the "v0 for
// meditation apps": browse, create, manage. In-memory catalog, optionally
// persisted to a JSON document. Aviation law: every mutation returns a Refusal
// on failure, never throws.
#ifndef MUSE_STORE_H
#define MUSE_STORE_H

#include "muse/ir.h"
#include "muse/emit.h"
#include "muse/json.h"

#include <chrono>
#include <fstream>
#include <map>
#include <random>
#include <sstream>
#include <string>
#include <string_view>

namespace muse {

struct AppMeta {
    std::string id;
    std::string name;
    std::string tagline;
    int         duration_sec = 240;
    std::string theme;          // "calm","focus","sleep","reset"
    int64_t     created_at = 0; // epoch seconds
};

struct Store {
    std::map<std::string, AppMeta> meta;
    std::map<std::string, Scene>   scenes;
    std::string                    persist_path;

    static int64_t now() {
        return std::chrono::duration_cast<std::chrono::seconds>(
            std::chrono::system_clock::now().time_since_epoch()).count();
    }

    static std::string gen_id() {
        static const char* words[] = {"calm","drift","still","breathe","quiet",
            "gentle","soft","ease","flow","hush","lucid","mellow","pause",
            "serene","tide","aurora","ember","velvet","cinder","wisp"};
        static std::mt19937 rng((uint32_t)now());
        std::uniform_int_distribution<int> w(0, 19), n(100, 999);
        return words[w(rng)] + std::to_string(n(rng));
    }

    // Seed the catalog with a few hand-designed meditation apps.
    void seed() {
        add("Breathe", "A simple 4-minute box-breathing reset.", "reset", 240,
            {11,16,32}, {91,140,255}, 30, "Breathe");
        add("Drift Off", "Slow exhale-biased rhythm for falling asleep.", "sleep", 600,
            {10,12,28}, {120,110,200}, 24, "Drift");
        add("Focus", "Sharp inhale, short hold — for deep work.", "focus", 300,
            {8,18,18}, {80,200,180}, 28, "Focus");
        add("Tide", "Oceanic 8-second cycles, no holds.", "calm", 480,
            {10,20,40}, {90,160,220}, 26, "Tide");
    }

    std::string add(const std::string& name, const std::string& tagline,
             const std::string& theme, int dur,
             Color bg, Color accent, float font_size,
             const std::string& title_text)
    {
        std::string id = gen_id();
        AppMeta m{id, name, tagline, dur, theme, now()};

        Scene s;
        s.name = id;
        Node root; root.id = NodeId("root"); root.name = "root";
        root.kind = NodeKind::Stack; root.box = {0,0,400,800};
        root.style.fill = bg;
        s.nodes.push_back(root); s.root = NodeId("root");

        Node glow; glow.id = NodeId("glow"); glow.name = "glow";
        glow.kind = NodeKind::RoundedRect; glow.box = {60,160,280,280};
        glow.style.fill = {accent.r, accent.g, accent.b, 40};
        glow.style.radius = Radius(140);
        s.nodes.push_back(glow);

        Node circle; circle.id = NodeId("circle"); circle.name = "breath";
        circle.kind = NodeKind::RoundedRect; circle.box = {100,200,200,200};
        circle.style.fill = accent; circle.style.radius = Radius(100);
        s.nodes.push_back(circle);

        Node title; title.id = NodeId("title"); title.name = "title";
        title.kind = NodeKind::Text; title.box = {0,60,400,44};
        title.text = title_text; title.style.font_size = font_size;
        title.style.text_color = {232,236,255,255};
        s.nodes.push_back(title);

        Node sub; sub.id = NodeId("subtitle"); sub.name = "subtitle";
        sub.kind = NodeKind::Text; sub.box = {0,520,400,28};
        sub.text = tagline; sub.style.font_size = 15;
        sub.style.text_color = {232,236,255,140};
        s.nodes.push_back(sub);

        Node hint; hint.id = NodeId("hint"); hint.name = "hint";
        hint.kind = NodeKind::Text; hint.box = {0,700,400,24};
        hint.text = "tap begin"; hint.style.font_size = 13;
        hint.style.text_color = {232,236,255,90};
        s.nodes.push_back(hint);

        meta[id] = m;
        scenes[id] = std::move(s);
        return id;
    }

    // Create a new app from a minimal spec. Returns the new id, or "" + refusal.
    std::pair<std::string, Refusal> create(const std::string& name,
                                           const std::string& theme,
                                           int dur) {
        if (name.empty()) return {"", {"create","name required"}};
        if (dur < 30 || dur > 3600) return {"", {"create","duration 30..3600"}};
        struct Palette { Color bg; Color accent; const char* label; };
        Palette p{};
        if (theme == "sleep")       p = {{10,12,28},{120,110,200},"Drift"};
        else if (theme == "focus")  p = {{8,18,18},{80,200,180},"Focus"};
        else if (theme == "calm")   p = {{10,20,40},{90,160,220},"Calm"};
        else                         p = {{11,16,32},{91,140,255},"Breathe"};
        std::string id = add(name, theme + " meditation", theme, dur, p.bg, p.accent, 28, p.label);
        return {id, Refusal::none()};
    }

    // Store a prebuilt scene (from the visual editor). The caller owns the IR;
    // the store takes ownership and mints an id + metadata. Returns id/refusal.
    std::pair<std::string, Refusal> add_scene(const std::string& name,
                                              const std::string& theme,
                                              int dur, Scene sc) {
        if (name.empty()) return {"", {"add_scene","name required"}};
        if (dur < 30 || dur > 3600) return {"", {"add_scene","duration 30..3600"}};
        std::string id = gen_id();
        AppMeta m{id, name, theme + " meditation", dur, theme, now()};
        meta[id] = m;
        scenes[id] = std::move(sc);
        save();
        return {id, Refusal::none()};
    }

    // Export a scene as a Snapshot NDJSON line (for the editor to load/edit).
    // Returns "" if not found.
    std::string scene_json(const std::string& id) const {
        auto it = scenes.find(id);
        if (it == scenes.end()) return "";
        const Scene& s = it->second;
        JObj snap; snap["tag"] = std::string("snapshot");
        snap["name"] = s.name;
        JArr nodes;
        for (const auto& n : s.nodes) {
            JObj o;
            o["id"] = n.id.v; o["name"] = n.name;
            o["kind"] = n.kind == NodeKind::RoundedRect ? "rounded"
                       : n.kind == NodeKind::Text ? "text"
                       : n.kind == NodeKind::Image ? "image"
                       : n.kind == NodeKind::Stack ? "stack"
                       : n.kind == NodeKind::Component ? "component" : "quad";
            o["x"] = n.box.x; o["y"] = n.box.y;
            o["w"] = n.box.w; o["h"] = n.box.h;
            char hex[8]; std::snprintf(hex,sizeof(hex),"#%02x%02x%02x",n.style.fill.r,n.style.fill.g,n.style.fill.b);
            o["fill"] = std::string(hex);
            o["radius"] = n.style.radius.tl;
            o["font"] = n.style.font_size;
            char tcol[8]; std::snprintf(tcol,sizeof(tcol),"#%02x%02x%02x",n.style.text_color.r,n.style.text_color.g,n.style.text_color.b);
            o["color"] = std::string(tcol);
            o["axis"] = (n.style.axis == Dir::Horizontal) ? std::string("h") : std::string("v");
            o["visible"] = n.style.visible;
            if (!n.text.empty()) o["text"] = n.text;
            if (!n.src.empty()) o["src"] = n.src;
            JArr ch; for (const auto& c : n.children) ch.push_back(c.v);
            o["children"] = ch;
            nodes.push_back(o);
        }
        snap["nodes"] = nodes;
        return json_encode(snap);
    }

    Refusal remove(const std::string& id) {
        if (!meta.count(id)) return {"remove","no app "+id};
        meta.erase(id); scenes.erase(id);
        save();
        return Refusal::none();
    }

    // Emit one app's standalone page.
    std::string render(const std::string& id) const {
        auto it = scenes.find(id);
        if (it == scenes.end()) return "";
        auto m = meta.at(id);
        EmitOptions opt;
        opt.title = m.name + " — Muse";
        opt.duration_seconds = m.duration_sec;
        return emit_html(it->second, opt);
    }

    // JSON catalog for the storefront.
    std::string catalog_json() const {
        JArr arr;
        for (auto& [id, m] : meta) {
            JObj o;
            o["id"] = m.id; o["name"] = m.name; o["tagline"] = m.tagline;
            o["theme"] = m.theme; o["duration"] = (double)m.duration_sec;
            o["created"] = (double)m.created_at;
            arr.push_back(o);
        }
        return json_encode(arr);
    }

    void save() const {
        if (persist_path.empty()) return;
        JObj doc;
        JArr arr;
        for (auto& [id, m] : meta) {
            JObj o; o["id"]=m.id; o["name"]=m.name; o["tagline"]=m.tagline;
            o["theme"]=m.theme; o["duration"]=(double)m.duration_sec;
            o["created"]=(double)m.created_at; arr.push_back(o);
        }
        doc["apps"] = arr;
        std::ofstream f(persist_path);
        f << json_encode(doc);
    }
};

} // namespace muse
#endif // MUSE_STORE_H
