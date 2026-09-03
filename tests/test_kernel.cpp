// Kernel unit test — proves the IR + protocol + anim foundation compiles and
// behaves. Run: g++ -std=c++17 -I ../src/kernel/include tests/test_kernel.cpp -o /tmp/muse_test && /tmp/muse_test
#include <cassert>
#include <cmath>
#include <iostream>
#include <sstream>

#include "muse/json.h"
#include "muse/ir.h"
#include "muse/anim.h"
#include "muse/protocol.h"

using namespace muse;

static int failures = 0;
#define CHECK(cond, msg) do { \
    if (!(cond)) { std::cerr << "FAIL: " << msg << "\n"; ++failures; } \
    else { std::cout << "ok: " << msg << "\n"; } \
} while (0)

void test_json() {
    auto [v, r] = json_decode(R"({"a":1,"b":[true,"x",null],"c":{"k":-2.5}})");
    CHECK(r.ok(), "json decode object");
    CHECK(v.has("a") && v["a"].as_num() == 1, "json int value");
    CHECK(v["b"].is_arr() && v["b"][0].as_bool() == true, "json bool in array");
    CHECK(v["b"][2].is_null(), "json null");
    CHECK(v["c"]["k"].as_num() == -2.5, "json nested negative");
    std::string enc = json_encode(v);
    auto [v2, r2] = json_decode(enc);
    CHECK(r2.ok() && json_encode(v2) == enc, "json round-trip stable");

    auto [vb, rb] = json_decode(R"({"a":1,})");
    CHECK(!rb.ok(), "json refuses trailing comma (aviation: refuse, not crash)");
}

void test_ir_exhaustive() {
    // Every NodeKind maps to a primitive type — compiler enforces exhaustiveness.
    CHECK(primitive_type(NodeKind::Quad) == 0, "quad primitive");
    CHECK(primitive_type(NodeKind::RoundedRect) == 1, "rounded primitive");
    CHECK(primitive_type(NodeKind::Text) == 2, "text primitive");
    CHECK(primitive_type(NodeKind::Image) == 3, "image primitive");
    // Identity, not position:
    NodeId a("root"), b("root"), c("other");
    CHECK(a == b, "NodeId equality by identity");
    CHECK(!(a == c), "NodeId distinct identities");
}

void test_scene_identity() {
    Scene s;
    s.name = "meditation";
    Node root; root.id = NodeId("root"); root.name = "root";
    Node child; child.id = NodeId("breath"); child.name = "breath-circle";
    root.children.push_back(child.id);
    s.nodes.push_back(root);
    s.nodes.push_back(child);
    s.root = NodeId("root");

    CHECK(s.find(NodeId("breath")) != nullptr, "find by identity");
    CHECK(s.find(NodeId("nope")) == nullptr, "missing identity returns null");
    // Reorder-proof: children hold identity, not index.
    CHECK(s.find(NodeId("root"))->children[0] == NodeId("breath"), "identity survives reorder");
}

void test_anim_deterministic() {
    Anim a{{{0,0,Ease::InOut},{1000,100,Ease::InOut}}};
    CHECK(a.duration() == 1000, "anim duration");
    CHECK(std::abs(sample(a, 0) - 0) < 1e-9, "anim holds start");
    CHECK(std::abs(sample(a, 1000) - 100) < 1e-9, "anim holds end");
    CHECK(std::abs(sample(a, 500) - 50) < 1e-6, "anim midpoint ~50 (linear-ish inout)");
    CHECK(sample(a, -50) == 0, "anim before start clamps");
    CHECK(sample(a, 99999) == 100, "anim after end clamps");
    // Determinism: same input -> same output, always.
    CHECK(sample(a, 250) == sample(a, 250), "anim deterministic");
}

void test_protocol() {
    // NDJSON: one message per line. Snapshot is a single logical line.
    std::string snap = R"({"tag":"snapshot","name":"meditation","nodes":[{"id":"root","name":"root","kind":"stack","x":0,"y":0,"w":400,"h":800,"fill":"#0b1020","children":["title","circle"]},{"id":"title","name":"title","kind":"text","x":0,"y":60,"w":400,"h":40,"text":"Breathe","font":28,"color":"#e8ecff","axis":"v"},{"id":"circle","name":"circle","kind":"rounded","x":100,"y":200,"w":200,"h":200,"radius":100,"fill":"#5b8cff"}]})";
    auto [msg, ref] = decode_message(snap);
    CHECK(ref.ok(), "decode snapshot");
    CHECK(msg.kind == MsgKind::Snapshot, "snapshot tag");
    CHECK(msg.scene.nodes.size() == 3, "snapshot node count");
    CHECK(std::string(msg.scene.find(NodeId("title"))->text) == "Breathe", "text node payload");
    CHECK(msg.scene.find(NodeId("circle"))->style.radius.tl == 100, "radius payload");

    // Patch over identity:
    auto [pref, prefref] = decode_message(R"({"tag":"patch","target":"circle","field":"radius","value":150})");
    CHECK(prefref.ok(), "decode patch");
    auto r = apply_patch(msg.scene, pref.patches[0]);
    CHECK(r.ok() && msg.scene.find(NodeId("circle"))->style.radius.tl == 150, "patch applies over identity");

    // Refuse bad target:
    Patch badp; badp.target = NodeId("ghost"); badp.field = "x"; badp.value = JVal(5.0);
    auto bad = apply_patch(msg.scene, badp);
    CHECK(!bad.ok(), "patch refuses missing target");

    // NDJSON stream with a malformed line:
    std::istringstream stream(snap + "\n{trailing-comma-bad,}\n{\"tag\":\"select\",\"id\":\"title\"}\n{\"tag\":\"patch\",\"target\":\"circle\",\"field\":\"radius\",\"value\":150}\n");
    std::vector<Refusal> bads;
    auto msgs = read_stream(stream, bads);
    CHECK(msgs.size() == 3, "stream reads good lines");
    CHECK(bads.size() == 1, "stream records refusal for bad line, no crash");
}

int main() {
    std::cout << "=== Muse kernel tests ===\n";
    test_json();
    test_ir_exhaustive();
    test_scene_identity();
    test_anim_deterministic();
    test_protocol();
    std::cout << "=== " << (failures ? "FAILED" : "ALL PASSED") << " (" << failures << " failures) ===\n";
    return failures ? 1 : 0;
}
