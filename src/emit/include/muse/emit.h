// Muse emit — IR to target. The HTML target produces a zero-dependency
// standalone page (no CDN, no build step): the deployable artifact.
//
// Aviation law: emit is a pure function of (Scene, options). No IO, no global
// state. Every NodeKind is handled exhaustively — an unhandled kind is a gap,
// never a silent default.
#ifndef MUSE_EMIT_H
#define MUSE_EMIT_H

#include "muse/ir.h"
#include "muse/anim.h"
#include "builder.h"

#include <functional>
#include <sstream>
#include <string>

namespace muse {

struct EmitOptions {
    bool motion = true;        // include the breathing animation
    bool timer = true;         // include the session timer
    int  duration_seconds = 240; // default session length
    std::string title = "Muse — Meditation";
    // Component registry hook: resolve(name) -> NodeBuilder that OWNS its
    // subtree. A nullptr means Component nodes render as an unresolved
    // placeholder (aviation: never crash).
    const std::function<NodeBuilder(const std::string&)>* resolve = nullptr;
};

// Semantic tag for a text role. Exhaustive over TextRole.
inline const char* text_tag(TextRole r) {
    switch (r) {
        case TextRole::Display:    return "h1";
        case TextRole::Heading:    return "h2";
        case TextRole::Subheading: return "h3";
        case TextRole::Body:       return "p";
        case TextRole::Label:      return "span";
        case TextRole::Tag:        return "span";
    }
    return "span"; // unreachable — exhaustive
}

// Escape text for safe HTML body content.
inline std::string html_escape(std::string_view s) {
    std::string o;
    o.reserve(s.size());
    for (char c : s) {
        switch (c) {
            case '&': o += "&amp;"; break;
            case '<': o += "&lt;"; break;
            case '>': o += "&gt;"; break;
            case '"': o += "&quot;"; break;
            case '\'': o += "&#39;"; break;
            default: o += c; break;
        }
    }
    return o;
}

inline std::string css_color(const Color& c) {
    char buf[16];
    std::snprintf(buf, sizeof(buf), "#%02x%02x%02x", c.r, c.g, c.b);
    return buf;
}
inline std::string css_rgba(const Color& c) {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "rgba(%u,%u,%u,%.3f)",
                  c.r, c.g, c.b, c.a / 255.0);
    return buf;
}

// Emit a single node's HTML. Exhaustive over NodeKind.
inline std::string emit_node(const Node& n, const EmitOptions& opt) {
    std::ostringstream o;
    std::string cls = "mu-node mu-" + std::string(
        n.kind == NodeKind::Text ? "text" :
        n.kind == NodeKind::RoundedRect ? "rounded" :
        n.kind == NodeKind::Image ? "image" :
        n.kind == NodeKind::Stack ? "stack" : "quad");

    o << "<div class=\"" << cls << "\" data-id=\"" << n.id.v << "\" style=\""
      << "position:absolute;"
      << "left:" << n.box.x << "px;"
      << "top:" << n.box.y << "px;"
      << "width:" << n.box.w << "px;"
      << "height:" << n.box.h << "px;"
      << "background:" << css_color(n.style.fill) << ";"
      << "border-radius:" << n.style.radius.tl << "px;"
      << "opacity:" << (n.style.visible ? "1" : "0") << ";"
      << "\">";

    if (n.kind == NodeKind::Text) {
        o << "<span style=\"color:" << css_color(n.style.text_color) << ";"
          << "font-size:" << n.style.font_size << "px;"
          << "line-height:" << n.box.h << "px;"
          << "text-align:center;display:block;"
          << (n.style.font_family.empty() ? "" : "font-family:" + n.style.font_family + ";")
          << "\">" << html_escape(n.text) << "</span>";
    }
    o << "</div>";
    return o.str();
}

// --- Flow mode: document-flexbox layout for marketing / editorial pages. ---
// Respects the tree (root -> children), emits semantic HTML + flex containers.
// Absolute emit_node above is untouched — meditation stages still use it.

inline std::string flow_css() {
    return R"css(*{box-sizing:border-box;margin:0;padding:0;}
html,body{height:100%;}
body{font-family:-apple-system,BlinkMacSystemFont,'Segoe UI',Inter,Helvetica,Arial,sans-serif;
background:#05070f;color:#e8ecff;line-height:1.5;-webkit-font-smoothing:antialiased;}
a{color:inherit;text-decoration:none;}
.mu-flow{display:flex;}
.mu-flow[data-axis="h"]{flex-direction:row;}
.mu-flow[data-axis="v"]{flex-direction:column;}
.mu-wrap{flex-wrap:wrap;}
.mu-tag{display:inline-block;padding:3px 10px;border-radius:999px;font-size:11px;
letter-spacing:0.08em;text-transform:uppercase;background:rgba(255,255,255,0.08);
border:1px solid rgba(255,255,255,0.12);color:rgba(232,236,255,0.7);}
.mu-label{display:inline-block;font-size:11px;letter-spacing:0.10em;text-transform:uppercase;
color:rgba(232,236,255,0.5);}
.mu-btn{display:inline-flex;align-items:center;gap:8px;padding:12px 22px;border-radius:999px;
font-size:15px;font-weight:600;cursor:pointer;border:1px solid rgba(255,255,255,0.14);
background:rgba(255,255,255,0.06);color:#e8ecff;transition:background .2s,transform .1s;
backdrop-filter:blur(8px);}
.mu-btn:hover{background:rgba(255,255,255,0.12);}
.mu-btn:active{transform:scale(0.97);}
.mu-btn-primary{background:#5b8cff;color:#fff;border-color:transparent;}
.mu-btn-primary:hover{background:#6f99ff;}
@keyframes breathe{0%,100%{transform:scale(0.55);}50%{transform:scale(1);}}
)css";
}

inline void emit_node_flow(const Scene& s, const Node& n, const EmitOptions& opt,
                           std::ostringstream& o);

// Recursively emit a flow node and its children. Containers open/close a flex
// box; leaves emit a semantic tag styled from the node's box/style.
inline void emit_tree_flow(const Scene& s, const Node& n, const EmitOptions& opt,
                           std::ostringstream& o) {
    if (!n.style.visible) return;

    // Component: resolve via registry into a NodeBuilder that owns its subtree,
    // flatten it into a temp scene (so descendants are identity-findable), then
    // emit that fragment in our place. Nested components resolve recursively.
    if (n.kind == NodeKind::Component && opt.resolve) {
        NodeBuilder frag = (*opt.resolve)(n.component);
        Scene tmp; tmp.root = frag.node.id; tmp.layout = Layout::Flow;
        frag.collect(tmp.nodes);
        const Node* r = tmp.find(tmp.root);
        if (r) emit_tree_flow(tmp, *r, opt, o);
        return;
    }

    if (n.kind == NodeKind::Stack) {
        o << "<section class=\"mu-flow" << (n.css_class.empty() ? "" : " " + n.css_class)
          << "\" data-axis=\"" << (n.style.axis == Dir::Horizontal ? "h" : "v")
          << "\" style=\""
          << "gap:" << space_px(n.style.gap) << "px;"
          << "padding:" << space_px(n.style.padding) << "px;"
          << "background:" << css_color(n.style.fill) << ";"
          << "border-radius:" << n.style.radius.tl << "px;";
        if (n.box.w) o << "width:" << n.box.w << "px;margin-inline:auto;";
        if (n.box.h) o << "min-height:" << n.box.h << "px;";
        o << "\">";
        for (const auto& cid : n.children) {
            const Node* c = s.find(cid);
            if (c) emit_tree_flow(s, *c, opt, o);
        }
        o << "</section>";
        return;
    }

    if (n.kind == NodeKind::Text) {
        const char* tag = text_tag(n.style.text_role);
        std::string cls;
        if (n.style.text_role == TextRole::Tag) cls = "mu-tag";
        else if (n.style.text_role == TextRole::Label) cls = "mu-label";
        if (!n.css_class.empty()) cls += (cls.empty() ? "" : " ") + n.css_class;
        o << "<" << tag << (cls.empty() ? "" : " class=\"" + cls + "\"") << " style=\""
          << "color:" << css_color(n.style.text_color) << ";"
          << "font-size:" << n.style.font_size << "px;";
        if (n.style.text_role == TextRole::Display)
            o << "letter-spacing:-0.03em;line-height:1.02;font-weight:700;";
        else if (n.style.text_role == TextRole::Heading)
            o << "letter-spacing:-0.02em;line-height:1.1;font-weight:600;";
        if (n.box.w) o << "max-width:" << n.box.w << "px;";
        o << "\">";
        if (!n.href.empty()) o << "<a href=\"" << html_escape(n.href) << "\" style=\"color:inherit;text-decoration:none;\">";
        o << html_escape(n.text);
        if (!n.href.empty()) o << "</a>";
        o << "</" << tag << ">";
        return;
    }

    if (n.kind == NodeKind::Image) {
        o << "<img src=\"" << html_escape(n.src) << "\" alt=\"" << html_escape(n.name)
          << "\" style=\"width:100%;height:100%;object-fit:cover;display:block;"
          << "border-radius:" << n.style.radius.tl << "px;\" />";
        return;
    }

    // Quad / RoundedRect: a styled surface (card / band / glow). In flow mode
    // a surface can also be a container (e.g. a button wrapping a label), so we
    // recurse into children and lay them out in a centered flex column.
    o << "<div class=\"mu-surface" << (n.css_class.empty() ? "" : " " + n.css_class)
      << "\" style=\"width:100%;"
      << "min-height:" << n.box.h << "px;"
      << "background:" << css_color(n.style.fill) << ";"
      << "border-radius:" << n.style.radius.tl << "px;"
      << "border:" << n.style.border_w << "px solid " << css_color(n.style.border_color) << ";"
      << "display:flex;flex-direction:column;align-items:center;justify-content:center;";
    if (n.box.w) o << "width:" << n.box.w << "px;";
    o << "\">";
    for (const auto& cid : n.children) {
        const Node* c = s.find(cid);
        if (c) emit_tree_flow(s, *c, opt, o);
    }
    o << "</div>";
}

// Forward-declared: single flow node used by callers that want a fragment.
inline void emit_node_flow(const Scene& s, const Node& n, const EmitOptions& opt,
                           std::ostringstream& o) {
    emit_tree_flow(s, n, opt, o);
}

// Emit the full standalone page. Pure: Scene + options -> complete HTML string.
// Dispatches on Scene::layout — Absolute (stage) or Flow (document).
inline std::string emit_html(const Scene& s, const EmitOptions& opt) {
    if (s.layout == Layout::Flow) {
        std::ostringstream o;
        o << "<!doctype html>\n<html lang=\"en\"><head><meta charset=\"utf-8\">\n"
          << "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">\n"
          << "<title>" << html_escape(opt.title) << "</title>\n"
          << "<style>\n" << flow_css() << "</style>\n</head>\n<body>\n";
        const Node* root = s.find(s.root);
        if (root) emit_tree_flow(s, *root, opt, o);
        o << "\n</body></html>\n";
        return o.str();
    }
    // --- Absolute mode below: unchanged meditation-stage path. ---
    std::ostringstream o;
    o << "<!doctype html>\n<html lang=\"en\"><head><meta charset=\"utf-8\">\n"
      << "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">\n"
      << "<title>" << html_escape(opt.title) << "</title>\n"
      << "<style>\n"
      << "*{box-sizing:border-box;margin:0;padding:0;}\n"
      << "html,body{height:100%;}\n"
      << "body{font-family:-apple-system,BlinkMacSystemFont,'Segoe UI',Inter,Helvetica,Arial,sans-serif;"
      << "background:#05070f;color:#e8ecff;overflow:hidden;"
      << "display:flex;align-items:center;justify-content:center;}\n"
      << "#stage{position:relative;width:400px;height:800px;max-width:100vw;max-height:100vh;"
      << "transform-origin:center center;}\n"
      << "@media(max-width:420px){#stage{transform:scale(calc(100vw/400));}}\n"
      << ".mu-node{will-change:transform,opacity;}\n"
      << ".mu-rounded{display:flex;align-items:center;justify-content:center;}\n"
      << ".mu-text{font-weight:500;letter-spacing:0.02em;}\n"
      << ".mu-quad{border-radius:16px;}\n"
      << "#hud{position:fixed;left:0;right:0;bottom:28px;display:flex;gap:10px;"
      << "justify-content:center;align-items:center;z-index:10;}\n"
      << ".btn{appearance:none;border:1px solid rgba(255,255,255,0.14);"
      << "background:rgba(255,255,255,0.06);color:#e8ecff;font-size:14px;"
      << "padding:10px 18px;border-radius:999px;cursor:pointer;backdrop-filter:blur(8px);"
      << "transition:background .2s,transform .1s;}\n"
      << ".btn:hover{background:rgba(255,255,255,0.12);}\n"
      << ".btn:active{transform:scale(0.97);}\n"
      << "#time{position:fixed;top:24px;left:0;right:0;text-align:center;"
      << "font-variant-numeric:tabular-nums;font-size:14px;letter-spacing:0.18em;"
      << "text-transform:uppercase;color:rgba(232,236,255,0.6);z-index:10;}\n"
      << "#phase{position:fixed;top:48px;left:0;right:0;text-align:center;"
      << "font-size:12px;letter-spacing:0.3em;text-transform:uppercase;"
      << "color:rgba(232,236,255,0.4);z-index:10;}\n";

    if (opt.motion) {
        o << "@keyframes breathe{0%,100%{transform:scale(0.55);}50%{transform:scale(1);}}\n"
          << ".mu-rounded{animation:breathe 8s ease-in-out infinite;}\n";
    }
    o << "</style>\n</head>\n<body>\n<div id=\"time\">" << (opt.duration_seconds / 60) << ":00</div>\n"
      << "<div id=\"phase\">inhale</div>\n"
      << "<div id=\"stage\">\n";

    // Emit nodes in document order. Stacks/quads/rounded/text all handled.
    for (const auto& n : s.nodes) {
        o << emit_node(n, opt) << "\n";
    }

    o << "</div>\n";
    if (opt.timer) {
        o << "<div id=\"hud\">\n"
          << "<button class=\"btn\" id=\"start\">Begin</button>\n"
          << "<button class=\"btn\" id=\"reset\">Reset</button>\n"
          << "</div>\n";
    }
    o << "<script>\n"
      << "const DURATION=" << opt.duration_seconds << ";\n"
      << "let left=DURATION,rid=null,running=false;\n"
      << "const el=document.getElementById('time'),"
      << "phase=document.getElementById('phase');\n"
      << "function fmt(s){const m=Math.floor(s/60),x=Math.floor(s%60);"
      << "return m+':'+(x<10?'0':'')+x;}\n"
      << "const PHASES=['inhale','hold','exhale','rest'];\n"
      << "function tick(){if(!running)return;left=Math.max(0,left-1);el.textContent=fmt(left);"
      << "const p=Math.floor(((DURATION-left)/2)%4);phase.textContent=PHASES[p];"
      << "if(left===0){running=false;document.getElementById('start').textContent='Begin';"
      << "clearInterval(rid);}}\n"
      << "document.getElementById('start').onclick=function(){"
      << "if(running){running=false;clearInterval(rid);this.textContent='Resume';return;}"
      << "if(left<=0)left=DURATION;running=true;rid=setInterval(tick,1000);"
      << "this.textContent='Pause';};\n"
      << "document.getElementById('reset').onclick=function(){"
      << "running=false;clearInterval(rid);left=DURATION;el.textContent=fmt(left);"
      << "phase.textContent='inhale';document.getElementById('start').textContent='Begin';};\n"
      << "el.textContent=fmt(left);\n"
      << "</script>\n</body></html>\n";
    return o.str();
}

} // namespace muse
#endif // MUSE_EMIT_H
