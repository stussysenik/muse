// The visual editor — an interactive canvas app served by the kernel.
//
// The editor is a static HTML asset (static/editor.html): a real file you can
// edit with normal tooling, not a giant C++ string literal. The kernel reads
// it and injects the scene to edit via placeholder substitution — the same way
// a server-rendered template works. The scene lives in JS, renders to a 400x800
// canvas, and on Publish is serialized to a Snapshot NDJSON line and POSTed to
// /api/builder/publish, where the C++ protocol decoder ingests it.
#ifndef MUSE_PAGE_EDITOR_H
#define MUSE_PAGE_EDITOR_H

#include "muse/json.h"
#include <fstream>
#include <sstream>
#include <string>

using namespace muse;

// Read the editor template and inject the preloaded scene + metadata.
// Placeholders: __PRELOAD__ (JSON string or "null"), __NAME__, __THEME__,
// __DUR__. Missing template -> a compact inline fallback (aviation: never 500).
inline std::string build_editor(const std::string& preload,
                                const std::string& app_name,
                                const std::string& app_theme,
                                int app_duration) {
    std::ifstream f("static/editor.html");
    std::string html;
    if (f) { std::ostringstream ss; ss << f.rdbuf(); html = ss.str(); }

    if (html.empty()) {
        // Minimal fallback so the builder still works even without the asset.
        html = "<!doctype html><html><head><title>Builder</title></head><body>"
               "<h1>Muse Builder</h1><p>editor.html missing.</p></body></html>";
    }

    // JSON-encode the preload so it is a valid JS string literal.
    std::string preload_js;
    if (preload.empty()) {
        preload_js = "null";
    } else {
        auto [v, r] = json_decode(preload);
        (void)v;
        preload_js = r.ok() ? json_encode(JVal(preload)) : "null";
    }

    auto replace = [&](const std::string& key, const std::string& val) {
        auto p = html.find(key);
        if (p != std::string::npos) html.replace(p, key.size(), val);
    };
    replace("__PRELOAD__", preload_js);
    replace("__NAME__", app_name);
    replace("__THEME__", app_theme);
    replace("__DUR__", std::to_string(app_duration));
    return html;
}

#endif // MUSE_PAGE_EDITOR_H