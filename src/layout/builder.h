// Muse Builder — a fluent DSL for composing IR scenes in C++.
//
// This is the "nuxt-like DX" layer: pages, layouts and components are all
// plain C++ that builds IR data. Composable, readable, compiler-checked.
//
//   Scene s = Page("Muse", Layout::Flow)
//     .root(Stack("root", Dir::Vertical).fill({5,7,15}).padding(Space::Page)
//       .add(Nav())
//       .add(Hero())
//       .add(Footer()))
//     .build();
//
// Every builder owns its children; `build()` flattens pre-order into the
// Scene's flat, identity-addressed node store.
#ifndef MUSE_BUILDER_H
#define MUSE_BUILDER_H

#include "muse/ir.h"

#include <string>
#include <string_view>
#include <vector>

namespace muse {

struct NodeBuilder {
    Node node;
    std::vector<NodeBuilder> kids; // owned children (subtree)

    NodeBuilder() = default;
    explicit NodeBuilder(Node n) : node(std::move(n)) {}

    // --- fluent setters (return *this for chaining) ---
    NodeBuilder& fill(Color c)      { node.style.fill = c; return *this; }
    NodeBuilder& text_color(Color c){ node.style.text_color = c; return *this; }
    NodeBuilder& text(std::string t){ node.text = std::move(t); return *this; }
    NodeBuilder& size(float px)     { node.style.font_size = px; return *this; }
    NodeBuilder& role(TextRole r)   { node.style.text_role = r; return *this; }
    NodeBuilder& radius(float r)    { node.style.radius = Radius(r); return *this; }
    NodeBuilder& radius(Radius r)   { node.style.radius = r; return *this; }
    NodeBuilder& padding(Space s)   { node.style.padding = s; return *this; }
    NodeBuilder& gap(Space s)       { node.style.gap = s; return *this; }
    NodeBuilder& axis(Dir d)        { node.style.axis = d; return *this; }
    NodeBuilder& box(float x,float y,float w,float h){ node.box={x,y,w,h}; return *this; }
    NodeBuilder& w(float w)         { node.box.w = w; return *this; }
    NodeBuilder& h(float h)         { node.box.h = h; return *this; }
    NodeBuilder& cls(std::string c) { node.css_class = std::move(c); return *this; }
    NodeBuilder& border(float w, Color c){ node.style.border_w=w; node.style.border_color=c; return *this; }
    NodeBuilder& src(std::string s) { node.src = std::move(s); return *this; }
    NodeBuilder& href(std::string u){ node.href = std::move(u); return *this; }
    NodeBuilder& visible(bool v)    { node.style.visible = v; return *this; }
    NodeBuilder& font(std::string f){ node.style.font_family = std::move(f); return *this; }
    NodeBuilder& component(std::string t){ node.kind=NodeKind::Component; node.component=std::move(t); return *this; }
    NodeBuilder& wrap(bool w = true)   { if(w) node.css_class = (node.css_class.empty()?"mu-wrap":node.css_class+" mu-wrap"); return *this; }

    // --- composition ---
    // Owns the child; records its identity so the flattened tree stays linked.
    NodeBuilder& add(NodeBuilder child) {
        node.children.push_back(child.node.id);
        kids.push_back(std::move(child));
        return *this;
    }

    // Flatten this subtree pre-order into `out`. Identity-addressed, so order
    // is irrelevant to lookup — pre-order just reads naturally as a layer list.
    void collect(std::vector<Node>& out) const {
        out.push_back(node);
        for (const auto& k : kids) k.collect(out);
    }
};

// --- page builder: a Scene-in-progress with a title + layout mode ---
struct PageBuilder {
    Scene scene;
    PageBuilder(std::string title, Layout layout = Layout::Flow) {
        scene.name = std::move(title);
        scene.layout = layout;
    }
    PageBuilder& root(NodeBuilder r) {
        scene.root = r.node.id;
        r.collect(scene.nodes);
        return *this;
    }
    Scene build() { return std::move(scene); }
};

// --- node factories (free functions read naturally in a .add() chain) ---
inline NodeBuilder Stack(std::string id, Dir axis = Dir::Vertical) {
    Node n; n.id = NodeId(id); n.name = id; n.kind = NodeKind::Stack;
    n.style.axis = axis;
    return NodeBuilder(n);
}
inline NodeBuilder Row(std::string id) { return Stack(id, Dir::Horizontal); }
inline NodeBuilder VStack(std::string id) { return Stack(id, Dir::Vertical); }

inline NodeBuilder Text(std::string id, std::string t = "",
                         TextRole role = TextRole::Body) {
    Node n; n.id = NodeId(id); n.name = id; n.kind = NodeKind::Text;
    n.text = std::move(t);
    n.style.text_role = role;
    n.style.text_color = {232, 236, 255, 255};
    return NodeBuilder(n);
}
// Role-convenience text factories.
inline NodeBuilder Display(std::string id, std::string t) {
    return Text(std::move(id), std::move(t), TextRole::Display);
}
inline NodeBuilder Heading(std::string id, std::string t) {
    return Text(std::move(id), std::move(t), TextRole::Heading);
}
inline NodeBuilder Subheading(std::string id, std::string t) {
    return Text(std::move(id), std::move(t), TextRole::Subheading);
}
inline NodeBuilder Body(std::string id, std::string t) {
    return Text(std::move(id), std::move(t), TextRole::Body);
}
inline NodeBuilder Label(std::string id, std::string t) {
    return Text(std::move(id), std::move(t), TextRole::Label);
}
inline NodeBuilder Tag(std::string id, std::string t) {
    return Text(std::move(id), std::move(t), TextRole::Tag);
}

inline NodeBuilder Rounded(std::string id) {
    Node n; n.id = NodeId(id); n.name = id; n.kind = NodeKind::RoundedRect;
    return NodeBuilder(n);
}
inline NodeBuilder Quad(std::string id) {
    Node n; n.id = NodeId(id); n.name = id; n.kind = NodeKind::Quad;
    return NodeBuilder(n);
}
inline NodeBuilder Image(std::string id, std::string s = "") {
    Node n; n.id = NodeId(id); n.name = id; n.kind = NodeKind::Image;
    n.src = std::move(s);
    return NodeBuilder(n);
}
inline NodeBuilder Component(std::string id, std::string tpl) {
    Node n; n.id = NodeId(id); n.name = id; n.kind = NodeKind::Component;
    n.component = std::move(tpl);
    return NodeBuilder(n);
}

} // namespace muse
#endif // MUSE_BUILDER_H
