// Server integration tests — drive the real router (dispatch()) directly.
//
// dispatch() is the pure router: (method, path, body, store) -> serialized HTTP
// response. No IO, no socket — so we call it directly with crafted (method,
// path, body) and assert on the status code + body. This exercises the actual
// router + store + emitters end to end, hermetically (in-memory store).
//
// Run: g++ -std=c++17 -I src/kernel/include -I src/emit/include -I src/store \
//            -I src/layout -I src/pages tests/test_server.cpp -o build/muse_srv_test \
//            && ./build/muse_srv_test
#include <cassert>
#include <iostream>
#include <sstream>
#include <string>

#include "muse/json.h"
#include "muse/ir.h"
#include "muse/emit.h"
#include "muse/protocol.h"
#include "store.h"
#include "../src/layout/registry.h"
#include "../src/pages/landing.h"
#include "../src/pages/builder_entrance.h"
#include "../src/pages/builder_editor.h"

using namespace muse;

// The pure router defined in src/store/server.cpp — the unit under test.
std::string dispatch(const std::string& method, const std::string& path,
                     const std::string& body, Store& store);

static int failures = 0;
#define CHECK(cond, msg) do { \
    if (!(cond)) { std::cerr << "FAIL: " << msg << "\n"; ++failures; } \
    else { std::cout << "ok: " << msg << "\n"; } \
} while (0)

// A valid Snapshot NDJSON line the publish/render endpoints accept.
static std::string sample_snapshot() {
    JObj snap;
    snap["tag"] = std::string("snapshot");
    snap["name"] = std::string("Test Meditation");
    snap["duration"] = 300.0;
    snap["theme"] = std::string("calm");
    JArr nodes;
    JObj root;
    root["id"] = std::string("root"); root["name"] = std::string("root");
    root["kind"] = std::string("stack");
    root["x"] = 0.0; root["y"] = 0.0; root["w"] = 400.0; root["h"] = 800.0;
    root["fill"] = std::string("#0b1020"); root["axis"] = std::string("v");
    nodes.push_back(root);
    snap["nodes"] = nodes;
    return json_encode(snap);
}

// Drive the real router directly. dispatch() returns the full serialized
// response; we split off the status code and body the same way a client would.
static std::pair<int, std::string> request(Store& store,
                                          const std::string& method,
                                          const std::string& path,
                                          const std::string& body = "") {
    std::string resp = dispatch(method, path, body, store);
    auto sp = resp.find(' ');
    int code = 0;
    if (sp != std::string::npos) code = std::atoi(resp.c_str() + sp + 1);
    auto hdr_end = resp.find("\r\n\r\n");
    std::string body_out = (hdr_end == std::string::npos) ? resp : resp.substr(hdr_end + 4);
    return {code, body_out};
}

void test_landing_and_nav(Store& store) {
    auto [code, body] = request(store, "GET", "/");
    CHECK(code == 200, "GET / -> 200 (landing)");
    CHECK(body.find("Meditation apps,") != std::string::npos, "landing renders hero title");
    CHECK(body.find("Compose. Preview. Export.") != std::string::npos, "landing renders how-it-works");

    auto [c2, b2] = request(store, "GET", "/store");
    CHECK(c2 == 200, "GET /store -> 200 (storefront)");
    CHECK(b2.find("store for meditation") != std::string::npos, "storefront tagline present");

    auto [c3, b3] = request(store, "GET", "/build");
    CHECK(c3 == 200, "GET /build -> 200 (builder entrance)");
}

void test_editor(Store& store) {
    auto [code, body] = request(store, "GET", "/build/new");
    CHECK(code == 200, "GET /build/new -> 200 (editor)");
    CHECK(body.find("const PRELOAD") != std::string::npos && body.find("null") != std::string::npos,
          "editor injects PRELOAD=null for a new app");

    // Editing a nonexistent app is a 404.
    auto [c4, b4] = request(store, "GET", "/build/does-not-exist-xyz");
    CHECK(c4 == 404, "GET /build/:missing -> 404");
}

void test_api_apps(Store& store) {
    auto [c1, b1] = request(store, "GET", "/api/apps");
    CHECK(c1 == 200, "GET /api/apps -> 200");
    CHECK(b1.size() && b1[0] == '[', "catalog is a JSON array");

    // Create an app; capture its id from the response.
    auto [c2, b2] = request(store, "POST", "/api/apps",
                            R"({"name":"Integration Test","theme":"focus","duration":300})");
    CHECK(c2 == 201, "POST /api/apps -> 201");
    auto [jv, r] = json_decode(b2);
    CHECK(r.ok() && jv.has("id"), "create returns an id");
    std::string id = std::string(jv["id"].as_str());
    CHECK(!id.empty(), "created id is non-empty");

    // Fetch that app's scene JSON (editor preload).
    auto [c3, b3] = request(store, "GET", "/api/app/" + id);
    CHECK(c3 == 200, "GET /api/app/:id -> 200");
    auto [sv, sr] = json_decode(b3);
    CHECK(sr.ok() && sv["tag"].as_str() == "snapshot", "scene JSON is a snapshot");

    // Unknown id -> 404 with an HTML body.
    auto [c4, b4] = request(store, "GET", "/api/app/nope-nope-nope");
    CHECK(c4 == 404, "GET /api/app/:missing -> 404");

    // Render the app's standalone meditation page.
    auto [c5, b5] = request(store, "GET", "/app/" + id);
    CHECK(c5 == 200, "GET /app/:id -> 200 (standalone page)");
    CHECK(b5.find("<!doctype html>") != std::string::npos, "standalone page emits doctype");

    // Delete it; then it is gone.
    auto [c6, b6] = request(store, "DELETE", "/app/" + id);
    CHECK(c6 == 200, "DELETE /app/:id -> 200");
    auto [c7, b7] = request(store, "GET", "/app/" + id);
    CHECK(c7 == 404, "GET /app/:id after delete -> 404");
}

void test_builder_endpoints(Store& store) {
    std::string snap = sample_snapshot();
    // The publish endpoint expects {"snapshot": "<line>"}.
    JObj form; form["snapshot"] = JVal(snap);
    std::string body = json_encode(form);

    auto [c1, b1] = request(store, "POST", "/api/builder/publish", body);
    CHECK(c1 == 201, "POST /api/builder/publish -> 201");
    auto [jv, r] = json_decode(b1);
    CHECK(r.ok() && jv.has("id"), "publish returns an id");
    std::string id = std::string(jv["id"].as_str());

    // The published scene is now loadable + renderable.
    auto [c2, b2] = request(store, "GET", "/api/app/" + id);
    CHECK(c2 == 200, "published scene fetchable via /api/app/:id");

    // A non-snapshot payload is refused, not crashed.
    auto [c3, b3] = request(store, "POST", "/api/builder/publish",
                            R"({"snapshot":"{\"tag\":\"select\",\"id\":\"x\"}"})");
    CHECK(c3 == 400, "publish refuses a non-snapshot (400)");

    // Render a snapshot straight to HTML preview (no storage).
    auto [c4, b4] = request(store, "POST", "/api/render", body);
    CHECK(c4 == 200, "POST /api/render -> 200");
    CHECK(b4.find("<!doctype html>") != std::string::npos, "render emits standalone HTML");

    // Render refuses a non-snapshot too.
    auto [c5, b5] = request(store, "POST", "/api/render",
                            R"({"snapshot":"{\"tag\":\"patch\",\"target\":\"x\",\"field\":\"v\",\"value\":1}"})");
    CHECK(c5 == 400, "render refuses a non-snapshot (400)");
}

void test_method_guard(Store& store) {
    auto [code, body] = request(store, "PATCH", "/surf-the-cosmic-web");
    CHECK(code == 405, "unknown route -> 405 method not allowed");
}

int main() {
    std::cout << "=== Muse server integration tests ===\n";
    // In-memory store (no persist path) so tests are hermetic.
    Store store;
    store.persist_path = "";
    store.seed();

    test_landing_and_nav(store);
    test_editor(store);
    test_api_apps(store);
    test_builder_endpoints(store);
    test_method_guard(store);

    std::cout << "=== " << (failures ? "FAILED" : "ALL PASSED") << " (" << failures << " failures) ===\n";
    return failures ? 1 : 0;
}
