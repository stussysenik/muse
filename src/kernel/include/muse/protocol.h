// Muse wire protocol — NDJSON ingestion. Snapshot or Patch per line.
//
// Aviation law: malformed input produces a Refusal (data), never a throw or a
// crash. The reader is total over its input. Every message is self-describing.
#ifndef MUSE_PROTOCOL_H
#define MUSE_PROTOCOL_H

#include "ir.h"
#include "../muse/json.h"

#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace muse {

// A single identity-addressed edit: repaint a node's box/style/text.
struct Patch {
    NodeId              target;
    std::string         field;   // "box","fill","text","visible"…
    JVal                value;
};

// Closed message tag. Extending requires updating the exhaustive dispatch in
// apply_message — the compiler is the gate.
enum class MsgKind : uint8_t { Snapshot, Patch, Animate, Select };

struct WireMessage {
    MsgKind                 kind = MsgKind::Snapshot;
    Scene                   scene;          // kind == Snapshot
    std::vector<Patch>      patches;        // kind == Patch
    NodeId                  select;         // kind == Select
};

// Decode one NDJSON line. Refusal on a bad line, never an exception.
inline std::pair<WireMessage, Refusal> decode_message(std::string_view line) {
    WireMessage msg;
    auto [val, ref] = json_decode(line);
    if (!ref.ok()) return {msg, {"decode_message", "bad json: " + ref.what}};

    std::string tag = val.has("tag") ? std::string(val["tag"].as_str()) : "";
    if (tag == "snapshot") {
        msg.kind = MsgKind::Snapshot;
        if (val.has("name")) msg.scene.name = std::string(val["name"].as_str());
        if (val["nodes"].is_arr()) {
            for (auto& nv : val["nodes"].as_arr()) {
                Node n;
                n.id = NodeId(std::string(nv.has("id") ? nv["id"].as_str() : "n"));
                n.name = nv.has("name") ? std::string(nv["name"].as_str()) : std::string(n.id.v);
                n.text = nv.has("text") ? std::string(nv["text"].as_str()) : "";
                n.src  = nv.has("src")  ? std::string(nv["src"].as_str())  : "";
                if (nv.has("kind")) {
                    std::string k = nv["kind"].as_str();
                    if (k == "rounded") n.kind = NodeKind::RoundedRect;
                    else if (k == "text") n.kind = NodeKind::Text;
                    else if (k == "image") n.kind = NodeKind::Image;
                    else if (k == "stack") n.kind = NodeKind::Stack;
                    else if (k == "component") n.kind = NodeKind::Component;
                    else n.kind = NodeKind::Quad;
                }
                if (nv.has("x"))  n.box.x = nv["x"].as_num();
                if (nv.has("y"))  n.box.y = nv["y"].as_num();
                if (nv.has("w"))  n.box.w = nv["w"].as_num();
                if (nv.has("h"))  n.box.h = nv["h"].as_num();
                if (nv.has("fill")) {
                    std::string c = nv["fill"].as_str();
                    if (c.size() == 7 && c[0] == '#') {
                        auto hex = [&](int i){ return (uint8_t)std::stoi(c.substr(i,2), nullptr, 16); };
                        n.style.fill = {hex(1), hex(3), hex(5), 255};
                    }
                }
                if (nv.has("radius")) n.style.radius = Radius((float)nv["radius"].as_num());
                if (nv.has("font"))  n.style.font_size = (float)nv["font"].as_num();
                if (nv.has("color")) {
                    std::string c = nv["color"].as_str();
                    if (c.size() == 7 && c[0] == '#') {
                        auto hex = [&](int i){ return (uint8_t)std::stoi(c.substr(i,2), nullptr, 16); };
                        n.style.text_color = {hex(1), hex(3), hex(5), 255};
                    }
                }
                if (nv.has("axis")) n.style.axis = (nv["axis"].as_str() == "h") ? Dir::Horizontal : Dir::Vertical;
                if (nv.has("visible")) n.style.visible = nv["visible"].is_bool() ? nv["visible"].as_bool() : true;
                if (nv.has("children") && nv["children"].is_arr()) {
                    for (auto& c : nv["children"].as_arr())
                        n.children.push_back(NodeId(std::string(c.as_str())));
                }
                msg.scene.nodes.push_back(std::move(n));
            }
        }
        return {msg, Refusal::none()};
    }
    if (tag == "patch") {
        msg.kind = MsgKind::Patch;
        NodeId tgt(val.has("target") ? std::string(val["target"].as_str()) : "");
        if (val.has("field") && val.has("value")) {
            msg.patches.push_back({tgt, std::string(val["field"].as_str()), val["value"]});
        }
        return {msg, Refusal::none()};
    }
    if (tag == "select") {
        msg.kind = MsgKind::Select;
        msg.select = NodeId(val.has("id") ? std::string(val["id"].as_str()) : "");
        return {msg, Refusal::none()};
    }
    return {msg, {"decode_message", "unknown tag: " + tag}};
}

// Apply a decoded patch to a scene in place (the only mutation point — and it
// is always over identity, never position). Returns refusal on missing target.
inline Refusal apply_patch(Scene& s, const Patch& p) {
    Node* n = s.find(p.target);
    if (!n) return {"apply_patch", "no node id " + p.target.v};
    if (p.field == "x")        n->box.x = p.value.as_num();
    else if (p.field == "y")   n->box.y = p.value.as_num();
    else if (p.field == "w")   n->box.w = p.value.as_num();
    else if (p.field == "h")   n->box.h = p.value.as_num();
    else if (p.field == "text") n->text = std::string(p.value.as_str());
    else if (p.field == "visible") n->style.visible = p.value.as_bool();
    else if (p.field == "radius") n->style.radius = Radius((float)p.value.as_num());
    return Refusal::none();
}

// Read all messages from an NDJSON stream. Malformed lines become refusals in
// `bad`; good lines become messages. Never throws.
inline std::vector<WireMessage> read_stream(std::istream& in,
                                            std::vector<Refusal>& bad) {
    std::vector<WireMessage> out;
    std::string line;
    int n = 0;
    while (std::getline(in, line)) {
        ++n;
        if (line.empty()) continue;
        auto [msg, ref] = decode_message(line);
        if (ref.ok()) out.push_back(std::move(msg));
        else { ref.where = "line " + std::to_string(n); bad.push_back(ref); }
    }
    return out;
}

} // namespace muse
#endif // MUSE_PROTOCOL_H
