// The meditation app — defined as IR data, emitted to a standalone page.
//
// This is the product proof: a Scene (data) flows through emit -> a real,
// runnable, zero-dependency web app. No GPU, no build step, no CDN.
#include <fstream>
#include <iostream>

#include "muse/ir.h"
#include "muse/emit.h"

using namespace muse;

// Build the meditation scene. Pure data — every value is a design decision.
static Scene build_meditation_scene() {
    Scene s;
    s.name = "meditation";
    s.version = "1";

    // Root: dark gradient backdrop.
    Node root;
    root.id = NodeId("root");
    root.name = "root";
    root.kind = NodeKind::Stack;
    root.box = {0, 0, 400, 800};
    root.style.fill = {11, 16, 32, 255};     // #0b1020
    root.style.axis = Dir::Vertical;
    s.nodes.push_back(root);
    s.root = NodeId("root");

    // Soft glow behind the breath circle.
    Node glow;
    glow.id = NodeId("glow");
    glow.name = "glow";
    glow.kind = NodeKind::RoundedRect;
    glow.box = {60, 160, 280, 280};
    glow.style.fill = {91, 140, 255, 40};    // faint blue
    glow.style.radius = Radius(140);
    s.nodes.push_back(glow);

    // The breath circle — the animated heart of the app.
    Node circle;
    circle.id = NodeId("circle");
    circle.name = "breath-circle";
    circle.kind = NodeKind::RoundedRect;
    circle.box = {100, 200, 200, 200};
    circle.style.fill = {91, 140, 255, 255}; // #5b8cff
    circle.style.radius = Radius(100);
    s.nodes.push_back(circle);

    // Title.
    Node title;
    title.id = NodeId("title");
    title.name = "title";
    title.kind = NodeKind::Text;
    title.box = {0, 60, 400, 44};
    title.text = "Breathe";
    title.style.font_size = 30;
    title.style.text_color = {232, 236, 255, 255};
    s.nodes.push_back(title);

    // Subtitle.
    Node sub;
    sub.id = NodeId("subtitle");
    sub.name = "subtitle";
    sub.kind = NodeKind::Text;
    sub.box = {0, 520, 400, 28};
    sub.text = "4-minute reset";
    sub.style.font_size = 15;
    sub.style.text_color = {232, 236, 255, 140};
    s.nodes.push_back(sub);

    // Footer hint.
    Node hint;
    hint.id = NodeId("hint");
    hint.name = "hint";
    hint.kind = NodeKind::Text;
    hint.box = {0, 700, 400, 24};
    hint.text = "tap begin";
    hint.style.font_size = 13;
    hint.style.text_color = {232, 236, 255, 90};
    s.nodes.push_back(hint);

    return s;
}

int main() {
    Scene s = build_meditation_scene();
    EmitOptions opt;
    opt.title = "Muse — Meditation";
    opt.duration_seconds = 240;
    opt.motion = true;
    opt.timer = true;

    std::string html = emit_html(s, opt);

    std::string out = std::getenv("MUSE_OUT") ? std::getenv("MUSE_OUT") : "index.html";
    std::ofstream f(out);
    if (!f) { std::cerr << "cannot write " << out << "\n"; return 1; }
    f << html;

    std::cout << "emitted " << out << " (" << html.size() << " bytes)\n";
    std::cout << "nodes: " << s.nodes.size() << "\n";
    return 0;
}
