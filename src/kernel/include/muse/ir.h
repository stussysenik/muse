// Muse IR — the typed Intermediate Representation. The single source of truth.
//
// Faithful port of the valoric kernel IR. Laws:
//   - Closed enums ONLY. Extending a kind requires updating every exhaustive
//     dispatch (render, emit, layout). The compiler is the gate.
//   - Identity, not position: NodeId names a node across reorders.
//   - State = fold(ledger). The scene is immutable data; time is a pure sample.
#ifndef MUSE_IR_H
#define MUSE_IR_H

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace muse {

// ---------------------------------------------------------------------------
// Branded identities. A NodeId is not a string you can mis-address as a CellId.
// ---------------------------------------------------------------------------
struct NodeId {
    std::string v;
    NodeId() = default;
    /* implicit */ NodeId(std::string_view s) : v(s) {}
    bool operator==(const NodeId& o) const { return v == o.v; }
    bool operator<(const NodeId& o) const { return v < o.v; }
    bool empty() const { return v.empty(); }
};

// ---------------------------------------------------------------------------
// Closed node kinds. The GPU shader, the HTML emitter, and the layout pass all
// dispatch on this set — every switch must be exhaustive, none may default.
// ---------------------------------------------------------------------------
enum class NodeKind : uint8_t {
    Quad,        // primitive_type 0 — generic rect / background
    RoundedRect, // primitive_type 1 — rect with per-corner radius
    Text,        // primitive_type 2 — glyph run via SDF
    Image,       // primitive_type 3 — sampled texture slot
    Stack,       // layout container (flex axis), not directly drawn
    Component,   // reference to a reusable component template
};

// Total dispatch: kind -> shader primitive flag. Exhaustive by construction.
inline uint32_t primitive_type(NodeKind k) {
    switch (k) {
        case NodeKind::Quad:        return 0;
        case NodeKind::RoundedRect: return 1;
        case NodeKind::Text:        return 2;
        case NodeKind::Image:       return 3;
        case NodeKind::Stack:       return 0; // stacks compose; draw as quad bg
        case NodeKind::Component:   return 0; // resolved before draw
    }
    return 0; // unreachable — every variant handled above
}

// ---------------------------------------------------------------------------
// Layout + style values (the small lexicon). Space ranks are names of the
// design-token spacing scale, never raw numbers in the document.
// ---------------------------------------------------------------------------
enum class Dir : uint8_t { Horizontal, Vertical };

// Closed column count: the grid's only integer comes from the enum.
enum class Cols : uint8_t { C2 = 2, C3 = 3, C4 = 4, C6 = 6 };

// Space scale ranks — mirror ds/tokens spacing. A style references a rank.
enum class Space : uint8_t {
    Micro, Inline, Within, GroupPad, Between, Sections, Page
};

// The spacing scale, in px. The single source of truth for the Space ranks —
// emitters and builders reference this, never a bare number.
inline int space_px(Space s) {
    switch (s) {
        case Space::Micro:    return 4;
        case Space::Inline:   return 8;
        case Space::Within:   return 16;
        case Space::GroupPad: return 24;
        case Space::Between:  return 40;
        case Space::Sections: return 72;
        case Space::Page:     return 96;
    }
    return 0; // unreachable — exhaustive
}

// Closed easing set. Every easing is a pure function of normalized progress.
enum class Ease : uint8_t { Linear, In, Out, InOut, Spring };

// Semantic text role — drives the HTML tag the emitter chooses (h1/h2/p/…).
// A style concern that is really document structure, so it lives with text style.
enum class TextRole : uint8_t { Display, Heading, Subheading, Body, Label, Tag };

// Scene-level layout mode. Absolute = the meditation "stage" (positioned
// primitives). Flow = document-flexbox layout for marketing/editorial pages.
enum class Layout : uint8_t { Absolute, Flow };

struct Color {
    uint8_t r = 0, g = 0, b = 0, a = 255;
    bool operator==(const Color& o) const {
        return r==o.r && g==o.g && b==o.b && a==o.a;
    }
};

struct Radius {
    float tl = 0, tr = 0, br = 0, bl = 0;
    explicit Radius(float all = 0) : tl(all), tr(all), br(all), bl(all) {}
    Radius(float t, float r, float b, float l) : tl(t), tr(r), br(b), bl(l) {}
};

struct Bounds {
    float x = 0, y = 0, w = 0, h = 0;
};

// ---------------------------------------------------------------------------
// A styled, positioned node. Identity + kind + box + style + children.
// Children are NodeIds (identity), never indices — reorders don't break them.
// ---------------------------------------------------------------------------
struct NodeStyle {
    Color       fill{};
    Color       border_color{};
    float       border_w = 0;
    Radius      radius{};
    Space       padding = Space::Within;
    Space       gap     = Space::Within;
    Dir         axis    = Dir::Vertical;
    float       font_size = 16;
    Color       text_color{};
    std::string font_family;
    TextRole    text_role = TextRole::Body;
    bool        visible = true;
};

struct Node {
    NodeId              id;
    NodeKind            kind = NodeKind::Quad;
    Bounds              box{};
    NodeStyle           style;
    std::string         text;        // for Text kind
    std::string         src;         // for Image kind
    std::string         href;        // for link-wrapped text (nav, CTA)
    std::string         component;   // for Component kind: template id
    std::vector<NodeId> children;    // identity-ordered
    std::string         name;        // human label for layers panel
    std::string         css_class;   // optional extra class hook for emit/scoping
};

// ---------------------------------------------------------------------------
// The scene: an immutable document tree. Root is identity-addressed.
// ---------------------------------------------------------------------------
struct Scene {
    std::string             version = "1";
    NodeId                  root;
    std::vector<Node>       nodes;       // flat node store
    std::string             name;
    Layout                  layout = Layout::Absolute;

    // Identity lookup — O(n); scenes are small (hundreds, not millions).
    const Node* find(const NodeId& id) const {
        for (const auto& n : nodes) if (n.id == id) return &n;
        return nullptr;
    }
    Node* find(const NodeId& id) {
        for (auto& n : nodes) if (n.id == id) return &n;
        return nullptr;
    }
};

} // namespace muse
#endif // MUSE_IR_H
